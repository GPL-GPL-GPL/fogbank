#include "PresetManager.h"
#include "../Params.h"
#include "../Engines/Undertow/UndertowParams.h"

namespace fog
{
// Ratio choice indices, for readability:
//   osc ratios  {0.25,0.5,0.75,1,1.25,1.5,2,2.5,3,3.5,4,5,6,7,8} -> idx 0..14
//   comb ratios {0.25,0.5,0.75,1,1.25,1.5,2,3,4}                 -> idx 0..8
//   fog unison  {1,3,5,7} -> idx 0..3;  bass unison {1,2,3,4,5} -> idx 0..4

const std::vector<FactoryPreset>& factoryPresets()
{
    using namespace id;
    namespace b = bass::id;
    static const std::vector<FactoryPreset> presets = {

        // ============================ FOGBANK ============================
        // The default patch is the first preset: warm saw stack, 5-voice
        // unison, 30% comb sheen, chorus + reverb.
        { "fog", "First Light", {} },

        // Teaching blank slate: one pure sine, no unison, combs and all FX off.
        // Start here, then add one knob at a time to hear what each does.
        { "fog", "Init (Pure Sine)", {
            { oscAWave, 0.0f }, { oscAFine, 0.0f },
            { oscBLevel, 0.0f }, { oscCLevel, 0.0f },
            { uniCount, 0.0f }, { uniDetune, 0.0f }, { uniSpread, 0.0f },
            { comb1Fb, 0.0f }, { comb2Fb, 0.0f }, { combMix, 0.0f },
            { fltCutoff, 20000.0f }, { fltReso, 0.0f }, { fltEnv, 0.0f },
            { ampA, 5.0f }, { ampD, 300.0f }, { ampR, 400.0f },
            { driftDepth, 0.0f },
            { fxDrive, 0.0f }, { choMix, 0.0f }, { revMix, 0.0f },
            { macHollow, 0.0f }, { macBloom, 0.0f }, { macSpread, 0.0f },
            { macDrift, 0.0f }, { macAir, 0.0f }, { macSag, 0.0f } } },

        { "fog", "Glass Cathedral", {
            { oscAWave, 0.3f }, { oscARatio, 6.0f },            // near-sine at 2x
            { oscBWave, 1.0f }, { oscBRatio, 8.0f }, { oscBLevel, 0.5f },   // tri at 3x
            { oscCLevel, 0.4f },
            { comb1Fb, 80.0f }, { comb2Fb, 65.0f }, { combDamp, 12000.0f }, { combMix, 40.0f },
            { fltCutoff, 6000.0f },
            { ampA, 900.0f }, { ampR, 6000.0f },
            { revSize, 85.0f }, { revMix, 40.0f },
            { macAir, 0.5f }, { macBloom, 0.45f } } },

        { "fog", "Hollow Choir", {
            { oscAWave, 1.0f }, { oscBWave, 1.1f },
            { uniDetune, 12.0f },
            { comb1Fb, -60.0f }, { comb2Fb, -45.0f }, { combRoute, 1.0f },
            { combTrack, 0.0f }, { combDamp, 2500.0f }, { combMix, 55.0f },
            { fltCutoff, 1800.0f },
            { ampA, 600.0f }, { ampR, 4000.0f } } },

        { "fog", "Seabed Drone", {
            { oscALevel, 0.5f },
            { oscCWave, 0.0f }, { oscCLevel, 0.9f },
            { comb1Fb, 70.0f }, { combDamp, 1500.0f }, { combMix, 35.0f },
            { fltCutoff, 600.0f },
            { ampA, 2000.0f }, { ampR, 15000.0f },
            { revMix, 35.0f },
            { macDrift, 0.7f } } },

        { "fog", "Harbor Foghorn", {
            { oscAWave, 3.0f },                                  // pulse
            { oscBWave, 1.0f }, { oscBRatio, 1.0f }, { oscBLevel, 0.75f },  // tri at 0.5x
            { oscCLevel, 0.3f },
            { uniCount, 1.0f }, { uniDetune, 8.0f },             // unison 3, tight
            { comb1Fb, -85.0f }, { comb2Fb, -70.0f },            // ratios 1 & 1.5 (defaults)
            { combDamp, 1200.0f }, { combMix, 55.0f },
            { fltCutoff, 900.0f },
            { ampA, 8.0f }, { ampD, 700.0f }, { ampS, 0.55f }, { ampR, 1800.0f },
            { penvAmt, -2.0f }, { penvTime, 600.0f },
            { noiseLevel, 0.10f },
            { fxDrive, 10.0f }, { choMix, 15.0f }, { revMix, 20.0f } } },

        { "fog", "Brass Stab", {
            { oscAFine, 0.0f }, { oscALevel, 0.85f },
            { oscBFine, 9.0f },
            { oscCLevel, 0.5f },
            { uniCount, 1.0f }, { uniDetune, 10.0f },
            { comb1Fb, 35.0f }, { comb2Fb, 25.0f }, { combRoute, 1.0f },
            { combDamp, 4500.0f },
            { fltCutoff, 1400.0f }, { fltEnv, 60.0f },
            { ampA, 5.0f }, { ampD, 400.0f }, { ampS, 0.5f }, { ampR, 600.0f },
            { modA, 5.0f }, { modD, 400.0f }, { modS, 0.3f },
            { penvAmt, -1.0f }, { penvTime, 150.0f },
            { fxDrive, 8.0f } } },

        { "fog", "Tugboat", {
            { oscAWave, 3.0f }, { oscBWave, 1.0f }, { oscBRatio, 1.0f }, { oscBLevel, 0.7f },
            { uniCount, 1.0f }, { uniDetune, 8.0f },
            { comb1Ratio, 2.0f }, { comb1Fb, -80.0f }, { comb2Fb, -60.0f },   // comb1 at 0.75x
            { combDamp, 1000.0f }, { combMix, 60.0f },
            { fltCutoff, 700.0f },
            { ampA, 10.0f }, { ampD, 500.0f }, { ampS, 0.6f }, { ampR, 900.0f },
            { penvAmt, -3.0f }, { penvTime, 500.0f },
            { noiseLevel, 0.15f },
            { fxDrive, 16.0f }, { revMix, 15.0f } } },

        { "fog", "Distant Horn", {
            { oscAWave, 3.0f }, { oscBWave, 1.0f }, { oscBRatio, 1.0f }, { oscBLevel, 0.7f },
            { uniCount, 1.0f },
            { comb1Fb, -75.0f }, { comb2Fb, -55.0f },
            { combDamp, 900.0f }, { combMix, 45.0f },
            { fltCutoff, 500.0f },
            { ampA, 40.0f }, { ampD, 800.0f }, { ampS, 0.5f }, { ampR, 3000.0f },
            { penvAmt, -2.0f }, { penvTime, 800.0f },
            { fxDrive, 6.0f }, { revSize, 90.0f }, { revMix, 60.0f },
            { outGain, -9.0f } } },

        { "fog", "Signal Lamp", {
            { uniCount, 0.0f },                                  // single voice
            { comb1Fb, 90.0f }, { comb2Fb, 80.0f },
            { combDamp, 8000.0f }, { combMix, 65.0f },
            { fltCutoff, 5000.0f },
            { ampA, 1.0f }, { ampD, 300.0f }, { ampS, 0.0f }, { ampR, 400.0f },
            { fxDrive, 0.0f }, { choMix, 20.0f } } },

        { "fog", "Kelp Forest", {
            { noiseLevel, 0.25f },
            { comb1Fb, 60.0f }, { comb2Fb, -50.0f }, { combMix, 50.0f },
            { fltCutoff, 1200.0f },
            { ampA, 3000.0f }, { ampR, 12000.0f },
            { vibRate, 0.3f }, { vibDepth, 8.0f },
            { revSize, 80.0f }, { revMix, 45.0f },
            { macDrift, 0.9f }, { macAir, 0.7f } } },

        // ============================ UNDERTOW ===========================
        // (Inert until the engine ships in S8; params exist from schema v3.)

        { "bass", "Init Deep Clean", {
            { b::topLevel, 0.15f }, { b::uniCount, 0.0f },
            { b::airShelf, 0.0f }, { b::airNoise, 0.0f },
            { b::rumble, 0.0f } } },

        { "bass", "808 Knock", {
            { b::dropAmt, 24.0f }, { b::dropTime, 55.0f },
            { b::subD, 1600.0f }, { b::subS, 0.0f },
            { b::clickLevel, 0.5f }, { b::clickTone, 3000.0f },
            { b::trigMode, 0.0f },                      // Retrig
            { b::rumble, 35.0f },
            { b::macWeight, 0.6f } } },

        { "bass", "Reese Wide", {
            { b::topMorph, 0.5f }, { b::uniCount, 4.0f },  // 5 voices
            { b::uniDetune, 22.0f }, { b::uniSpread, 90.0f },
            { b::choAmt, 35.0f }, { b::width, 120.0f },
            { b::driveDb, 10.0f }, { b::split, 140.0f } } },

        { "bass", "Chrome Bell Bass", {
            { b::topTable, 0.0f },                      // Glass
            { b::lfo1Morph, 45.0f }, { b::modMorph, 60.0f }, { b::modD, 500.0f },
            { b::driveMode, 2.0f }, { b::driveDb, 12.0f },  // Fold
            { b::macAir, 0.4f } } },

        { "bass", "Dark Garage", {
            { b::topTable, 1.0f }, { b::topMorph, 0.35f },  // Talk
            { b::topCoarse, 0.0f },
            { b::fltCutoff, 900.0f }, { b::fltEnv, 55.0f },
            { b::dlyTime, 4.0f }, { b::dlyMix, 22.0f }, { b::dlyFb, 45.0f },  // 1/8.
            { b::ampD, 350.0f }, { b::ampS, 0.0f } } },

        { "bass", "Rusted Circuit", {
            { b::driveMode, 1.0f }, { b::driveDb, 24.0f },  // Clip
            { b::topTable, 3.0f },                      // Fold table
            { b::clickLevel, 0.4f }, { b::subHarm, 40.0f }, { b::airNoise, 25.0f } } },

        { "bass", "Cathedral Sub", {
            { b::subD, 900.0f }, { b::subS, 0.8f },
            { b::ampA, 900.0f },                        // top blooms while sub stays tight
            { b::revMix, 25.0f }, { b::revSize, 70.0f }, { b::airShelf, 8.0f },
            { b::rumble, 30.0f } } },

        { "bass", "Lazy Slider", {
            { b::macSlide, 0.8f }, { b::glide, 200.0f },
            { b::topTable, 1.0f },                      // Talk
            { b::lfo1Pitch, 15.0f } } },

        { "bass", "Neuro Growl", {
            { b::lfo1Morph, 70.0f }, { b::lfo1Cutoff, 60.0f },
            { b::driveDb, 16.0f }, { b::driveMode, 2.0f },  // Fold
            { b::width, 110.0f }, { b::subLevel, 0.9f },
            { b::rumble, 25.0f } } },

        { "bass", "Mariana", {
            { b::topTable, 0.0f }, { b::topMorph, 0.15f },  // Glass
            { b::topCoarse, 3.0f },                     // +19
            { b::uniCount, 1.0f },                      // 2 voices
            { b::dlyMix, 30.0f }, { b::dlyTime, 1.0f },     // 1/16
            { b::revMix, 12.0f },
            { b::rumble, 40.0f },
            { b::macWeight, 0.5f }, { b::macAir, 0.3f } } },
    };
    return presets;
}

} // namespace fog

