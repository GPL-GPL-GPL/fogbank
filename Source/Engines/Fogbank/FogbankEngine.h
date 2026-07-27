#pragma once

#include "../../Host/EngineModule.h"
#include "../../Params.h"
#include "../../Engine/SynthEngine.h"
#include "../../FX/FXChain.h"

namespace fog
{
// EngineModule adapter around the original Fogbank DSP. The wrapped classes
// (ParamReader / SynthEngine / FXChain) are unchanged — this class only maps
// the host's engine contract onto them.
class FogbankEngine : public host::EngineModule
{
public:
    const host::EngineDescriptor& descriptor() const override
    {
        static const host::EngineDescriptor d {
            "fog", "FOGBANK",
            juce::Colour (0xff7fd4ff), juce::Colour (0xffffb46b) };
        return d;
    }

    void bindParameters (juce::AudioProcessorValueTreeState& apvts) override
    {
        reader = std::make_unique<ParamReader> (apvts);
    }

    void prepare (double sampleRate, int maxBlockSize) override
    {
        engine.prepare (sampleRate, maxBlockSize);
        fx.prepare (sampleRate, maxBlockSize);
    }

    void reset() noexcept override
    {
        engine.hardStopAll();
        fx.reset();
    }

    void beginBlock (const host::TransportInfo&) override
    {
        reader->buildSnapshot (snapshot);
        engine.setSnapshot (snapshot);
        fx.setParams (snapshot);
    }

    void processChunk (juce::AudioBuffer<float>& stereo, juce::MidiBuffer& midi) override
    {
        const int n = stereo.getNumSamples();
        engine.renderNextBlock (stereo, midi, 0, n);
        engine.advanceVibrato (n);
        fx.process (stereo);
    }

    double getTailSeconds() const override { return 90.0; }
    int    getLatencySamples() const override { return fx.getLatencySamples(); }

private:
    std::unique_ptr<ParamReader> reader;
    ParamSnapshot snapshot;
    SynthEngine engine;
    FXChain fx;
};

} // namespace fog
