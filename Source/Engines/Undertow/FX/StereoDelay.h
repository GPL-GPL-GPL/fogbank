#pragma once

#include <juce_dsp/juce_dsp.h>
#include <vector>

namespace bass
{
// Tempo-synced ping-pong delay. Input feeds the L line; L feeds R and R feeds
// L, so one trip through EITHER line multiplies by exactly the scalar loop
// gain g (clamped <= 0.9; the feedback one-poles have peak gain <= 1, so g is
// an upper bound on true loop gain — amendment 16). Feedback path is
// band-limited by a 250 Hz HP + 6 kHz LP one-pole pair. Delay-time changes
// crossfade between dual read heads (the CombSection pattern) so tempo or
// division jumps never zipper. reset() is logical invalidation only.
class StereoDelay
{
public:
    void prepare (double sampleRate, int maxBlockSize);
    void reset() noexcept;

    // delaySamples is the target time; fb = exact per-hop loop gain 0..0.9.
    void setParams (float delaySamples, float feedbackGain, float mix01);
    void process (juce::AudioBuffer<float>& buffer, int numSamples);

private:
    float readLine (int ch, float delay) const noexcept;

    std::vector<float> line[2];
    uint32_t mask = 0, writeIdx = 0;
    uint32_t valid = 0;                 // samples since last logical reset

    float delayCur = 4800.0f, delayOld = 4800.0f, delayTarget = 4800.0f;
    float xfade = 1.0f, xfadeInc = 0.001f;
    float fbGain = 0.35f;
    float mixSm = 0.0f, mixTarget = 0.0f;
    float smooth = 0.001f;

    // Feedback path filters (one-pole HP 250 Hz + LP 6 kHz), per line.
    float hpLp[2] {}, lpState[2] {};
    float hpCoef = 0.03f, lpCoef = 0.5f;

    float maxDelay = 4.0f;
    double fs = 48000.0;
};

} // namespace bass
