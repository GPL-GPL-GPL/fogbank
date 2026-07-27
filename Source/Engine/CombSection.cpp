#include "CombSection.h"
#include <algorithm>

namespace fog
{
static uint32_t nextPow2 (uint32_t v)
{
    uint32_t p = 1;
    while (p < v) p <<= 1;
    return p;
}

void CombSection::prepare (double sampleRate, int)
{
    fs = sampleRate;
    // Worst case: positive polarity at the 8 Hz comb floor, plus stereo detune
    // and interpolation headroom.
    const auto len = nextPow2 ((uint32_t) std::ceil (fs / 8.0 * 1.01) + 8u);
    for (auto& c : comb)
    {
        for (auto& l : c.line)
        {
            l.buf.assign (len, 0.0f);
            l.mask = len - 1;
            l.writeIdx = 0;
            l.valid = 0;
            l.dampState = 0.0f;
        }
        // Hard-reset all smoothed scalar state (sample-rate changes must not
        // inherit tunings computed at the old rate).
        c.g = 0.0f; c.gTarget = 0.0f;
        c.delay[0] = c.delay[1] = c.oldDelay[0] = c.oldDelay[1] = 100.0f;
        c.delayTarget[0] = c.delayTarget[1] = 100.0f;
        c.dampCoef = 0.5f; c.wetGain = c.wetGainTarget = 1.0f;
        c.xfade = 1.0f; c.negative = false;
    }
    energy = 0.0f;
    mixSmoothed = mixTarget;
    dc[0][0] = dc[0][1] = dc[1][0] = dc[1][1] = 0.0f;
    maxDelay = (float) len - 4.0f;

    delaySmoothCoef  = 1.0f - std::exp (-1.0f / (0.010f * (float) fs));
    gSmoothCoef      = 1.0f - std::exp (-1.0f / (0.020f * (float) fs));
    mixSmoothCoef    = 1.0f - std::exp (-1.0f / (0.020f * (float) fs));
    xfadeIncPerSample = 1.0f / (0.030f * (float) fs);
    dcR = 1.0f - 2.0f * 3.14159265f * 20.0f / (float) fs;
}

void CombSection::noteStart()
{
    for (auto& c : comb)
    {
        for (auto& l : c.line)
        {
            l.valid = 0;
            l.dampState = 0.0f;
        }
        // Snap smoothers to their targets so a new note doesn't glide in from
        // the previous note's tuning.
        c.g = c.gTarget;
        c.negative = c.gTarget < 0.0f;
        c.delay[0] = c.oldDelay[0] = c.delayTarget[0];
        c.delay[1] = c.oldDelay[1] = c.delayTarget[1];
        c.xfade = 1.0f;
        c.wetGain = c.wetGainTarget;
    }
    dc[0][0] = dc[0][1] = dc[1][0] = dc[1][1] = 0.0f;
    energy = 0.0f;
}

void CombSection::updateComb (Comb& c, float voiceFreqHz, float ratio, float fbTarget,
                              float keytrack, float detuneSign)
{
    c.gTarget = std::clamp (fbTarget, -0.98f, 0.98f);
    const bool wantNegative = c.gTarget < 0.0f;

    // Polarity change: crossfade to freshly-tuned heads, waiting until the
    // smoothed feedback has nearly crossed zero so the flip is masked.
    const bool flipNow = wantNegative != c.negative && c.xfade >= 1.0f && std::abs (c.g) < 0.15f;
    if (flipNow)
    {
        c.oldDelay[0] = c.delay[0];
        c.oldDelay[1] = c.delay[1];
        c.xfade = 0.0f;
        c.negative = wantNegative;
    }

    // Key-tracked comb frequency: log-domain blend between a fixed 220 Hz base
    // and the (smoothed) voice frequency, both scaled by the comb ratio.
    const float fTracked = ratio * std::exp ((1.0f - keytrack) * 5.3936f     // ln(220)
                                            + keytrack * std::log (std::max (voiceFreqHz, 1.0f)));

    for (int ch = 0; ch < 2; ++ch)
    {
        // ~6 cent stereo detune, opposite direction per channel.
        const float f = std::max (8.0f, fTracked * std::exp2 (detuneSign * (ch == 0 ? 6.0f : -6.0f) / 1200.0f));
        // Delay always follows the CURRENT head polarity; the 2x jump only
        // ever happens via the crossfade above.
        float ideal = c.negative ? (float) fs / (2.0f * f) : (float) fs / f;

        // Compensate the in-loop damping one-pole's phase delay at f so dark
        // (foghorn) settings don't tune flat.  H(z) = a / (1 - (1-a) z^-1)
        const float a = dampCoefTarget;
        const float w = 2.0f * 3.14159265f * f / (float) fs;
        const float b = 1.0f - a;
        const float phase = std::atan2 (b * std::sin (w), 1.0f - b * std::cos (w));
        ideal -= phase / w;

        const float unclamped = ideal;
        ideal = std::clamp (ideal, 4.0f, maxDelay);
        c.delayTarget[ch] = ideal;
        if (flipNow)
            c.delay[ch] = ideal;   // new head starts exactly in tune

        // Fade the wet path out as the requested tuning approaches the clamp;
        // use the worst-case (shorter) channel so both sides are covered.
        const float wg = std::clamp ((unclamped - 4.0f) * 0.25f, 0.0f, 1.0f);
        c.wetGainTarget = ch == 0 ? wg : std::min (c.wetGainTarget, wg);
    }
}

void CombSection::setTargets (float voiceFreqHz, const Params& p)
{
    dampCoefTarget = 1.0f - std::exp (-2.0f * 3.14159265f * std::clamp (p.dampHz, 500.0f, 18000.0f) / (float) fs);
    series = p.series;
    mixTarget = std::clamp (p.mix, 0.0f, 1.0f);

    const float derate = series ? 0.90f / 0.98f : 1.0f;
    updateComb (comb[0], voiceFreqHz, p.ratio1, p.fb1 * derate, p.keytrack, +1.0f);
    updateComb (comb[1], voiceFreqHz, p.ratio2, p.fb2 * derate, p.keytrack, -1.0f);
}

float CombSection::processComb (Comb& c, int ch, float input, float xfadeInc)
{
    auto& l = c.line[ch];

    // Smooth delay toward target (doppler-style bend), feedback toward target.
    c.delay[ch] += delaySmoothCoef * (c.delayTarget[ch] - c.delay[ch]);
    if (ch == 0)
    {
        c.g += gSmoothCoef * (c.gTarget - c.g);
        c.wetGain += mixSmoothCoef * (c.wetGainTarget - c.wetGain);
        c.dampCoef += 0.001f * (dampCoefTarget - c.dampCoef);
        if (c.xfade < 1.0f)
            c.xfade = std::min (1.0f, c.xfade + xfadeInc);
    }

    float tap = l.read (c.delay[ch]);
    if (c.xfade < 1.0f)
    {
        const float oldTap = l.read (c.oldDelay[ch]);
        tap = oldTap + c.xfade * (tap - oldTap);
    }

    // One-pole damping inside the loop.
    l.dampState += c.dampCoef * (tap - l.dampState);

    l.write (input + c.g * l.dampState);

    // Gentle soft limit on the wet tap keeps series resonance civilised.
    const float wet = tap * c.wetGain;
    return wet / (1.0f + 0.25f * std::abs (wet));
}

void CombSection::process (float* left, float* right, int numSamples)
{
    float* chans[2] = { left, right };
    float e = energy;

    for (int n = 0; n < numSamples; ++n)
    {
        mixSmoothed += mixSmoothCoef * (mixTarget - mixSmoothed);
        const float wetG = std::sin (mixSmoothed * 1.5707963f);
        const float dryG = std::cos (mixSmoothed * 1.5707963f);

        for (int ch = 0; ch < 2; ++ch)
        {
            const float dry = chans[ch][n];
            float wet;
            if (series)
            {
                const float c1 = processComb (comb[0], ch, dry, xfadeIncPerSample);
                wet = processComb (comb[1], ch, c1, xfadeIncPerSample);
            }
            else
            {
                wet = 0.7071f * (processComb (comb[0], ch, dry, xfadeIncPerSample)
                               + processComb (comb[1], ch, dry, xfadeIncPerSample));
            }

            float y = dry * dryG + wet * wetG;

            // DC blocker: positive-feedback combs have DC gain up to ~50x.
            const float x1 = dc[ch][0], y1 = dc[ch][1];
            const float out = y - x1 + dcR * y1;
            dc[ch][0] = y;
            dc[ch][1] = out;
            chans[ch][n] = out;

            const float aw = std::abs (wet);
            e = aw > e ? aw : e * 0.9995f;
        }
    }
    energy = e;
}

} // namespace fog
