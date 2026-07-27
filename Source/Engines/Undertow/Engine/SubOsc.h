#pragma once

#include <cmath>
#include <algorithm>

namespace bass
{
// The SUB generator: pure std::sin fundamental + normalized 2nd/3rd harmonic
// blend, asymmetric soft drive run at an internal 2x rate (design amendment
// 14), numerically DC-centered per (harm, drive) at control rate so ramping
// the drive produces no DC transient, then a DC blocker BEFORE the (external)
// sub ADSR gain. Phase is locked to 0 on fresh notes only — never on legato.
class SubOsc
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        dcR = 1.0f - 2.0f * 3.14159265f * 10.0f / (float) sampleRate;
        resetState();
    }

    // Fresh-note phase lock. Never called for legato/retrig overlaps.
    void resetPhase() noexcept { phase = 0.0; }

    void resetState() noexcept
    {
        phase = 0.0;
        dcX1 = dcY1 = 0.0f;
        dcEst = 0.0f;
    }

    // Control-rate parameter update. driveDb 0..24, harm 0..1.
    // Recomputes the numeric mean of the drive transfer over one cycle of the
    // current waveform shape (16-point quadrature) so the output is centered
    // for THIS (harm, drive) pair before the residual DC blocker.
    void setParams (float harmAmount, float driveDb, float freqHz)
    {
        harm = std::clamp (harmAmount, 0.0f, 1.0f);
        // Fade the harmonic blend out as the 3rd harmonic approaches Nyquist
        // (high MIDI notes) — the sub is not meant to alias up there.
        const float harmCeil = std::clamp ((0.30f * (float) fs / 3.0f - freqHz)
                                               / (0.05f * (float) fs), 0.0f, 1.0f);
        harm *= harmCeil;

        norm = 1.0f / (1.0f + harm * 0.62f);
        g = std::pow (10.0f, driveDb / 20.0f);
        b = std::clamp (driveDb / 24.0f, 0.0f, 1.0f);
        makeup = std::pow (10.0f, -0.5f * driveDb / 20.0f);

        // 16-point mean of the transfer over one cycle (phase-uniform).
        float mean = 0.0f;
        for (int k = 0; k < 16; ++k)
        {
            const float ph = (float) k * 0.39269908f;   // 2*pi/16
            const float x = shape (ph);
            mean += transfer (x);
        }
        dcEst = mean * (1.0f / 16.0f);
    }

    // One output sample; inc = fundamental cycles/sample at the OUTPUT rate.
    // Internally runs the shape + drive at 2x and averages the pair down.
    float process (float inc) noexcept
    {
        const double halfInc = (double) inc * 0.5;
        float acc = 0.0f;
        for (int k = 0; k < 2; ++k)
        {
            phase += halfInc;
            if (phase >= 1.0) phase -= 1.0;
            const float x = shape ((float) phase * 6.2831853f);
            acc += transfer (x) - dcEst;
        }
        const float driven = acc * 0.5f * makeup;

        // DC blocker BEFORE the sub ADSR gain (applied by the caller).
        const float y = driven - dcX1 + dcR * dcY1;
        dcX1 = driven;
        dcY1 = y;
        return y;
    }

private:
    float shape (float ph) const noexcept
    {
        return (std::sin (ph)
                + harm * (0.42f * std::sin (2.0f * ph) + 0.20f * std::sin (3.0f * ph))) * norm;
    }

    float transfer (float x) const noexcept
    {
        const float u = g * x;
        return std::tanh (u + 0.28f * b * u * u);
    }

    double fs = 48000.0;
    double phase = 0.0;
    float harm = 0.15f, norm = 1.0f;
    float g = 1.0f, b = 0.0f, makeup = 1.0f;
    float dcEst = 0.0f;
    float dcX1 = 0.0f, dcY1 = 0.0f, dcR = 0.999f;
};

} // namespace bass
