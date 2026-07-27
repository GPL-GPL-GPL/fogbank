#pragma once

#include "../../Host/EngineModule.h"
#include "../../Params.h"
#include "../../Engine/SynthEngine.h"
#include "../../FX/FXChain.h"
#include "../../Shared/LfoShaper/LfoEngine.h"

namespace fog
{
// EngineModule adapter around the original Fogbank DSP, plus the drawable-LFO
// modulation pass (fixed destinations applied to snapshot targets — voice/FX
// smoothing downstream stays effective).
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

    void attachLfoStore (lfo::LfoShapeStore& store) { lfoStore = &store; }
    lfo::LfoPlayer& player (int i) { return players[(size_t) i]; }

    void bindParameters (juce::AudioProcessorValueTreeState& apvts) override
    {
        reader = std::make_unique<ParamReader> (apvts);
        jassert (lfoStore != nullptr);   // attachLfoStore must precede binding
        players[0].bind (apvts, "fog_lfo1", lfoStore->publisherFor (0));
        players[1].bind (apvts, "fog_lfo2", lfoStore->publisherFor (1));

        auto raw = [&] (const char* paramId) { return apvts.getRawParameterValue (paramId); };
        d1Cutoff = raw (id::lfo1Cutoff);   d2Cutoff = raw (id::lfo2Cutoff);
        d1CombMix = raw (id::lfo1CombMix); d2CombMix = raw (id::lfo2CombMix);
        d1CombDamp = raw (id::lfo1CombDamp); d2CombDamp = raw (id::lfo2CombDamp);
        d1Wave = raw (id::lfo1Wave);       d2Wave = raw (id::lfo2Wave);
        d1Drift = raw (id::lfo1Drift);     d2Drift = raw (id::lfo2Drift);
    }

    void prepare (double sampleRate, int maxBlockSize) override
    {
        engine.prepare (sampleRate, maxBlockSize);
        fx.prepare (sampleRate, maxBlockSize);
        for (auto& p : players)
            p.prepare (sampleRate);
    }

    void reset() noexcept override
    {
        engine.hardStopAll();
        fx.reset();
    }

    void beginBlock (const host::TransportInfo& t) override
    {
        transport = t;
        reader->buildSnapshot (baseSnapshot);
    }

    void processChunk (juce::AudioBuffer<float>& stereo, juce::MidiBuffer& midi) override
    {
        const int n = stereo.getNumSamples();

        // LFO retrigger is quantized to chunk granularity (documented
        // approximation, audit fix 6): a note anywhere in this chunk restarts
        // the drawn LFOs, and with output-before-advance the chunk renders
        // phase 0. The error is bounded by one chunk (<= prepared block).
        for (const auto meta : midi)
            if (meta.getMessage().isNoteOn())
            {
                players[0].noteOn();
                players[1].noteOn();
                break;
            }
        players[0].update (transport, n);
        players[1].update (transport, n);

        ParamSnapshot s = baseSnapshot;
        applyLfoMods (s);
        engine.setSnapshot (s);
        fx.setParams (s);

        engine.renderNextBlock (stereo, midi, 0, n);
        engine.advanceVibrato (n);
        fx.process (stereo);
    }

    double getTailSeconds() const override { return 90.0; }
    int    getLatencySamples() const override { return fx.getLatencySamples(); }

private:
    static float dep (std::atomic<float>* p) { return p != nullptr ? p->load() * 0.01f : 0.0f; }

    void applyLfoMods (ParamSnapshot& s)
    {
        const float v1 = players[0].valueBipolar();
        const float v2 = players[1].valueBipolar();

        const float cutOct = (dep (d1Cutoff) * v1 + dep (d2Cutoff) * v2) * 3.0f;
        if (cutOct != 0.0f)
            s.fltCutoffHz = juce::jlimit (20.0f, 20000.0f, s.fltCutoffHz * std::exp2 (cutOct));

        s.combMix = juce::jlimit (0.0f, 1.0f,
            s.combMix + (dep (d1CombMix) * v1 + dep (d2CombMix) * v2) * 0.5f);

        const float dampOct = (dep (d1CombDamp) * v1 + dep (d2CombDamp) * v2) * 1.5f;
        if (dampOct != 0.0f)
            s.combDampHz = juce::jlimit (500.0f, 18000.0f, s.combDampHz * std::exp2 (dampOct));

        const float waveOff = (dep (d1Wave) * v1 + dep (d2Wave) * v2) * 1.5f;
        if (waveOff != 0.0f)
        {
            s.bankA.wave = juce::jlimit (0.0f, 3.0f, s.bankA.wave + waveOff);
            s.bankB.wave = juce::jlimit (0.0f, 3.0f, s.bankB.wave + waveOff);
        }

        s.driftDepthCents = juce::jlimit (0.0f, 25.0f,
            s.driftDepthCents + (dep (d1Drift) * v1 + dep (d2Drift) * v2) * 15.0f);
    }

    std::unique_ptr<ParamReader> reader;
    ParamSnapshot baseSnapshot;
    SynthEngine engine;
    FXChain fx;
    host::TransportInfo transport;

    lfo::LfoShapeStore* lfoStore = nullptr;
    std::array<lfo::LfoPlayer, 2> players;
    std::atomic<float> *d1Cutoff {}, *d2Cutoff {}, *d1CombMix {}, *d2CombMix {},
                       *d1CombDamp {}, *d2CombDamp {}, *d1Wave {}, *d2Wave {},
                       *d1Drift {}, *d2Drift {};
};

} // namespace fog
