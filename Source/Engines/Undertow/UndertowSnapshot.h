#pragma once

namespace bass
{
// Effective (macro- and LFO-applied) parameter values for one audio chunk.
// Built on the audio thread from raw APVTS atomics by UndertowReader (see
// UndertowEngine.cpp); every value is a plain float in DSP units — the voice
// and FX smooth toward these targets themselves with sample-rate-defined time
// constants that persist across chunk boundaries (design amendment 18).
struct UndertowSnapshot
{
    // SUB
    float subLevel = 0.85f;          // 0..1, LFO2 duck + WEIGHT applied
    float subHarm = 0.15f;           // 0..1
    float subDriveDb = 3.0f;
    float rumble01 = 0.12f;          // key-tracked sub comb amount, WEIGHT applied
    float subA = 0.004f, subD = 0.8f, subS = 0.85f, subR = 0.12f;   // seconds

    // SPLIT / CLICK
    float splitHz = 110.0f;
    float clickLevel = 0.25f;        // 0..1
    float clickToneHz = 2000.0f;
    float clickDecaySec = 0.009f;

    // TOP OSC
    int   topTable = 2;              // GLASS/TALK/REESE/FOLD (note-latched)
    float topMorph = 0.30f;          // 0..1, macro MORPH + LFO1 applied
    float topLevel = 0.45f;          // 0..1
    float topCoarseSemis = 12.0f;    // resolved from the choice table
    float topFineCents = 0.0f;
    int   uniCount = 3;              // note-latched
    float uniDetuneCents = 12.0f;
    float uniSpread = 0.6f;          // 0..1

    // FILTER
    float fltCutoffHz = 2200.0f;     // CRUNCH/AIR/LFO1 applied
    float fltQ = 0.9f;               // resolved SVF Q
    float fltEnvOct = 1.4f;          // +-4 oct at +-100 %
    float fltTrack = 0.4f;           // 0..1

    // ENVELOPES
    float ampA = 0.002f, ampD = 0.6f, ampS = 0.7f, ampR = 0.18f;
    float modA = 0.001f, modD = 0.35f;
    float modMorph = 0.1f;           // +-0.5 morph at +-100 %

    // PITCH
    float dropSemis = 0.0f, dropTimeSec = 0.06f;
    float glideSec = 0.04f;
    int   trigMode = 1;              // 0 = Retrig, 1 = Legato
    float lfoPitchCents = 0.0f;      // LFO1 pitch, whole-voice

    // FX
    float driveDb = 6.0f;            // LFO2 drive applied
    int   driveMode = 0;             // Soft / Clip / Fold
    float choAmt = 0.15f;            // 0..1
    int   dlyDiv = 3;                // index into delayDivBeats
    float dlyFb = 0.35f;             // 0..0.9 exact loop gain
    float dlyMix = 0.0f;             // 0..1
    float revMix = 0.06f, revSize = 0.30f;
    float airShelfDb = 2.5f;
    float airNoise = 0.08f;          // 0..1
    float width = 1.0f;              // 0..1.5, LFO2 applied
    float outGainDb = -3.0f;

    // AIR gate inputs (amendment 17): smoothed by the FX chain itself.
    float airGate = 0.0f;            // topAmpEnv * velocity * topEnabled
    bool  topEnabled = true;
};

} // namespace bass
