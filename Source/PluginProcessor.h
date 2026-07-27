#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "Params.h"
#include "Host/HostParams.h"
#include "Presets/PresetManager.h"
#include "Host/ScopeFifo.h"
#include "Engines/Fogbank/FogbankEngine.h"
#include "Engines/Undertow/UndertowEngine.h"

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

    const juce::String getName() const override { return "Boxworks"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override
    {
        double t = 0.0;
        for (auto* e : engines)
            t = juce::jmax (t, e->getTailSeconds());
        return t;
    }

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
    lfo::LfoShapeStore lfoStore;

    FogbankEngine& fogbank() { return fogEngine; }
    bass::UndertowEngine& undertow() { return bassEngine; }

    host::EngineModule& active() { return *engines[(size_t) activeEngine]; }

private:
    host::TransportInfo readTransport();

    // Bounded chunk-local MIDI copy (audit fix 4): 3-byte channel messages
    // only, capped at maxChunkEvents so the preallocated MidiBuffer storage
    // can never grow on the audio thread. Longer events (SysEx) and overflow
    // beyond the cap are dropped and counted in midiDropped.
    void copyMidiRange (const juce::MidiBuffer& src, int offset, int len);

    // Integer delay ring per engine bringing its true latency up to the
    // reported maximum, so switching engines never shifts timing (fix 12).
    void applyLatencyComp (int engineIdx, juce::AudioBuffer<float>& chunk, int len);

    FogbankEngine fogEngine;
    bass::UndertowEngine bassEngine;
    std::array<host::EngineModule*, 2> engines { &fogEngine, &bassEngine };
    int activeEngine = 0;

    // Engine-switch state machine (sample-count fades, block-quantized
    // selector reads; a transition always completes before re-evaluating).
    enum class Switch { stable, fadeOut, fadeIn };
    Switch switchState = Switch::stable;
    int fadeRemaining = 0;
    int fadeOutLen = 240, fadeInLen = 480;   // recomputed at prepare (5 ms / 10 ms)
    std::atomic<float>* engineParam = nullptr;

    juce::AudioBuffer<float> renderBuffer;
    juce::MidiBuffer chunkMidi;
    static constexpr int maxChunkEvents = 256;   // 256 x <=9 bytes < the 4 KB reserve
    uint32_t midiDropped = 0;

    int latComp[2] {};
    juce::AudioBuffer<float> compRing[2];
    uint32_t compIdx[2] {};
    uint32_t compMask = 0;

    bool wasBypassed = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FogbankProcessor)
};

} // namespace fog
