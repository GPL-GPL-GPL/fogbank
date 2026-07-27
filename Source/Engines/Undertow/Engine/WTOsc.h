#pragma once

#include "WavetableBank.h"

namespace bass
{
// One wavetable playback head: phase accumulator with frame-pair crossfade
// (morph fraction) and continuous dual-mip crossfade. The mip position is
// derived PER SAMPLE from the smoothed instantaneous phase increment handed in
// by the voice (design amendment 12) — it is never note-latched, so 808-style
// multi-octave drops re-mip continuously. Morph is per-sample ramped by the
// caller between control updates.
class WTOsc
{
public:
    void resetPhase (float phase01) noexcept { phase = (double) phase01; }

    // family: latched at note-on by the voice. morphPos in 0..1.
    // inc = cycles/sample for THIS unison copy, already detuned + ramped.
    float process (const WavetableBank& bank, int family, float morphPos, float inc) noexcept
    {
        if (inc >= 0.45f || inc <= 0.0f)
        {
            // Beyond the last mip's guard band: advance silently.
            phase += (double) inc;
            phase -= std::floor (phase);
            return 0.0f;
        }

        const float mipPos = WavetableBank::mipPosForInc (inc);
        const int m0 = (int) mipPos;
        const int m1 = m0 < WavetableBank::numMips - 1 ? m0 + 1 : m0;
        const float mf = mipPos - (float) m0;

        const float framePos = morphPos * (float) (WavetableBank::numFrames - 1);
        int f0 = (int) framePos;
        if (f0 > WavetableBank::numFrames - 2) f0 = WavetableBank::numFrames - 2;
        if (f0 < 0) f0 = 0;
        const int f1 = f0 + 1;
        const float ff = juce::jlimit (0.0f, 1.0f, framePos - (float) f0);

        const float pos = (float) phase * (float) WavetableBank::tableSize;
        const int i0 = (int) pos & WavetableBank::tableMask;
        const int i1 = (i0 + 1) & WavetableBank::tableMask;
        const float pf = pos - std::floor (pos);

        auto read = [&] (int fr, int mip) noexcept
        {
            const float* t = bank.frame (family, fr, mip);
            return t[i0] + pf * (t[i1] - t[i0]);
        };

        const float lo = read (f0, m0) + ff * (read (f1, m0) - read (f0, m0));
        const float hi = read (f0, m1) + ff * (read (f1, m1) - read (f0, m1));
        const float out = lo + mf * (hi - lo);

        phase += (double) inc;
        phase -= std::floor (phase);
        return out;
    }

private:
    double phase = 0.0;
};

} // namespace bass
