#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace fog
{
FogbankProcessor::FogbankProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "FogbankState", createParameterLayout()),
      presets (apvts)
{
    apvts.state.setProperty ("schemaVersion", 2, nullptr);   // v2: fog_-namespaced param IDs
}

void FogbankProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, samplesPerBlock);
    fx.prepare (sampleRate, samplesPerBlock);
    renderBuffer.setSize (2, juce::jmax (16, samplesPerBlock));
    chunkMidi.ensureSize (4096);   // oversized-block path must not allocate
    setLatencySamples (fx.getLatencySamples());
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
    if (totalSamples == 0)
    {
        engine.renderNextBlock (buffer, midi, 0, 0);   // keep MIDI note state coherent
        return;
    }

    reader.buildSnapshot (snapshot);
    engine.setSnapshot (snapshot);
    fx.setParams (snapshot);

    // Render into a stereo buffer even if the host gave us mono, processing in
    // chunks no larger than what prepareToPlay promised.
    const int maxChunk = renderBuffer.getNumSamples();
    int offset = 0;
    while (offset < totalSamples)
    {
        const int len = juce::jmin (maxChunk, totalSamples - offset);
        renderBuffer.clear();

        if (offset == 0 && len == totalSamples)
        {
            engine.renderNextBlock (renderBuffer, midi, 0, len);
        }
        else
        {
            // Oversized host block: shift this chunk's MIDI into local time.
            chunkMidi.clear();
            chunkMidi.addEvents (midi, offset, len, -offset);
            engine.renderNextBlock (renderBuffer, chunkMidi, 0, len);
        }
        engine.advanceVibrato (len);

        // FX operate on a view of the first `len` samples.
        juce::AudioBuffer<float> chunk (renderBuffer.getArrayOfWritePointers(), 2, 0, len);
        fx.process (chunk);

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
    engine.allNotesOff (0, false);
    if (! wasBypassed)
    {
        fx.reset();
        wasBypassed = true;
    }
}

void FogbankProcessor::reset()
{
    engine.allNotesOff (0, false);
    fx.reset();
}

void FogbankProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void FogbankProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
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
