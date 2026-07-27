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
    chunkMidi.ensureSize (4096);   // oversized-block path must not allocate
    setLatencySamples (maxLatency);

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

void FogbankProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();

    const int totalSamples = buffer.getNumSamples();

    // Resume from bypass with a fade-in on the current selection.
    if (wasBypassed)
    {
        wasBypassed = false;
        activeEngine = engineParam != nullptr
                           ? juce::jlimit (0, (int) engines.size() - 1, (int) std::lround (engineParam->load()))
                           : activeEngine;
        switchState = Switch::fadeIn;
        fadeRemaining = fadeInLen;
    }

    // Engine-switch state machine: selector is read block-quantized, and only
    // in the stable state — an in-progress transition always completes first.
    if (switchState == Switch::stable && engineParam != nullptr)
    {
        const int desired = juce::jlimit (0, (int) engines.size() - 1,
                                          (int) std::lround (engineParam->load()));
        if (desired != activeEngine)
        {
            switchState = Switch::fadeOut;
            fadeRemaining = fadeOutLen;
        }
    }

    active().beginBlock (readTransport());
    if (totalSamples == 0)
    {
        active().processChunk (buffer, midi);   // keep MIDI note state coherent
        return;
    }

    // Render into a stereo buffer even if the host gave us mono, processing in
    // chunks no larger than what prepareToPlay promised.
    const int maxChunk = renderBuffer.getNumSamples();
    int offset = 0;
    while (offset < totalSamples)
    {
        const int len = juce::jmin (maxChunk, totalSamples - offset);
        renderBuffer.clear();
        juce::AudioBuffer<float> chunk (renderBuffer.getArrayOfWritePointers(), 2, 0, len);

        if (offset == 0 && len == totalSamples)
        {
            active().processChunk (chunk, midi);
        }
        else
        {
            // Oversized host block: shift this chunk's MIDI into local time.
            chunkMidi.clear();
            chunkMidi.addEvents (midi, offset, len, -offset);
            active().processChunk (chunk, chunkMidi);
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

    // Apply the transition fade to the finished block (post everything).
    if (switchState != Switch::stable)
    {
        const bool out = switchState == Switch::fadeOut;
        for (int i = 0; i < totalSamples; ++i)
        {
            const float progress = 1.0f - (float) juce::jmax (0, fadeRemaining - i)
                                          / (float) (out ? fadeOutLen : fadeInLen);
            const float g = out ? 1.0f - progress : progress;
            for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
                buffer.getWritePointer (ch)[i] *= g;
        }
        fadeRemaining -= totalSamples;

        if (fadeRemaining <= 0)
        {
            if (out)
            {
                active().reset();
                activeEngine = engineParam != nullptr
                                   ? juce::jlimit (0, (int) engines.size() - 1,
                                                   (int) std::lround (engineParam->load()))
                                   : activeEngine;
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
    for (auto* e : engines)
        e->reset();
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
