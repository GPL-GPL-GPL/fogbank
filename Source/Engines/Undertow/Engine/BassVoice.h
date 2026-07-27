#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include "SubOsc.h"
#include "RumbleComb.h"
#include "WTOsc.h"
#include "WavetableBank.h"
#include "TransientGen.h"
#include "../UndertowSnapshot.h"
#include "../../../Engine/ExpADSR.h"

namespace bass
{
// The mono Undertow voice. Two independent generator lanes rendered into two
// separate buffers (the crossover + FX lanes recombine them downstream):
//   SUB lane (mono):  SubOsc (sin + harm blend, 2x-oversampled asymmetric
//                     drive, DC blocker) -> sub ADSR.
//   TOP lane (stereo): WTOsc x unison (detune/spread) -> LR4 high-pass at the
//                     split -> SVF low-pass (env/keytrack/LFO) -> top ADSR;
//                     CLICK injected post-HP, pre-drive-lane.
// Pitch pipeline: glide (1-pole in note space) + whole-voice 808 drop
// (ExpDecay) + LFO1 pitch cents; the phase increment ramps per sample between
// control points so the wavetable mip always follows the smoothed
// instantaneous frequency (amendment 12).
//
// Overlap rules (amendment 10): envelopes only ever retrigger FROM THEIR
// CURRENT LEVEL; osc phase resets, drop, click and the velocity latch happen
// exclusively on FRESH notes (voice fully silent before the on).
class BassVoice
{
public:
    explicit BassVoice (const WavetableBank& bankRef) : bank (bankRef) {}

    void prepare (double sampleRate, int maxBlockSize, uint32_t seed);
    void setSnapshot (const UndertowSnapshot* s) noexcept { snap = s; }

    // fresh = voice fully silent before this on (phase/drop/click resets).
    // retrigger = re-gate envelopes from their CURRENT level (Retrig mode, or
    // a note landing on a releasing tail). Neither -> pure legato glide.
    void noteOn (int midiNote, float velocity01, bool fresh, bool retrigger);
    void noteOff() noexcept;
    void hardStop() noexcept;

    bool isActive() const noexcept
    {
        return subEnv.isActive() || topEnv.isActive() || click.isActive();
    }
    // A note starting now would be a FRESH note.
    bool isSilent() const noexcept { return ! isActive(); }

    // For the AIR shimmer gate (amendment 17).
    float topEnvLevel() const noexcept { return topEnv.getLevel(); }
    float velocity() const noexcept { return vel01; }

    // The sub half-band decimator's latency (output rate); the FX chain
    // subtracts it from the sub-lane alignment delay (audit fix 10).
    float subPathLatency() const noexcept { return sub.getLatencySamples(); }

    // Smoothed voice frequency (drop/glide included) — feeds the FX chain's
    // keytracked AIR band-pass.
    float currentFrequency() const noexcept { return lastFreq; }

    // Adds into both lane buffers; subMono uses channel 0 only.
    void render (juce::AudioBuffer<float>& subMono, juce::AudioBuffer<float>& topStereo,
                 int startSample, int numSamples);

private:
    static constexpr int subBlock = 32;
    static constexpr int maxUnison = 5;

    // One 2nd-order TDF2 high-pass stage; two in series = LR4.
    struct HpStage
    {
        float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f, a1 = 0.0f, a2 = 0.0f;
        float z1 = 0.0f, z2 = 0.0f;
        float process (float x) noexcept
        {
            const float y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return y;
        }
        void reset() noexcept { z1 = z2 = 0.0f; }
    };

    void updateControlRate (int subLen);
    void setHpCoefficients (float freqHz);

    const WavetableBank& bank;
    const UndertowSnapshot* snap = nullptr;

    SubOsc sub;
    RumbleComb rumble;
    WTOsc wt[maxUnison];
    TransientGen click;
    fog::ExpADSR subEnv, topEnv, modEnv;
    fog::ExpDecay dropEnv;
    juce::dsp::StateVariableTPTFilter<float> svf;
    HpStage hp[2][2];   // [channel][stage]

    // Latched at note-on (fresh notes only re-latch phases; stepped params
    // latch on every note-on so a stack transition picks up new settings).
    struct Latched
    {
        int   table = 2;
        float coarseSemis = 12.0f;
        int   uniCount = 3;
    } latched;

    // Pitch pipeline
    float targetNote = 36.0f, currentNote = 36.0f;
    float lastFreq = 65.4f;
    float incCur = 0.0f, incStep = 0.0f;      // sub-lane cycles/sample ramp
    float topRatio = 2.0f;

    // Per-copy control-rate settings
    float detRatio[maxUnison] {};
    float panL[maxUnison] {}, panR[maxUnison] {};
    float uniGain = 1.0f;

    // Smoothers (time constants set in prepare, persist across chunks)
    float morphCur = 0.3f, morphStep = 0.0f;
    float cutoffSm = 2200.0f;
    float splitSm = 110.0f;
    float topLevelSm = 0.45f, subGateSm = 0.0f;
    float velGainSm = 1.0f, velGainTarget = 1.0f;
    float smoothCtl = 0.25f;                  // control-rate one-pole (~10 ms)

    float vel01 = 0.0f;
    uint32_t rng = 1;
    float subScratch[subBlock] {};
    double fs = 48000.0;

    static_assert (subBlock <= SubOsc::maxBlock, "SubOsc block capacity");
};

} // namespace bass
