#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <array>

namespace bass
{
// Stepped choice tables shared by DSP and layout (index order is frozen).
inline constexpr std::array<float, 5> topCoarseSemis { 0.0f, 7.0f, 12.0f, 19.0f, 24.0f };
inline constexpr std::array<int, 5>   uniCounts { 1, 2, 3, 4, 5 };
// Delay divisions in beats (matches the choice order below).
inline constexpr std::array<double, 6> delayDivBeats { 0.125, 0.25, 0.375, 0.5, 0.75, 1.0 };

namespace id
{
    // SUB (7)
    inline constexpr auto subLevel = "bass_sub_level"; inline constexpr auto subHarm = "bass_sub_harm";
    inline constexpr auto subDrive = "bass_sub_drive";
    inline constexpr auto subA = "bass_sub_a"; inline constexpr auto subD = "bass_sub_d";
    inline constexpr auto subS = "bass_sub_s"; inline constexpr auto subR = "bass_sub_r";
    // SPLIT / CLICK (4)
    inline constexpr auto split = "bass_split";
    inline constexpr auto clickLevel = "bass_click_level"; inline constexpr auto clickTone = "bass_click_tone";
    inline constexpr auto clickDecay = "bass_click_decay";
    // TOP OSC (8)
    inline constexpr auto topTable = "bass_top_table"; inline constexpr auto topMorph = "bass_top_morph";
    inline constexpr auto topLevel = "bass_top_level"; inline constexpr auto topCoarse = "bass_top_coarse";
    inline constexpr auto topFine = "bass_top_fine";
    inline constexpr auto uniCount = "bass_uni_count"; inline constexpr auto uniDetune = "bass_uni_detune";
    inline constexpr auto uniSpread = "bass_uni_spread";
    // TOP FILTER (4)
    inline constexpr auto fltCutoff = "bass_flt_cutoff"; inline constexpr auto fltReso = "bass_flt_reso";
    inline constexpr auto fltEnv = "bass_flt_env"; inline constexpr auto fltTrack = "bass_flt_track";
    // ENVELOPES (7)
    inline constexpr auto ampA = "bass_amp_a"; inline constexpr auto ampD = "bass_amp_d";
    inline constexpr auto ampS = "bass_amp_s"; inline constexpr auto ampR = "bass_amp_r";
    inline constexpr auto modA = "bass_mod_a"; inline constexpr auto modD = "bass_mod_d";
    inline constexpr auto modMorph = "bass_mod_morph";
    // PITCH (4)
    inline constexpr auto dropAmt = "bass_drop_amt"; inline constexpr auto dropTime = "bass_drop_time";
    inline constexpr auto glide = "bass_glide"; inline constexpr auto trigMode = "bass_trig_mode";
    // LFO DEPTHS (6)
    inline constexpr auto lfo1Morph = "bass_lfo1_morph_amt"; inline constexpr auto lfo1Cutoff = "bass_lfo1_cutoff_amt";
    inline constexpr auto lfo1Pitch = "bass_lfo1_pitch_amt";
    inline constexpr auto lfo2Drive = "bass_lfo2_drive_amt"; inline constexpr auto lfo2Width = "bass_lfo2_width_amt";
    inline constexpr auto lfo2Sub = "bass_lfo2_sub_amt";
    // Appended post-freeze (owner feel pass); registered at the END of
    // addParameters — existing param order is never disturbed.
    inline constexpr auto lfo2Air = "bass_lfo2_air_amt";
    // FX (12)
    inline constexpr auto driveDb = "bass_drive_db"; inline constexpr auto driveMode = "bass_drive_mode";
    inline constexpr auto choAmt = "bass_cho_amt";
    inline constexpr auto dlyTime = "bass_dly_time"; inline constexpr auto dlyFb = "bass_dly_fb";
    inline constexpr auto dlyMix = "bass_dly_mix";
    inline constexpr auto revMix = "bass_rev_mix"; inline constexpr auto revSize = "bass_rev_size";
    inline constexpr auto airShelf = "bass_air_shelf"; inline constexpr auto airNoise = "bass_air_noise";
    inline constexpr auto width = "bass_width"; inline constexpr auto outGain = "bass_out_gain";
    // MACROS (6)
    inline constexpr auto macWeight = "bass_mac_weight"; inline constexpr auto macMorph = "bass_mac_morph";
    inline constexpr auto macCrunch = "bass_mac_crunch"; inline constexpr auto macAir = "bass_mac_air";
    inline constexpr auto macSpace = "bass_mac_space"; inline constexpr auto macSlide = "bass_mac_slide";
    // RUMBLE (appended post-freeze, owner feel pass)
    inline constexpr auto rumble = "bass_rumble";
}

// Registers all Undertow parameters (58) + its two LFO slots. Part of the
// frozen union manifest: registered from schema v3 onward, inert until the
// engine ships.
void addParameters (juce::AudioProcessorValueTreeState::ParameterLayout& layout);

} // namespace bass
