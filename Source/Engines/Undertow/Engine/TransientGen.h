#pragma once

#include <cmath>
#include <algorithm>
#include "../../../Engine/ExpADSR.h"

namespace bass
{
// The CLICK: a noise burst through a resonant SVF band-pass (tone mildly
// keytracked x0.25) plus a 30% one-cycle sine blip at 4x f0, both under one
// ExpDecay envelope. Fires on fresh notes only; injected post-HP pre-drive
// into the TOP lane so the crossover's sub null stays intact.
class TransientGen
{
public:
    void prepare (double sampleRate, uint32_t seed)
    {
        fs = sampleRate;
        env.prepare (sampleRate);
        rng = seed * 2654435761u + 1u;
        s1 = s2 = 0.0f;
        active = false;
    }

    void reset() noexcept
    {
        active = false;
        s1 = s2 = 0.0f;
    }

    // toneHz / decaySec from the snapshot; f0 = the fresh note's frequency.
    void trigger (float level01, float toneHz, float decaySec, float f0) noexcept
    {
        level = std::clamp (level01, 0.0f, 1.0f);
        if (level < 1.0e-4f)
        {
            active = false;
            return;
        }
        // Mild keytrack: tone scales with (f0/110)^0.25.
        const float tracked = toneHz * std::pow (std::max (f0, 8.0f) * (1.0f / 110.0f), 0.25f);
        const float fc = std::clamp (tracked, 200.0f, 0.40f * (float) fs);
        gCoef = std::tan (3.14159265f * fc / (float) fs);
        // Resonant but stable band-pass (Q ~ 6).
        kDamp = 1.0f / 6.0f;
        a1c = 1.0f / (1.0f + gCoef * (gCoef + kDamp));

        env.trigger (1.0f, std::max (decaySec, 0.001f));
        blipPhase = 0.0f;
        blipInc = 4.0f * f0 / (float) fs;
        blipOn = blipInc < 0.45f;
        s1 = s2 = 0.0f;
        active = true;
    }

    // Advance the envelope once per control sub-block.
    void updateControlRate (int numSamples) noexcept
    {
        if (! active)
            return;
        env.processBlock (numSamples);
        if (env.get() < 1.0e-4f)
            active = false;
    }

    bool isActive() const noexcept { return active; }

    float process() noexcept
    {
        if (! active)
            return 0.0f;

        rng = rng * 1664525u + 1013904223u;
        const float w = (float) (int32_t) rng * 4.6566129e-10f;

        // TPT SVF band-pass step.
        const float hp = (w - (gCoef + kDamp) * s1 - s2) * a1c;
        const float bp = gCoef * hp + s1;
        s1 = gCoef * hp + bp;
        const float lp = gCoef * bp + s2;
        s2 = gCoef * bp + lp;

        float blip = 0.0f;
        if (blipOn && blipPhase < 1.0f)
        {
            blip = 0.30f * std::sin (blipPhase * 6.2831853f);
            blipPhase += blipInc;
        }

        // Envelope decays at control rate; per-sample use is close enough for
        // 2-40 ms bursts and keeps this branch cheap.
        return (bp * 1.2f + blip) * env.get() * level;
    }

private:
    fog::ExpDecay env;
    double fs = 48000.0;
    uint32_t rng = 1;
    float gCoef = 0.1f, kDamp = 0.2f, a1c = 1.0f;
    float s1 = 0.0f, s2 = 0.0f;
    float blipPhase = 1.0f, blipInc = 0.0f;
    float level = 0.0f;
    bool blipOn = false, active = false;
};

} // namespace bass
