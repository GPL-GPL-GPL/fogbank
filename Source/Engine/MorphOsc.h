#pragma once

#include <cmath>
#include <algorithm>

namespace fog
{
// Morphing oscillator: wave 0..3 = sine -> triangle -> saw -> pulse(50%).
// PolyBLEP band-limiting on saw and pulse edges. Triangle is naive — its 1/n²
// harmonic falloff keeps aliasing negligible in this synth's register. Sine is
// a piecewise parabola (~3% THD, adds a touch of 3rd-harmonic warmth).
// A bank whose fundamental exceeds 0.45*fs must be muted by the caller.
class MorphOsc
{
public:
    void reset (float startPhase) { phase = startPhase - std::floor (startPhase); }

    // inc = frequency / sampleRate, caller guarantees inc < 0.45
    float process (float inc, float wave)
    {
        const float t = phase;
        phase += inc;
        if (phase >= 1.0f) phase -= 1.0f;

        wave = std::clamp (wave, 0.0f, 3.0f);
        const int seg = std::min (2, (int) wave);
        const float frac = wave - (float) seg;

        // Equal-power crossfade between the two adjacent shapes.
        const float gA = std::cos (frac * 1.5707963f);
        const float gB = std::sin (frac * 1.5707963f);

        float a = shape (seg, t, inc);
        float b = frac > 0.0001f ? shape (seg + 1, t, inc) : 0.0f;
        return a * gA + b * gB;
    }

private:
    static float polyblep (float t, float dt)
    {
        if (t < dt)          { const float x = t / dt;          return x + x - x * x - 1.0f; }
        if (t > 1.0f - dt)   { const float x = (t - 1.0f) / dt; return x * x + x + x + 1.0f; }
        return 0.0f;
    }

    static float shape (int which, float t, float dt)
    {
        switch (which)
        {
            case 0:   // parabolic sine
                return t < 0.5f ? (-16.0f * t + 8.0f) * t
                                : (16.0f * t - 24.0f) * t + 8.0f;
            case 1:   // naive triangle
                return t < 0.5f ? 4.0f * t - 1.0f : 3.0f - 4.0f * t;
            case 2:   // PolyBLEP saw
                return 2.0f * t - 1.0f - polyblep (t, dt);
            case 3:   // PolyBLEP pulse 50%
            default:
            {
                float t2 = t + 0.5f; if (t2 >= 1.0f) t2 -= 1.0f;
                return (t < 0.5f ? 1.0f : -1.0f) + polyblep (t, dt) - polyblep (t2, dt);
            }
        }
    }

    float phase = 0.0f;
};

// Per-voice slow random wander: white noise through a one-pole lowpass whose
// cutoff is the drift rate. Advanced at control rate.
class DriftLFO
{
public:
    void seed (uint32_t s) { rng = s | 1u; }
    void prepare (double sampleRate) { fs = sampleRate; }

    // numSamples = sub-block length; returns value in -1..1
    float process (float rateHz, int numSamples)
    {
        const float coef = 1.0f - std::exp (-6.2831853f * rateHz * (float) numSamples / (float) fs);
        value += coef * (nextRand() - value);
        // LP kills most of the noise amplitude; rescale toward ±1 but keep the
        // promised bound.
        return std::clamp (value * 3.0f, -1.0f, 1.0f);
    }

private:
    float nextRand()
    {
        rng = rng * 1664525u + 1013904223u;   // LCG, allocation-free
        return (float) (int32_t) rng * 4.6566129e-10f;
    }

    uint32_t rng = 1;
    float value = 0.0f;
    double fs = 48000.0;
};

} // namespace fog
