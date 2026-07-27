#pragma once

#include "../../Host/EngineModule.h"

namespace bass
{
// S6 stub: registers the engine identity and renders silence. The real DSP
// (BassVoice / wavetables / band-split / BassFXChain) lands in S8 behind this
// same interface.
class UndertowEngine : public host::EngineModule
{
public:
    const host::EngineDescriptor& descriptor() const override
    {
        static const host::EngineDescriptor d {
            "bass", "UNDERTOW",
            juce::Colour (0xff6fe3c0), juce::Colour (0xffd7a56a) };   // abyss teal / brass
        return d;
    }

    void bindParameters (juce::AudioProcessorValueTreeState&) override {}
    void prepare (double, int) override {}
    void reset() noexcept override {}
    void beginBlock (const host::TransportInfo&) override {}
    void processChunk (juce::AudioBuffer<float>&, juce::MidiBuffer&) override {}   // silence
    double getTailSeconds() const override { return 0.0; }
    int    getLatencySamples() const override { return 0; }
};

} // namespace bass
