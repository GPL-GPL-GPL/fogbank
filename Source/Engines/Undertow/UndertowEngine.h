#pragma once

#include "../../Host/EngineModule.h"
#include "../../Shared/LfoShaper/LfoEngine.h"
#include "UndertowParams.h"
#include "UndertowSnapshot.h"
#include "Engine/WavetableBank.h"
#include "Engine/BassVoice.h"
#include "Engine/NoteStack.h"
#include "FX/BassFXChain.h"

namespace bass
{
// Reads all 58 raw parameter atomics once (resolved at bind time) and builds
// the effective snapshot with the six macros applied (lerp-to-target; the
// CRUNCH + AIR cutoff offsets are summed in log space then clamped).
class UndertowReader
{
public:
    explicit UndertowReader (juce::AudioProcessorValueTreeState& apvts);
    ~UndertowReader();
    void buildSnapshot (UndertowSnapshot& out) const;

private:
    struct Ptrs;
    std::unique_ptr<Ptrs> ptrs;
};

// The Undertow bass engine: mono BassVoice (sub + wavetable top lanes, LR4
// band split), allocation-free NoteStack, two drawable LFOs (store slots 2/3),
// and the two-lane BassFXChain. See the component headers for the DSP rules.
class UndertowEngine : public host::EngineModule
{
public:
    UndertowEngine() : voice (wavetables) {}

    const host::EngineDescriptor& descriptor() const override
    {
        static const host::EngineDescriptor d {
            "bass", "UNDERTOW",
            juce::Colour (0xff6fe3c0), juce::Colour (0xffd7a56a) };   // abyss teal / brass
        return d;
    }

    void attachLfoStore (lfo::LfoShapeStore& store) { lfoStore = &store; }
    lfo::LfoPlayer& player (int i) { return players[(size_t) i]; }

    void bindParameters (juce::AudioProcessorValueTreeState& apvts) override;
    void prepare (double sampleRate, int maxBlockSize) override;
    void reset() noexcept override;
    void beginBlock (const host::TransportInfo& t) override;
    void processChunk (juce::AudioBuffer<float>& stereo, juce::MidiBuffer& midi) override;

    double getTailSeconds() const override { return 90.0; }
    int    getLatencySamples() const override { return fx.getLatencySamples(); }

private:
    void handleMidi (const juce::MidiMessage& m);
    void applyLfoMods (UndertowSnapshot& s);

    std::unique_ptr<UndertowReader> reader;
    UndertowSnapshot baseSnapshot, current;
    host::TransportInfo transport;

    WavetableBank wavetables;
    BassVoice voice;
    NoteStack noteStack;
    BassFXChain fx;
    juce::AudioBuffer<float> laneSub, laneTop;
    uint64_t currentTopSerial = 0;

    lfo::LfoShapeStore* lfoStore = nullptr;
    std::array<lfo::LfoPlayer, 2> players;
    std::atomic<float> *d1Morph {}, *d1Cutoff {}, *d1Pitch {},
                       *d2Drive {}, *d2Width {}, *d2Sub {}, *d2Air {};
};

} // namespace bass
