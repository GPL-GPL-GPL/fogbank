#pragma once

#include <cmath>
#include <algorithm>

namespace fog
{
// One-pole "analog RC" ADSR. Segment times are time-to-within-−60 dB of the
// target; attack chases an overshoot target of 1.2 and snaps at 1.0 so short
// attacks actually complete. Coefficient changes never reset the level.
class ExpADSR
{
public:
    enum class Stage { idle, attack, decay, sustain, release };

    void prepare (double sampleRate) { fs = sampleRate; }

    void setTimes (float aSec, float dSec, float sLevel, float rSec)
    {
        // Attack chases 1.2 and snaps at 1.0: it crosses 1.0 when the residual
        // is 1/6 of the swing, so use ln(6) (not the -60 dB ln(1000)) to make
        // the displayed attack time the actual time-to-peak.
        aCoef = coefFor (aSec, 1.7918f);
        dCoef = coefFor (dSec, 6.9078f);
        rCoef = coefFor (rSec, 6.9078f);
        sustain = sLevel;
    }

    void noteOn()  { stage = Stage::attack; }
    void noteOff() { if (stage != Stage::idle) stage = Stage::release; }

    // Force a fast fade (~5 ms).
    void fastRelease()
    {
        stage = Stage::release;
        rCoef = coefFor (0.005f, 6.9078f);
    }

    void reset() { level = 0.0f; stage = Stage::idle; }

    bool  isActive() const { return stage != Stage::idle; }
    bool  isReleasing() const { return stage == Stage::release; }
    Stage getStage() const { return stage; }
    float getLevel() const { return level; }

    float process()
    {
        switch (stage)
        {
            case Stage::attack:
                level += aCoef * (1.2f - level);
                if (level >= 1.0f) { level = 1.0f; stage = Stage::decay; }
                break;
            case Stage::decay:
                level += dCoef * (sustain - level);
                if (level - sustain < 1.0e-4f) stage = Stage::sustain;
                break;
            case Stage::sustain:
                level += dCoef * (sustain - level);   // follow sustain param changes
                break;
            case Stage::release:
                level += rCoef * (0.0f - level);
                if (level < 3.16e-5f) { level = 0.0f; stage = Stage::idle; }   // −90 dB
                break;
            case Stage::idle:
            default:
                break;
        }
        return level;
    }

private:
    float coefFor (float seconds, float lnRatio) const
    {
        // err(t) = exp(-t/tau); residual reaches exp(-lnRatio) at t = seconds.
        const float tau = std::max (seconds, 1.0e-4f) / lnRatio;
        return 1.0f - std::exp (-1.0f / (float) (fs * tau));
    }

    double fs = 48000.0;
    float aCoef = 0.01f, dCoef = 0.01f, rCoef = 0.01f;
    float sustain = 0.8f;
    float level = 0.0f;
    Stage stage = Stage::idle;
};

// Single-segment exponential decay from `amount` to 0 — the foghorn pitch sag.
class ExpDecay
{
public:
    void prepare (double sampleRate) { fs = sampleRate; }
    void trigger (float amountSemis, float seconds)
    {
        value = amountSemis;
        coef  = 1.0f - std::exp (-6.9078f / (float) (fs * std::max (seconds, 1.0e-3f)));
    }
    float processBlock (int numSamples)
    {
        // Control-rate advance (called once per sub-block).
        value *= std::pow (1.0f - coef, (float) numSamples);
        return value;
    }
    float get() const { return value; }

private:
    double fs = 48000.0;
    float value = 0.0f, coef = 0.01f;
};

} // namespace fog
