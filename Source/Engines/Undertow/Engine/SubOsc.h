#pragma once

#include <juce_dsp/juce_dsp.h>
#include <cmath>
#include <algorithm>

namespace bass
{
// The SUB generator: pure std::sin fundamental + normalized 2nd/3rd harmonic
// blend, asymmetric soft drive synthesized at 2x and decimated through a REAL
// half-band polyphase stage (juce::dsp::Oversampling — audit fix 10: a 2-tap
// average is not an anti-aliasing filter). The drive transfer is numerically
// DC-centered per (harm, drive), and all transfer parameters (gain, asymmetry,
// harm blend, makeup, DC estimate) are one-pole smoothed at the 2x rate so
// control-block boundaries never step (audit fix 10). Phase wraps via floor()
// and the oscillator fades to silence as its fundamental approaches the safe
// increment ceiling (audit fix 9). A DC blocker runs BEFORE the (external)
// sub ADSR gain. Phase is locked to 0 on fresh notes only — never on legato.
class SubOsc
{
public:
    static constexpr int maxBlock = 32;      // callers render <= one control block

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        os.initProcessing ((size_t) maxBlock);
        os.reset();                          // prepare-time only (allocation path)
        dcR = 1.0f - 2.0f * 3.14159265f * 10.0f / (float) sampleRate;
        smooth2x = 1.0f - std::exp (-1.0f / (0.005f * 2.0f * (float) sampleRate));
        resetState();
    }

    // The half-band decimator's latency at the OUTPUT rate; the FX chain
    // subtracts it from the sub-lane alignment delay (audit fix 10).
    float getLatencySamples() const { return os.getLatencyInSamples(); }

    // Fresh-note phase lock. Never called for legato/retrig overlaps.
    void resetPhase() noexcept { phase = 0.0; }

    void resetState() noexcept
    {
        phase = 0.0;
        dcX1 = dcY1 = 0.0f;
        snapNext = true;
        // The oversampler's retained state is a handful of IIR allpass
        // registers; intentionally NOT cleared here so reset stays bounded.
        // Any residue is far below the host shell's post-reset fade-in.
    }

    // Control-rate targets. driveDb 0..24, harm 0..1. Smoothed internally.
    void setParams (float harmAmount, float driveDb, float freqHz)
    {
        float h = std::clamp (harmAmount, 0.0f, 1.0f);
        // Fade the harmonic blend out as the 5th partial approaches the safe
        // band (high MIDI notes) — the sub is not meant to alias up there.
        const float harmCeil = std::clamp ((0.30f * (float) fs / 5.0f - freqHz)
                                               / (0.05f * (float) fs), 0.0f, 1.0f);
        harmT = h * harmCeil;
        gT = std::pow (10.0f, driveDb / 20.0f);
        bT = std::clamp (driveDb / 24.0f, 0.0f, 1.0f);
        makeupT = std::pow (10.0f, -0.5f * driveDb / 20.0f);

        // 16-point mean of the transfer over one cycle (phase-uniform), for
        // the TARGET parameters; the running dcEst smooths toward it in step
        // with the smoothed transfer, so drive ramps stay centered.
        const float norm = 1.0f / (1.0f + harmT * harmWeightSum);
        float mean = 0.0f;
        for (int k = 0; k < 16; ++k)
        {
            const float ph = (float) k * 0.39269908f;   // 2*pi/16
            const float u = gT * shape (ph, harmT, norm);
            mean += std::tanh (u + 0.28f * bT * u * u);
        }
        dcEstT = mean * (1.0f / 16.0f);
    }

    // Renders n (<= maxBlock) output samples into out; the fundamental
    // increment ramps from inc by incStep per OUTPUT sample.
    void processBlock (float* out, int n, float inc, float incStep) noexcept
    {
        if (snapNext)
        {
            harmS = harmT; gS = gT; bS = bT; makeupS = makeupT; dcEstS = dcEstT;
            snapNext = false;
        }

        // Zero-fill so the upsampler's input is defined; its output is then
        // overwritten with the 2x-rate synthesis, and only the half-band
        // DOWNSAMPLING path shapes the result.
        for (int i = 0; i < n; ++i)
            out[i] = 0.0f;

        float* chans[1] = { out };
        juce::dsp::AudioBlock<float> blk (chans, 1, (size_t) n);
        auto up = os.processSamplesUp (blk);
        float* u2 = up.getChannelPointer (0);

        float incCur = inc;
        for (int i = 0; i < n; ++i)
        {
            // Guard band: fade out as the fundamental nears the safe ceiling,
            // fully muted at 0.45 cycles/sample (audit fix 9).
            const float mute = std::clamp ((0.45f - incCur) * 20.0f, 0.0f, 1.0f);
            const double halfInc = (double) incCur * 0.5;

            for (int k = 0; k < 2; ++k)
            {
                harmS += smooth2x * (harmT - harmS);
                gS += smooth2x * (gT - gS);
                bS += smooth2x * (bT - bS);
                makeupS += smooth2x * (makeupT - makeupS);
                dcEstS += smooth2x * (dcEstT - dcEstS);

                phase += halfInc;
                phase -= std::floor (phase);           // robust wrap (fix 9)
                const float ph = (float) phase * 6.2831853f;
                const float norm = 1.0f / (1.0f + harmS * harmWeightSum);
                const float uu = gS * shape (ph, harmS, norm);
                u2[2 * i + k] = (std::tanh (uu + 0.28f * bS * uu * uu) - dcEstS) * makeupS * mute;
            }
            incCur += incStep;
        }

        os.processSamplesDown (blk);

        // DC blocker BEFORE the sub ADSR gain (applied by the caller).
        for (int i = 0; i < n; ++i)
        {
            const float v = out[i];
            const float y = v - dcX1 + dcR * dcY1;
            dcX1 = v;
            dcY1 = y;
            out[i] = y;
        }
    }

private:
    // 5-partial harmonic stack (owner feel pass): at harm = 1 the 2nd..5th
    // partials weigh 0.50/0.30/0.15/0.08, scaling proportionally below;
    // normalization keeps loudness from pumping. 5th of a 250 Hz sub is
    // 1.25 kHz — trivially inside the 2x oversampled path's safe band.
    static constexpr float harmWeightSum = 0.50f + 0.30f + 0.15f + 0.08f;

    static float shape (float ph, float harm, float norm) noexcept
    {
        return (std::sin (ph)
                + harm * (0.50f * std::sin (2.0f * ph)
                          + 0.30f * std::sin (3.0f * ph)
                          + 0.15f * std::sin (4.0f * ph)
                          + 0.08f * std::sin (5.0f * ph))) * norm;
    }

    juce::dsp::Oversampling<float> os { 1, 1,
        juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR };

    double fs = 48000.0;
    double phase = 0.0;
    // Targets (control rate) and 2x-rate smoothed values.
    float harmT = 0.15f, gT = 1.0f, bT = 0.0f, makeupT = 1.0f, dcEstT = 0.0f;
    float harmS = 0.15f, gS = 1.0f, bS = 0.0f, makeupS = 1.0f, dcEstS = 0.0f;
    float smooth2x = 0.01f;
    bool snapNext = true;
    float dcX1 = 0.0f, dcY1 = 0.0f, dcR = 0.999f;
};

} // namespace bass
