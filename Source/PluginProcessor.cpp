#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace fog
{
FogbankProcessor::FogbankProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      // Root tree type stays "FogbankState" so 1.x saved sets pass the tag check.
      apvts (*this, nullptr, "FogbankState", host::createHostParameterLayout()),
      presets (apvts)
{
    apvts.state.setProperty ("schemaVersion", host::currentSchemaVersion, nullptr);
    fogEngine.attachLfoStore (lfoStore);
    bassEngine.attachLfoStore (lfoStore);
    for (auto* e : engines)
        e->bindParameters (apvts);
    engineParam = apvts.getRawParameterValue (host::id::engine);
    lfoStore.rebind (apvts.state);
    presets.setLfoStore (&lfoStore);
}

void FogbankProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    int maxLatency = 0;
    for (auto* e : engines)
    {
        e->prepare (sampleRate, samplesPerBlock);
        maxLatency = juce::jmax (maxLatency, e->getLatencySamples());
    }
    renderBuffer.setSize (2, juce::jmax (16, samplesPerBlock));
    chunkMidi.ensureSize (4096);   // backing store for copyMidiRange (bounded)
    setLatencySamples (maxLatency);

    // Per-engine compensation rings: delay each engine to the reported max
    // (audit fix 12) so the actual timing never changes across a switch.
    uint32_t ringLen = 8;
    while ((int) ringLen < maxLatency + 4)
        ringLen <<= 1;
    compMask = ringLen - 1;
    for (size_t e = 0; e < engines.size(); ++e)
    {
        latComp[e] = maxLatency - engines[e]->getLatencySamples();
        compRing[e].setSize (2, (int) ringLen);
        compRing[e].clear();
        compIdx[e] = 0;
    }

    fadeOutLen = juce::jmax (16, (int) (0.005 * sampleRate));
    fadeInLen  = juce::jmax (32, (int) (0.010 * sampleRate));
    switchState = Switch::stable;
    activeEngine = engineParam != nullptr
                       ? juce::jlimit (0, (int) engines.size() - 1, (int) std::lround (engineParam->load()))
                       : 0;
}

host::TransportInfo FogbankProcessor::readTransport()
{
    host::TransportInfo t;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto bpm = pos->getBpm(); bpm.hasValue() && *bpm > 0.0 && std::isfinite (*bpm))
            {
                t.bpm = *bpm;
                t.hasTempo = true;
            }
            if (auto ppq = pos->getPpqPosition(); ppq.hasValue() && std::isfinite (*ppq))
            {
                t.ppq = *ppq;
                t.hasPpq = true;
            }
            t.isPlaying = pos->getIsPlaying();
        }
    return t;
}

bool FogbankProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo()
        || layouts.getMainOutputChannelSet() == juce::AudioChannelSet::mono();
}

void FogbankProcessor::copyMidiRange (const juce::MidiBuffer& src, int offset, int len)
{
    // Bounded: at most maxChunkEvents 3-byte events land in chunkMidi, whose
    // storage was reserved in prepareToPlay (256 x <=9 bytes < 4096), so
    // addEvent can never reallocate on the audio thread. SysEx/long events
    // and overflow are dropped and counted (documented policy, audit fix 4).
    chunkMidi.clear();
    int copied = 0;
    for (auto it = src.findNextSamplePosition (offset); it != src.cend(); ++it)
    {
        const auto meta = *it;
        if (meta.samplePosition >= offset + len)
            break;
        if (meta.numBytes > 3 || copied >= maxChunkEvents)
        {
            ++midiDropped;
            continue;
        }
        chunkMidi.addEvent (meta.data, meta.numBytes, meta.samplePosition - offset);
        ++copied;
    }
}

void FogbankProcessor::applyLatencyComp (int engineIdx, juce::AudioBuffer<float>& chunk, int len)
{
    const int d = latComp[engineIdx];
    if (d <= 0)
        return;
    auto& ring = compRing[engineIdx];
    uint32_t idx = compIdx[engineIdx];
    for (int ch = 0; ch < 2; ++ch)
    {
        float* rp = ring.getWritePointer (ch);
        float* cp = chunk.getWritePointer (ch);
        uint32_t w = idx;
        for (int i = 0; i < len; ++i)
        {
            rp[w] = cp[i];
            cp[i] = rp[(w - (uint32_t) d) & compMask];
            w = (w + 1) & compMask;
        }
    }
    compIdx[engineIdx] = (idx + (uint32_t) len) & compMask;
}

void FogbankProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();

    const int totalSamples = buffer.getNumSamples();

    auto desiredEngine = [this]
    {
        return engineParam != nullptr
                   ? juce::jlimit (0, (int) engines.size() - 1, (int) std::lround (engineParam->load()))
                   : activeEngine;
    };

    // Resume from bypass with a fade-in on the current selection.
    if (wasBypassed)
    {
        wasBypassed = false;
        activeEngine = desiredEngine();
        switchState = Switch::fadeIn;
        fadeRemaining = fadeInLen;
    }

    // Selector is read block-quantized and only in the stable state — an
    // in-progress transition always completes first (flap guard).
    if (switchState == Switch::stable && desiredEngine() != activeEngine)
    {
        switchState = Switch::fadeOut;
        fadeRemaining = fadeOutLen;
    }

    const host::TransportInfo transport = readTransport();

    if (totalSamples == 0)
    {
        // Keep MIDI note state coherent. Ownership goes to the currently
        // active engine; notes arriving during a fade-out die with the reset
        // (the documented held-notes-drop rule).
        active().beginBlock (transport);
        active().processChunk (buffer, midi);
        return;
    }

    // Render into a stereo buffer even if the host gave us mono. The block is
    // processed as a sequence of segments bounded by BOTH the prepared chunk
    // size and the remaining fade length (audit fix 3): a fade-out can
    // complete, reset + swap engines, and fade the incoming engine in within
    // this same host block, and each segment's MIDI goes to the engine that
    // is actually rendering it.
    const int maxChunk = renderBuffer.getNumSamples();
    const double sr = getSampleRate() > 0.0 ? getSampleRate() : 48000.0;
    int offset = 0;
    while (offset < totalSamples)
    {
        int len = juce::jmin (maxChunk, totalSamples - offset);
        if (switchState != Switch::stable)
            len = juce::jmin (len, juce::jmax (1, fadeRemaining));

        // Segment-local transport: ppq advanced to the segment start so
        // synced LFOs keep moving inside oversized blocks (audit fix 6).
        host::TransportInfo t = transport;
        if (t.hasPpq && offset > 0)
            t.ppq += (double) offset / sr * (t.bpm / 60.0);

        renderBuffer.clear();
        juce::AudioBuffer<float> chunk (renderBuffer.getArrayOfWritePointers(), 2, 0, len);

        active().beginBlock (t);
        if (offset == 0 && len == totalSamples)
        {
            active().processChunk (chunk, midi);   // fast path: no MIDI copy
        }
        else
        {
            copyMidiRange (midi, offset, len);
            active().processChunk (chunk, chunkMidi);
        }

        applyLatencyComp (activeEngine, chunk, len);

        if (switchState != Switch::stable)
        {
            const bool out = switchState == Switch::fadeOut;
            const float fadeLen = (float) (out ? fadeOutLen : fadeInLen);
            for (int i = 0; i < len; ++i)
            {
                const float remain = juce::jlimit (0.0f, 1.0f, (float) (fadeRemaining - i) / fadeLen);
                const float g = out ? remain : 1.0f - remain;
                for (int ch = 0; ch < 2; ++ch)
                    chunk.getWritePointer (ch)[i] *= g;
            }
            fadeRemaining -= len;
            if (fadeRemaining <= 0)
            {
                if (out)
                {
                    active().reset();
                    compRing[activeEngine].clear();   // bounded: tiny ring
                    compIdx[activeEngine] = 0;
                    activeEngine = desiredEngine();
                    switchState = Switch::fadeIn;
                    fadeRemaining = fadeInLen;
                }
                else
                {
                    switchState = Switch::stable;
                }
            }
        }

        if (buffer.getNumChannels() >= 2)
        {
            buffer.addFrom (0, offset, renderBuffer, 0, 0, len);
            buffer.addFrom (1, offset, renderBuffer, 1, 0, len);
        }
        else
        {
            buffer.addFrom (0, offset, renderBuffer, 0, 0, len, 0.5f);
            buffer.addFrom (0, offset, renderBuffer, 1, 0, len, 0.5f);
        }
        offset += len;
    }
    midi.clear();

    if (buffer.getNumChannels() >= 2)
        scope.push (buffer.getReadPointer (0), buffer.getReadPointer (1), totalSamples);
    else
        scope.push (buffer.getReadPointer (0), buffer.getReadPointer (0), totalSamples);
}

void FogbankProcessor::processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    // A synth has no meaningful passthrough: output silence, drop voices, and
    // clear FX once so un-bypassing doesn't resume stale notes or tails.
    // Any in-flight engine transition is cancelled.
    buffer.clear();
    if (! wasBypassed)
    {
        for (auto* e : engines)
            e->reset();
        switchState = Switch::stable;
        wasBypassed = true;
    }
}

void FogbankProcessor::reset()
{
    for (size_t e = 0; e < engines.size(); ++e)
    {
        engines[e]->reset();
        compRing[e].clear();   // bounded: tiny alignment rings
        compIdx[e] = 0;
    }
    switchState = Switch::stable;
}

void FogbankProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void FogbankProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    // Canonical migrator: every known param is explicitly set (value or
    // default) — never a bare replaceState that could keep stale values.
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        if (! host::applyStateXml (apvts, *xml))
            return;

        // Adopt incoming drawn LFO shapes (absent in pre-v3 states -> defaults).
        auto existing = apvts.state.getChildWithName ("LFO_SHAPES");
        if (existing.isValid())
            apvts.state.removeChild (existing, nullptr);
        if (auto* shapesXml = xml->getChildByName ("LFO_SHAPES"))
            apvts.state.appendChild (juce::ValueTree::fromXml (*shapesXml), nullptr);
        lfoStore.rebind (apvts.state);   // HARD RULE: rebind after every load
    }
}

juce::AudioProcessorEditor* FogbankProcessor::createEditor()
{
    return new HostEditor (*this);
}

} // namespace fog

// JUCE plugin entry point.
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new fog::FogbankProcessor();
}
