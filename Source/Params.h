#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <array>

namespace fog
{
// Stepped ratio tables shared by DSP and parameter layout.
inline constexpr std::array<float, 15> oscRatios {
    0.25f, 0.5f, 0.75f, 1.0f, 1.25f, 1.5f, 2.0f, 2.5f, 3.0f, 3.5f, 4.0f, 5.0f, 6.0f, 7.0f, 8.0f };
inline constexpr std::array<float, 9> combRatios {
    0.25f, 0.5f, 0.75f, 1.0f, 1.25f, 1.5f, 2.0f, 3.0f, 4.0f };
inline constexpr std::array<int, 4> unisonCounts { 1, 3, 5, 7 };
inline constexpr std::array<int, 4> polyChoices { 4, 8, 12, 16 };

namespace id
{
    // Oscillators
    inline constexpr auto oscAWave  = "oscA_wave";   inline constexpr auto oscARatio = "oscA_ratio";
    inline constexpr auto oscAFine  = "oscA_fine";   inline constexpr auto oscALevel = "oscA_level";
    inline constexpr auto oscBWave  = "oscB_wave";   inline constexpr auto oscBRatio = "oscB_ratio";
    inline constexpr auto oscBFine  = "oscB_fine";   inline constexpr auto oscBLevel = "oscB_level";
    inline constexpr auto oscCWave  = "oscC_wave";   inline constexpr auto oscCRatio = "oscC_ratio";
    inline constexpr auto oscCFine  = "oscC_fine";   inline constexpr auto oscCLevel = "oscC_level";
    inline constexpr auto noiseLevel = "noise_level";
    // Unison / pitch
    inline constexpr auto uniCount  = "uni_count";   inline constexpr auto uniDetune = "uni_detune";
    inline constexpr auto uniSpread = "uni_spread";  inline constexpr auto glideTime = "glide_time";
    // Comb
    inline constexpr auto comb1Ratio = "comb1_ratio"; inline constexpr auto comb1Fb = "comb1_fb";
    inline constexpr auto comb2Ratio = "comb2_ratio"; inline constexpr auto comb2Fb = "comb2_fb";
    inline constexpr auto combDamp  = "comb_damp";   inline constexpr auto combTrack = "comb_track";
    inline constexpr auto combMix   = "comb_mix";    inline constexpr auto combRoute = "comb_route";
    // Filter
    inline constexpr auto fltCutoff = "flt_cutoff";  inline constexpr auto fltReso  = "flt_reso";
    inline constexpr auto fltTrack  = "flt_track";   inline constexpr auto fltEnv   = "flt_env";
    // Envelopes
    inline constexpr auto ampA = "amp_a"; inline constexpr auto ampD = "amp_d";
    inline constexpr auto ampS = "amp_s"; inline constexpr auto ampR = "amp_r";
    inline constexpr auto modA = "mod_a"; inline constexpr auto modD = "mod_d";
    inline constexpr auto modS = "mod_s"; inline constexpr auto modR = "mod_r";
    inline constexpr auto penvAmt = "penv_amt"; inline constexpr auto penvTime = "penv_time";
    // LFOs
    inline constexpr auto driftRate = "drift_rate"; inline constexpr auto driftDepth = "drift_depth";
    inline constexpr auto vibRate   = "vib_rate";   inline constexpr auto vibDepth   = "vib_depth";
    // FX
    inline constexpr auto fxDrive = "fx_drive";
    inline constexpr auto choRate = "cho_rate"; inline constexpr auto choDepth = "cho_depth";
    inline constexpr auto choMix  = "cho_mix";  inline constexpr auto fxWidth  = "fx_width";
    inline constexpr auto revSize = "rev_size"; inline constexpr auto revDamp  = "rev_damp";
    inline constexpr auto revMix  = "rev_mix";  inline constexpr auto outGain  = "out_gain";
    // Macros + global
    inline constexpr auto macHollow = "mac_hollow"; inline constexpr auto macBloom = "mac_bloom";
    inline constexpr auto macSpread = "mac_spread"; inline constexpr auto macDrift = "mac_drift";
    inline constexpr auto macAir    = "mac_air";    inline constexpr auto macSag   = "mac_sag";
    inline constexpr auto poly      = "poly";
}

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

// Effective (macro-applied) parameter values for one audio block. Built on the
// audio thread from the raw APVTS atomics; every value here is a plain float —
// voices and FX smooth toward these targets themselves.
struct ParamSnapshot
{
    // Per-bank: wave morph 0..3, ratio (resolved float), fine cents, level 0..1
    struct Bank { float wave, ratio, fine, level; };
    Bank bankA, bankB, bankC;
    float noiseLevel = 0.0f;

    int   uniCount = 5;
    float uniDetuneCents = 18.0f, uniSpread = 0.7f, glideSeconds = 0.0f;

    float comb1Ratio = 1.0f, comb1Fb = 0.55f;   // fb in -0.98..0.98 (post macro, pre series derate)
    float comb2Ratio = 1.5f, comb2Fb = 0.40f;
    float combDampHz = 6000.0f, combTrack = 1.0f, combMix = 0.3f;
    bool  combSeries = false;

    float fltCutoffHz = 2800.0f, fltQ = 0.9f, fltTrack = 0.5f, fltEnvOct = 1.25f;

    float ampA = 0.35f, ampD = 0.8f, ampS = 0.8f, ampR = 2.5f;   // seconds
    float modA = 0.9f,  modD = 1.5f, modS = 0.4f, modR = 2.5f;
    float penvSemis = 0.0f, penvSeconds = 0.6f;

    float driftRateHz = 0.25f, driftDepthCents = 5.0f;
    float vibRateHz = 4.5f, vibDepthCents = 0.0f;

    float driveDb = 4.0f;
    float choRateHz = 0.4f, choDepth = 0.45f, choMix = 0.3f;
    float width = 1.0f;
    float revSize = 0.65f, revDamp = 0.5f, revMix = 0.25f;
    float outGainDb = -6.0f;

    int polyLimit = 12;
};

// Reads raw parameter atomics and applies the six macros (lerp-to-target
// composition per the design audit) to produce effective values. All atomic
// pointers are resolved once at construction — buildSnapshot is allocation-free
// and safe on the audio thread.
class ParamReader
{
public:
    explicit ParamReader (juce::AudioProcessorValueTreeState& state);
    ~ParamReader();
    void buildSnapshot (ParamSnapshot& out) const;

private:
    std::atomic<float>* p (const char* paramId) const;

    struct Ptrs;                     // one std::atomic<float>* per parameter
    std::unique_ptr<Ptrs> ptrs;
    juce::AudioProcessorValueTreeState& apvts;
};

} // namespace fog
