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
    engineModule.bindParameters (apvts);
}

void FogbankProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engineModule.prepare (sampleRate, samplesPerBlock);
    renderBuffer.setSize (2, juce::jmax (16, samplesPerBlock));
    chunkMidi.ensureSize (4096);   // oversized-block path must not allocate
    setLatencySamples (engineModule.getLatencySamples());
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
    engineModule.beginBlock (readTransport());
    if (totalSamples == 0)
    {
        engineModule.processChunk (buffer, midi);   // keep MIDI note state coherent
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
            engineModule.processChunk (chunk, midi);
        }
        else
        {
            // Oversized host block: shift this chunk's MIDI into local time.
            chunkMidi.clear();
            chunkMidi.addEvents (midi, offset, len, -offset);
            engineModule.processChunk (chunk, chunkMidi);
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
    wasBypassed = false;

    if (buffer.getNumChannels() >= 2)
        scope.push (buffer.getReadPointer (0), buffer.getReadPointer (1), totalSamples);
    else
        scope.push (buffer.getReadPointer (0), buffer.getReadPointer (0), totalSamples);
}

void FogbankProcessor::processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    // A synth has no meaningful passthrough: output silence, drop voices, and
    // clear FX once so un-bypassing doesn't resume stale notes or tails.
    buffer.clear();
    if (! wasBypassed)
    {
        engineModule.reset();
        wasBypassed = true;
    }
}

void FogbankProcessor::reset()
{
    engineModule.reset();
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
        host::applyStateXml (apvts, *xml);
}

juce::AudioProcessorEditor* FogbankProcessor::createEditor()
{
    return new FogbankEditor (*this);
}

} // namespace fog

// JUCE plugin entry point.
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new fog::FogbankProcessor();
}
