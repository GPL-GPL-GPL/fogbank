#pragma once

#include <vector>
#include <cmath>
#include <algorithm>

namespace bass
{
// RUMBLE: a mono key-tracked NEGATIVE-feedback comb on the SUB lane, tuned an
// octave below the played note — negative feedback rings the odd multiples of
// f0/2 (the Fogbank "closed pipe" trick), giving a deep hollow roll that
// moves with what you play. A fixed ~700 Hz one-pole LP sits inside the loop
// so the ring stays dark; |g| <= 0.88 with in-loop damping is stable per the
// platform's comb analysis. Modeled on CombSection's Line: one-pole delay
// smoothing (~10 ms) toward the tracked target, linear-interp reads, logical
// invalidation on reset (valid counter, no memsets), min delay 4 samples.
class RumbleComb
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        // Deep enough for the 20 Hz floor (D = fs / (2*20)), plus headroom.
        uint32_t len = 1;
        while (len < (uint32_t) (sampleRate / 20.0) + 8u)
            len <<= 1;
        buf.assign (len, 0.0f);
        mask = len - 1;
        writeIdx = 0;
        maxDelay = (float) len - 4.0f;
        delaySmooth = 1.0f - std::exp (-1.0f / (0.010f * (float) sampleRate));
        gainSmooth = 1.0f - std::exp (-1.0f / (0.020f * (float) sampleRate));
        dampCoef = 1.0f - std::exp (-2.0f * 3.14159265f * 700.0f / (float) sampleRate);
        noteStart();
        delay = delayTarget;
        g = gTarget;
        wet = wetTarget;
    }

    // Fresh notes and hard stops: logical invalidation only; smoothers snap.
    void noteStart() noexcept
    {
        valid = 0;
        dampState = 0.0f;
        delay = delayTarget;
        g = gTarget;
        wet = wetTarget;
    }

    // Control rate. f0 = the smoothed voice frequency (drop/glide included,
    // so the rumble dives with an 808 drop); rumble01 = the RUMBLE amount.
    void setTargets (float f0, float rumble01) noexcept
    {
        const float r = std::clamp (rumble01, 0.0f, 1.0f);
        const float fRes = std::max (20.0f, f0 * 0.5f);          // octave below
        delayTarget = std::clamp ((float) fs / (2.0f * fRes), 4.0f, maxDelay);
        gTarget = -std::min (0.30f + 0.58f * r, 0.88f);          // negative = hollow
        wetTarget = r * 0.55f;
        active = r > 1.0e-3f;
    }

    bool isActive() const noexcept { return active; }

    void processBlock (float* x, int n) noexcept
    {
        if (! active && wet < 1.0e-4f)
            return;
        for (int i = 0; i < n; ++i)
        {
            delay += delaySmooth * (delayTarget - delay);
            g += gainSmooth * (gTarget - g);
            wet += gainSmooth * (wetTarget - wet);

            // Linear-interp read, silence before the last logical reset.
            float tap = 0.0f;
            if ((float) valid > delay + 2.0f)
            {
                const float rp = (float) writeIdx - delay;
                const int i0 = (int) std::floor (rp);
                const float fr = rp - (float) i0;
                const float a = buf[(uint32_t) i0 & mask];
                const float b = buf[(uint32_t) (i0 + 1) & mask];
                tap = a + fr * (b - a);
            }

            dampState += dampCoef * (tap - dampState);           // in-loop LP
            writeIdx = (writeIdx + 1) & mask;
            buf[writeIdx] = x[i] + g * dampState;
            if (valid <= mask)
                ++valid;

            // Equal-power-ish dry/wet.
            const float w = std::clamp (wet, 0.0f, 1.0f);
            const float wetG = std::sin (w * 1.5707963f);
            const float dryG = std::cos (w * 1.5707963f);
            x[i] = x[i] * dryG + tap * wetG;
        }
    }

private:
    std::vector<float> buf;
    uint32_t mask = 0, writeIdx = 0, valid = 0;
    float delay = 480.0f, delayTarget = 480.0f;
    float g = -0.3f, gTarget = -0.3f;
    float wet = 0.0f, wetTarget = 0.0f;
    float dampState = 0.0f, dampCoef = 0.1f;
    float delaySmooth = 0.01f, gainSmooth = 0.01f;
    float maxDelay = 4.0f;
    bool active = false;
    double fs = 48000.0;
};

} // namespace bass
