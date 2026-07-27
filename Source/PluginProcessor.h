#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "Params.h"
#include "Engine/SynthEngine.h"
#include "FX/FXChain.h"
#include "Presets/PresetManager.h"

namespace fog
{
// Lock-free mono FIFO feeding the GUI visualizer (audio thread writes,
// message thread reads).
class ScopeFifo
{
public:
    void push (const float* l, const float* r, int numSamples)
    {
        for (int i = 0; i < numSamples; i += 4)   // decimate 4x — scope, not audio
        {
            const int w = writePos.load (std::memory_order_relaxed);
            buffer[(size_t) w] = 0.5f * (l[i] + r[i]);
            writePos.store ((w + 1) & (size - 1), std::memory_order_release);
        }
    }
    // Copies the most recent `count` samples (newest last).
    void snapshot (float* dest, int count) const
    {
        const int w = writePos.load (std::memory_order_acquire);
        for (int i = 0; i < count; ++i)
            dest[i] = buffer[(size_t) ((w - count + i) & (size - 1))];
    }

private:
    static constexpr int size = 4096;
    std::array<float, size> buffer {};
    std::atomic<int> writePos { 0 };
};

class FogbankProcessor : public juce::AudioProcessor
{
public:
    FogbankProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void reset() override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Fogbank"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 90.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;
    PresetManager presets;
    ScopeFifo scope;

private:
    ParamReader reader { apvts };
    ParamSnapshot snapshot;
    SynthEngine engine;
    FXChain fx;
    juce::AudioBuffer<float> renderBuffer;
    juce::MidiBuffer chunkMidi;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FogbankProcessor)
};

} // namespace fog
