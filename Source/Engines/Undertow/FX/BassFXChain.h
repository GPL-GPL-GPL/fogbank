#pragma once

#include <juce_dsp/juce_dsp.h>
#include "../../../FX/EnsembleChorus.h"
#include "StereoDelay.h"
#include "../UndertowSnapshot.h"

namespace bass
{
// Two-lane Undertow bus (design amendments 4/11/15/17):
//   SUB lane (mono):  matched LR4 low-pass at the split -> sub gain ->
//                     fractional delay equal to the TOP drive oversampler's
//                     latency (lane alignment).
//   TOP lane (stereo): CRUNCH drive (always-run 4x oversampling; Soft tanh /
//                     hard Clip / triangle Fold, mode changes crossfaded) ->
//                     LR4 re-high-pass at the split (nonlinearities regenerate
//                     below-split products) -> EnsembleChorus -> StereoDelay
//                     (ping-pong) -> M/S width -> AIR (1st-order 6 kHz shelf +
//                     envelope-gated shimmer noise HP'd at 4 kHz, pre-reverb)
//                     -> reverb (wet input HP 300 Hz, 12 dB/oct).
// Sum -> out gain -> DC blocker -> STEREO-LINKED soft limiter (one gain from
// max(|L|,|R|) applied to both channels so the mono sub never decorrelates).
class BassFXChain
{
public:
    void prepare (double sampleRate, int maxBlockSize);

    // Audio-thread safe: logical invalidation + a deferred reverb flush only —
    // no bulk buffer clears (audit fix 5). The oversamplers' retained state is
    // a handful of IIR registers whose residue sits far below the shell's
    // post-reset fade-in, so it is intentionally left untouched. The reverb's
    // delay network is decay-flushed over the following blocks (tiny room,
    // zero input, wet muted) instead of being memset here.
    void reset() noexcept;

    void setParams (const UndertowSnapshot& s, double bpm);

    // The sub lane's own decimator latency (audit fix 10): the alignment
    // delay becomes max(0, driveOversamplerLatency - subPathLatency).
    void setSubPathLatencySamples (float samples) { subLatency = samples; }

    // Smoothed voice frequency (per chunk): centres the keytracked AIR
    // band-pass shimmer layer so the noise belongs to the note.
    void setVoiceFrequency (float hz) { voiceFreqTarget = juce::jlimit (20.0f, 4000.0f, hz); }

    // Consumes both lane buffers; the summed + mastered result replaces the
    // contents of topStereo (channels 0/1).
    void process (juce::AudioBuffer<float>& subMono, juce::AudioBuffer<float>& topStereo,
                  int numSamples);

    int getLatencySamples() const { return (int) std::round (oversampler.getLatencyInSamples()); }

private:
    struct Biq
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
    static void butterworth (Biq& s, float freqHz, float fsHz, bool highpass);

    void updateCrossover();

    // 4x always-run oversampler for the crunch drive (Soft only needs 2x, but
    // Clip/Fold need 4x — one instance at 4x keeps latency constant).
    juce::dsp::Oversampling<float> oversampler { 2, 2,
        juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR };
    fog::EnsembleChorus chorus;
    StereoDelay delay;
    juce::Reverb reverb;
    juce::AudioBuffer<float> wetBuffer;

    // Crossover: LR4 LP (sub lane, mono) + LR4 re-HP (top lane, stereo).
    Biq subLp[2];
    Biq topHp[2][2];   // [channel][stage]
    float splitSm = 110.0f, splitTarget = 110.0f;

    // SUB lane gain + alignment delay (fractional read at the drive
    // oversampler's latency minus the sub path's own decimator latency).
    // The ring index stays modular (audit fix 1): interpolation happens
    // entirely in the small [0, 64) domain so float precision never degrades.
    float subGainSm = 0.85f, subGainTarget = 0.85f;
    float subLatency = 0.0f;
    std::array<float, 64> subRing {};
    uint32_t subRingIdx = 0;   // always kept in [0, 64)

    // Drive (smoothed at the 4x rate), mode crossfade state.
    float driveLinSm = 1.0f, driveLinTarget = 1.0f;
    float makeupSm = 1.0f, makeupTarget = 1.0f;
    float smoothUp = 0.0005f;          // one-pole at the 4x rate
    int   modeCur = 0, modePrev = 0;
    float modeXf = 1.0f, modeXfInc = 0.001f;

    // Width / AIR / reverb / master.
    float widthSm = 1.0f, widthTarget = 1.0f;
    float shelfGainSm = 1.0f, shelfGainTarget = 1.0f;
    float airLp[2] {};                  // 1st-order 6 kHz shelf splitter
    float airLpCoef = 0.5f;
    Biq   airNoiseHp[2];                // 2nd-order HP 4 kHz on the shimmer
    // Keytracked shimmer layer: TPT SVF band-pass at 8x the voice frequency
    // (clamped 2..12 kHz), Q ~1.2; mixed 60% against 40% of the HP layer.
    float airBpG = 0.3f, airBpA1 = 1.0f;
    float airBpS1[2] {}, airBpS2[2] {};
    float voiceFreqSm = 110.0f, voiceFreqTarget = 110.0f;
    float airGateSm = 0.0f, airGateTarget = 0.0f;
    float airNoiseAmt = 0.0f;
    bool  airOn = false;
    uint32_t noiseRng[2] { 812387u, 90773u };
    Biq   revHp[2];                     // wet-input HP 300 Hz 12 dB/oct
    float revDryComp = 1.0f;
    juce::Reverb::Parameters revUserParams;
    int   revFlushRemaining = 0;        // deferred post-reset decay flush
    int   revFlushLength = 48000;

    float gainSm = 0.7f, gainTarget = 0.7f;
    float smooth = 0.001f;              // one-pole at the base rate
    float dcState[2][2] {};
    float dcR = 0.999f;
    double fs = 48000.0;
};

} // namespace bass
