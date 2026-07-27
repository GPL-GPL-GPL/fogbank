#pragma once

#include <vector>
#include <cmath>
#include <cstdint>

namespace fog
{
// Two key-tracked stereo feedback combs — the signature of the instrument.
//
//   in -> (+) -> fractional delay -> out
//          ^                        |
//          +--- g * onePoleLP <-----+        g in -0.98..+0.98
//
// Positive g resonates at k*f (delay fs/f); negative g at odd multiples
// (delay fs/(2f)) — the hollow "closed pipe" foghorn tone. Polarity changes
// crossfade between two read heads (~30 ms) instead of jumping the delay.
// Delay is compensated for the in-loop damping filter's phase delay so dark
// settings stay in tune. Final delay is clamped to >= 4 samples with the wet
// path faded out as tuning approaches the clamp (never an acausal loop).
class CombSection
{
public:
    struct Params
    {
        float ratio1 = 1.0f, fb1 = 0.55f;
        float ratio2 = 1.5f, fb2 = 0.40f;
        float dampHz = 6000.0f;
        float keytrack = 1.0f;      // 0..1
        float mix = 0.3f;           // 0..1
        bool  series = false;
    };

    void prepare (double sampleRate, int maxBlockSize);
    void noteStart();                                  // logical reset, no bulk clears
    void setTargets (float voiceFreqHz, const Params& p);   // once per sub-block
    void process (float* left, float* right, int numSamples);
    float wetEnergy() const { return energy; }

private:
    struct Line
    {
        std::vector<float> buf;
        uint32_t mask = 0;
        uint32_t writeIdx = 0;
        uint32_t valid = 0;         // samples written since last logical reset
        float dampState = 0.0f;

        float read (float delaySamples) const
        {
            // buf[writeIdx] holds x[n-1] when this is called (write happens
            // after read), so x[n-D] lives at writeIdx + 1 - D.
            if ((float) valid < delaySamples)
                return 0.0f;        // older than this note — logically silent
            const float rp = (float) writeIdx + 1.0f - delaySamples;
            const int   i0 = (int) std::floor (rp);
            const float fr = rp - (float) i0;
            const float a = buf[(uint32_t) i0 & mask];
            const float b = buf[(uint32_t) (i0 + 1) & mask];
            return a + fr * (b - a);
        }

        void write (float v)
        {
            writeIdx = (writeIdx + 1) & mask;
            buf[writeIdx] = v;
            if (valid <= mask) ++valid;
        }
    };

    struct Comb
    {
        Line line[2];               // L, R
        // Smoothed states
        float g = 0.0f;             // current signed feedback
        float delay[2] { 100.0f, 100.0f };
        float dampCoef = 0.5f;
        float wetGain = 1.0f;       // fades near the min-delay clamp
        // Per-sub-block targets
        float gTarget = 0.0f;
        float delayTarget[2] { 100.0f, 100.0f };
        float wetGainTarget = 1.0f;
        // Polarity crossfade
        float oldDelay[2] { 100.0f, 100.0f };
        float xfade = 1.0f;         // 1 = settled on current heads
        bool  negative = false;
    };

    void updateComb (Comb& c, float voiceFreqHz, float ratio, float fbTarget,
                     float keytrack, float detuneSign);
    float processComb (Comb& c, int ch, float input, float xfadeInc);

    Comb comb[2];
    float dampCoefTarget = 0.5f;
    float mixSmoothed = 0.3f, mixTarget = 0.3f;
    bool  series = false;
    float energy = 0.0f;
    float dc[2][2] {};              // DC blocker x1/y1 per channel
    float dcR = 0.997f;

    double fs = 48000.0;
    float delaySmoothCoef = 0.01f;  // ~10 ms one-pole on delay targets
    float gSmoothCoef = 0.01f;      // ~20 ms on feedback
    float mixSmoothCoef = 0.01f;
    float xfadeIncPerSample = 0.001f;
    float maxDelay = 8000.0f;
};

} // namespace fog
