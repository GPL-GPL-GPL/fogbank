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

// Parameter IDs are namespaced per engine ("fog_" = the Fogbank engine) so a
// future multi-engine host binary can declare the union of all engines'
// parameters without collisions. IDs are a host-facing contract: never reuse
// or rename once shipped.
namespace id
{
    // Oscillators
    inline constexpr auto oscAWave  = "fog_oscA_wave";   inline constexpr auto oscARatio = "fog_oscA_ratio";
    inline constexpr auto oscAFine  = "fog_oscA_fine";   inline constexpr auto oscALevel = "fog_oscA_level";
    inline constexpr auto oscBWave  = "fog_oscB_wave";   inline constexpr auto oscBRatio = "fog_oscB_ratio";
    inline constexpr auto oscBFine  = "fog_oscB_fine";   inline constexpr auto oscBLevel = "fog_oscB_level";
    inline constexpr auto oscCWave  = "fog_oscC_wave";   inline constexpr auto oscCRatio = "fog_oscC_ratio";
    inline constexpr auto oscCFine  = "fog_oscC_fine";   inline constexpr auto oscCLevel = "fog_oscC_level";
    inline constexpr auto noiseLevel = "fog_noise_level";
    // Unison / pitch
    inline constexpr auto uniCount  = "fog_uni_count";   inline constexpr auto uniDetune = "fog_uni_detune";
    inline constexpr auto uniSpread = "fog_uni_spread";  inline constexpr auto glideTime = "fog_glide_time";
    // Comb
    inline constexpr auto comb1Ratio = "fog_comb1_ratio"; inline constexpr auto comb1Fb = "fog_comb1_fb";
    inline constexpr auto comb2Ratio = "fog_comb2_ratio"; inline constexpr auto comb2Fb = "fog_comb2_fb";
    inline constexpr auto combDamp  = "fog_comb_damp";   inline constexpr auto combTrack = "fog_comb_track";
    inline constexpr auto combMix   = "fog_comb_mix";    inline constexpr auto combRoute = "fog_comb_route";
    // Filter
    inline constexpr auto fltCutoff = "fog_flt_cutoff";  inline constexpr auto fltReso  = "fog_flt_reso";
    inline constexpr auto fltTrack  = "fog_flt_track";   inline constexpr auto fltEnv   = "fog_flt_env";
    // Envelopes
    inline constexpr auto ampA = "fog_amp_a"; inline constexpr auto ampD = "fog_amp_d";
    inline constexpr auto ampS = "fog_amp_s"; inline constexpr auto ampR = "fog_amp_r";
    inline constexpr auto modA = "fog_mod_a"; inline constexpr auto modD = "fog_mod_d";
    inline constexpr auto modS = "fog_mod_s"; inline constexpr auto modR = "fog_mod_r";
    inline constexpr auto penvAmt = "fog_penv_amt"; inline constexpr auto penvTime = "fog_penv_time";
    // LFOs
    inline constexpr auto driftRate = "fog_drift_rate"; inline constexpr auto driftDepth = "fog_drift_depth";
    inline constexpr auto vibRate   = "fog_vib_rate";   inline constexpr auto vibDepth   = "fog_vib_depth";
    // FX
    inline constexpr auto fxDrive = "fog_fx_drive";
    inline constexpr auto choRate = "fog_cho_rate"; inline constexpr auto choDepth = "fog_cho_depth";
    inline constexpr auto choMix  = "fog_cho_mix";  inline constexpr auto fxWidth  = "fog_fx_width";
    inline constexpr auto revSize = "fog_rev_size"; inline constexpr auto revDamp  = "fog_rev_damp";
    inline constexpr auto revMix  = "fog_rev_mix";  inline constexpr auto outGain  = "fog_out_gain";
    // Macros + global
    inline constexpr auto macHollow = "fog_mac_hollow"; inline constexpr auto macBloom = "fog_mac_bloom";
    inline constexpr auto macSpread = "fog_mac_spread"; inline constexpr auto macDrift = "fog_mac_drift";
    inline constexpr auto macAir    = "fog_mac_air";    inline constexpr auto macSag   = "fog_mac_sag";
    inline constexpr auto poly      = "fog_poly";
    // LFO depth params (slot x destination), versionHint 2
    inline constexpr auto lfo1Cutoff = "fog_lfo1_cutoff_amt";   inline constexpr auto lfo2Cutoff = "fog_lfo2_cutoff_amt";
    inline constexpr auto lfo1CombMix = "fog_lfo1_combmix_amt"; inline constexpr auto lfo2CombMix = "fog_lfo2_combmix_amt";
    inline constexpr auto lfo1CombDamp = "fog_lfo1_combdamp_amt"; inline constexpr auto lfo2CombDamp = "fog_lfo2_combdamp_amt";
    inline constexpr auto lfo1Wave = "fog_lfo1_wave_amt";       inline constexpr auto lfo2Wave = "fog_lfo2_wave_amt";
    inline constexpr auto lfo1Drift = "fog_lfo1_driftdepth_amt"; inline constexpr auto lfo2Drift = "fog_lfo2_driftdepth_amt";
}

// Contributes all Fogbank parameters (plus its two LFO slots) to the host's
// union layout.
void addParameters (juce::AudioProcessorValueTreeState::ParameterLayout& layout);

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
