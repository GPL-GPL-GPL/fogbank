#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "Params.h"
#include "Engine/SynthEngine.h"
#include "FX/FXChain.h"
#include "Presets/PresetManager.h"
#include "Host/ScopeFifo.h"

namespace fog
{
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
    bool wasBypassed = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FogbankProcessor)
};

} // namespace fog
