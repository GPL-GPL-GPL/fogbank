#include "BassFXChain.h"
#include "../UndertowParams.h"

namespace bass
{
static float trifoldFx (float v) noexcept
{
    float t = std::fmod (v + 1.0f, 4.0f);
    if (t < 0.0f)
        t += 4.0f;
    return 1.0f - std::abs (t - 2.0f);
}

void BassFXChain::butterworth (Biq& s, float freqHz, float fsHz, bool highpass)
{
    const float f = juce::jlimit (20.0f, 0.45f * fsHz, freqHz);
    const float k = std::tan (3.14159265f * f / fsHz);
    const float k2 = k * k;
    const float sq2k = 1.41421356f * k;
    const float norm = 1.0f / (1.0f + sq2k + k2);

    if (highpass)
    {
        s.b0 = norm;
        s.b1 = -2.0f * norm;
        s.b2 = norm;
    }
    else
    {
        s.b0 = k2 * norm;
        s.b1 = 2.0f * k2 * norm;
        s.b2 = k2 * norm;
    }
    s.a1 = 2.0f * (k2 - 1.0f) * norm;
    s.a2 = (1.0f - sq2k + k2) * norm;
}

void BassFXChain::updateCrossover()
{
    for (auto& s : subLp)
        butterworth (s, splitSm, (float) fs, false);
    for (auto& chs : topHp)
        for (auto& s : chs)
            butterworth (s, splitSm, (float) fs, true);
}

void BassFXChain::prepare (double sampleRate, int maxBlockSize)
{
    fs = sampleRate;
    oversampler.initProcessing ((size_t) maxBlockSize);
    chorus.prepare (sampleRate, maxBlockSize);
    delay.prepare (sampleRate, maxBlockSize);
    reverb.setSampleRate (sampleRate);
    wetBuffer.setSize (2, juce::jmax (16, maxBlockSize));

    smooth = 1.0f - std::exp (-1.0f / (0.020f * (float) sampleRate));
    smoothUp = 1.0f - std::exp (-1.0f / (0.010f * 4.0f * (float) sampleRate));
    modeXfInc = 1.0f / (0.030f * 4.0f * (float) sampleRate);
    airLpCoef = 1.0f - std::exp (-2.0f * 3.14159265f * 6000.0f / (float) sampleRate);
    dcR = 1.0f - 2.0f * 3.14159265f * 5.0f / (float) sampleRate;

    butterworth (airNoiseHp[0], 4000.0f, (float) sampleRate, true);
    butterworth (airNoiseHp[1], 4000.0f, (float) sampleRate, true);
    butterworth (revHp[0], 300.0f, (float) sampleRate, true);
    butterworth (revHp[1], 300.0f, (float) sampleRate, true);

    splitSm = splitTarget;
    updateCrossover();

    // Prepare-time full clears are allowed (allocation path); reset() itself
    // must stay bounded, so the bulk clears live here only.
    oversampler.reset();
    reverb.reset();
    revFlushLength = (int) sampleRate;   // ~1 s decay flush after reset()
    reset();
    revFlushRemaining = 0;               // fresh prepare: already clean
}

void BassFXChain::reset() noexcept
{
    // Bounded, allocation-free (audit fix 5): logical invalidation + small
    // scalar state only. See the header note for the oversampler/reverb
    // policy (residue masked by the shell fade-in; reverb decay-flushed).
    chorus.reset();
    delay.reset();
    revFlushRemaining = revFlushLength;
    for (auto& s : subLp) s.reset();
    for (auto& chs : topHp)
        for (auto& s : chs) s.reset();
    for (auto& s : airNoiseHp) s.reset();
    for (auto& s : revHp) s.reset();
    subRing.fill (0.0f);                 // 64 floats: bounded
    airLp[0] = airLp[1] = 0.0f;
    airBpS1[0] = airBpS1[1] = airBpS2[0] = airBpS2[1] = 0.0f;
    airGateSm = 0.0f;
    dcState[0][0] = dcState[0][1] = dcState[1][0] = dcState[1][1] = 0.0f;
    modeXf = 1.0f;
    modePrev = modeCur;
}

void BassFXChain::setParams (const UndertowSnapshot& s, double bpm)
{
    splitTarget = s.splitHz;
    subGainTarget = s.subLevel;

    driveLinTarget = juce::Decibels::decibelsToGain (juce::jlimit (0.0f, 48.0f, s.driveDb));
    makeupTarget = juce::Decibels::decibelsToGain (-0.5f * juce::jlimit (0.0f, 48.0f, s.driveDb));
    if (s.driveMode != modeCur && modeXf >= 1.0f)
    {
        modePrev = modeCur;
        modeCur = s.driveMode;
        modeXf = 0.0f;
    }

    // Ensemble amount -> depth/mix, rate fixed at 0.35 Hz.
    chorus.setParams (0.35f, 0.6f * s.choAmt, 0.5f * s.choAmt);

    const double bpmSafe = (std::isfinite (bpm) && bpm > 1.0) ? juce::jmax (60.0, bpm) : 120.0;
    const int div = juce::jlimit (0, (int) delayDivBeats.size() - 1, s.dlyDiv);
    const float delaySamples = (float) (delayDivBeats[(size_t) div] * 60.0 / bpmSafe * fs);
    delay.setParams (delaySamples, s.dlyFb, s.dlyMix);

    widthTarget = s.width;
    shelfGainTarget = juce::Decibels::decibelsToGain (s.airShelfDb);
    airNoiseAmt = s.airNoise;
    airOn = s.topEnabled && s.airNoise > 1.0e-4f;
    airGateTarget = airOn ? juce::jlimit (0.0f, 1.0f, s.airGate) : 0.0f;

    juce::Reverb::Parameters rp;
    rp.roomSize = s.revSize;
    rp.damping = 0.55f;
    rp.wetLevel = s.revMix / 3.0f;      // juce::Reverb scales wet by 3
    rp.dryLevel = 0.0f;                 // dry handled outside (wet path is HP'd)
    rp.width = 1.0f;
    rp.freezeMode = 0.0f;
    revUserParams = rp;
    if (revFlushRemaining <= 0)
        reverb.setParameters (rp);      // during a flush the flush params rule
    revDryComp = 1.0f - 0.6f * s.revMix;

    gainTarget = juce::Decibels::decibelsToGain (s.outGainDb);
}

void BassFXChain::process (juce::AudioBuffer<float>& subMono, juce::AudioBuffer<float>& topStereo,
                           int numSamples)
{
    if (numSamples == 0)
        return;

    // Crossover tuning: smoothed once per block (sample-rate-defined time
    // constant applied for this block length, so it persists across chunks).
    {
        const float blockCoef = 1.0f - std::exp (-(float) numSamples / (0.015f * (float) fs));
        splitSm += blockCoef * (splitTarget - splitSm);
        updateCrossover();

        // Keytracked AIR band-pass: centre = 8x voice frequency, 2..12 kHz,
        // Q ~1.2 (TPT SVF); coefficients follow the smoothed pitch per block.
        voiceFreqSm += blockCoef * (voiceFreqTarget - voiceFreqSm);
        const float fc = juce::jlimit (2000.0f, 12000.0f, 8.0f * voiceFreqSm);
        airBpG = std::tan (3.14159265f * juce::jmin (fc, 0.45f * (float) fs) / (float) fs);
        constexpr float airBpK = 1.0f / 1.2f;
        airBpA1 = 1.0f / (1.0f + airBpG * (airBpG + airBpK));
    }

    auto* subP = subMono.getWritePointer (0);
    auto* l = topStereo.getWritePointer (0);
    auto* r = topStereo.getWritePointer (1);

    // ---- SUB lane: LR4 low-pass at the split -> gain -> alignment delay ----
    // Delay = drive oversampler latency minus the sub path's own decimator
    // latency (fix 10). The ring index stays in [0, 64): the read position is
    // computed in that small modular domain, so float precision holds forever
    // (audit fix 1 — the old grow-forever index corrupted audio after ~2^24
    // samples).
    const float alignDelay = juce::jmax (0.0f, oversampler.getLatencyInSamples() - subLatency);
    for (int i = 0; i < numSamples; ++i)
    {
        subGainSm += smooth * (subGainTarget - subGainSm);
        float v = subLp[1].process (subLp[0].process (subP[i])) * subGainSm;

        subRing[subRingIdx] = v;
        const float rp = (float) subRingIdx + 64.0f - alignDelay;   // in [58, 128)
        const int i0 = (int) rp;
        const float fr = rp - (float) i0;
        const float a = subRing[(uint32_t) i0 & 63u];
        const float b = subRing[(uint32_t) (i0 + 1) & 63u];
        subP[i] = a + fr * (b - a);
        subRingIdx = (subRingIdx + 1u) & 63u;
    }

    // ---- TOP lane: crunch drive, always-run 4x oversampled -----------------
    {
        juce::dsp::AudioBlock<float> block (topStereo.getArrayOfWritePointers(), 2, 0,
                                            (size_t) numSamples);
        auto up = oversampler.processSamplesUp (block);

        auto shapeFor = [] (int mode, float x) noexcept
        {
            if (mode == 1)
                return juce::jlimit (-1.0f, 1.0f, x);   // Clip
            if (mode == 2)
                return trifoldFx (x);                   // Fold
            return std::tanh (x);                       // Soft
        };

        const size_t upLen = up.getNumSamples();
        float* upL = up.getChannelPointer (0);
        float* upR = up.getChannelPointer (1);

        // Identity at zero drive (the fog FXChain precedent): once the smoothed
        // gain has converged to unity, skip the shaper — the oversampler still
        // runs so latency stays constant. Smoothers advance by the block.
        if (driveLinTarget <= 1.001f && driveLinSm <= 1.002f && modeXf >= 1.0f)
        {
            const float bc = 1.0f - std::pow (1.0f - smoothUp, (float) upLen);
            driveLinSm += bc * (driveLinTarget - driveLinSm);
            makeupSm += bc * (makeupTarget - makeupSm);
            modePrev = modeCur;
        }
        else
        for (size_t i = 0; i < upLen; ++i)
        {
            driveLinSm += smoothUp * (driveLinTarget - driveLinSm);
            makeupSm += smoothUp * (makeupTarget - makeupSm);
            if (modeXf < 1.0f)
                modeXf = juce::jmin (1.0f, modeXf + modeXfInc);

            for (float* d : { upL, upR })
            {
                const float x = driveLinSm * d[i];
                float y = shapeFor (modeCur, x);
                if (modeXf < 1.0f)
                {
                    const float yPrev = shapeFor (modePrev, x);
                    y = yPrev + modeXf * (y - yPrev);
                }
                d[i] = y * makeupSm;
            }
        }
        oversampler.processSamplesDown (block);
    }

    // ---- re-high-pass (LR4 at the split) after the nonlinearity ------------
    for (int i = 0; i < numSamples; ++i)
    {
        l[i] = topHp[0][1].process (topHp[0][0].process (l[i]));
        r[i] = topHp[1][1].process (topHp[1][0].process (r[i]));
    }

    // ---- ensemble -> ping-pong delay ---------------------------------------
    {
        juce::AudioBuffer<float> view (topStereo.getArrayOfWritePointers(), 2, numSamples);
        chorus.process (view);
    }
    delay.process (topStereo, numSamples);

    // ---- M/S width + AIR (shelf + gated shimmer noise), pre-reverb ---------
    for (int i = 0; i < numSamples; ++i)
    {
        widthSm += smooth * (widthTarget - widthSm);
        shelfGainSm += smooth * (shelfGainTarget - shelfGainSm);
        airGateSm += smooth * (airGateTarget - airGateSm);

        const float mid = 0.5f * (l[i] + r[i]);
        const float side = 0.5f * (l[i] - r[i]) * widthSm;
        float xl = mid + side;
        float xr = mid - side;

        // 1st-order 6 kHz high shelf.
        airLp[0] += airLpCoef * (xl - airLp[0]);
        airLp[1] += airLpCoef * (xr - airLp[1]);
        xl += (shelfGainSm - 1.0f) * (xl - airLp[0]);
        xr += (shelfGainSm - 1.0f) * (xr - airLp[1]);

        if (airOn)
        {
            // Envelope-gated shimmer, two mixed layers (owner feel pass):
            //   40%: white noise -> 2nd-order HP at 4 kHz (the original hiss)
            //   60%: the same noise through a keytracked resonant band-pass
            //        (8x the voice pitch, Q ~1.2) — the noise belongs to the
            //        note instead of sitting on top of it.
            // gain = smoothed(topAmpEnv x velocity) x amount. Exactly zero
            // when the TOP is disabled or amount is 0 (sub null protection).
            constexpr float airBpK = 1.0f / 1.2f;
            for (int ch = 0; ch < 2; ++ch)
            {
                noiseRng[ch] = noiseRng[ch] * 1664525u + 1013904223u;
                const float w = (float) (int32_t) noiseRng[ch] * 4.6566129e-10f;

                const float hpLayer = airNoiseHp[ch].process (w);

                const float hp = (w - (airBpG + airBpK) * airBpS1[ch] - airBpS2[ch]) * airBpA1;
                const float bp = airBpG * hp + airBpS1[ch];
                airBpS1[ch] = airBpG * hp + bp;
                const float lp = airBpG * bp + airBpS2[ch];
                airBpS2[ch] = airBpG * bp + lp;

                const float n = (0.4f * hpLayer + 0.6f * bp * 1.2f)
                              * airGateSm * airNoiseAmt * 0.35f;
                if (ch == 0) xl += n; else xr += n;
            }
        }

        l[i] = xl;
        r[i] = xr;
    }

    // ---- reverb: wet input high-passed 300 Hz 12 dB/oct --------------------
    {
        auto* wl = wetBuffer.getWritePointer (0);
        auto* wr = wetBuffer.getWritePointer (1);
        if (revFlushRemaining > 0)
        {
            // Deferred post-reset flush (audit fix 5): instead of memsetting
            // the reverb's delay network on the audio thread, run it on zero
            // input with a tiny dead room until the old tail has decayed out.
            // The wet branch is muted for the duration, so the stale tail is
            // never audible; dry passes at unity.
            juce::Reverb::Parameters fp;
            fp.roomSize = 0.0f;
            fp.damping = 1.0f;
            fp.wetLevel = 0.0f;
            fp.dryLevel = 0.0f;
            fp.width = 1.0f;
            fp.freezeMode = 0.0f;
            reverb.setParameters (fp);
            for (int i = 0; i < numSamples; ++i)
            {
                wl[i] = wr[i] = 0.0f;
                l[i] *= revDryComp;   // keep dry gain staging identical
                r[i] *= revDryComp;
            }
            reverb.processStereo (wl, wr, numSamples);
            revFlushRemaining -= numSamples;
            if (revFlushRemaining <= 0)
                reverb.setParameters (revUserParams);
        }
        else
        {
            for (int i = 0; i < numSamples; ++i)
            {
                wl[i] = revHp[0].process (l[i]);
                wr[i] = revHp[1].process (r[i]);
            }
            reverb.processStereo (wl, wr, numSamples);   // dryLevel = 0: wet only
            for (int i = 0; i < numSamples; ++i)
            {
                l[i] = l[i] * revDryComp + wl[i];
                r[i] = r[i] * revDryComp + wr[i];
            }
        }
    }

    // ---- sum lanes -> out gain -> DC blocker -> stereo-linked limiter ------
    for (int i = 0; i < numSamples; ++i)
    {
        gainSm += smooth * (gainTarget - gainSm);
        float xl = (l[i] + subP[i]) * gainSm;
        float xr = (r[i] + subP[i]) * gainSm;

        for (int ch = 0; ch < 2; ++ch)
        {
            float& v = ch == 0 ? xl : xr;
            const float x1 = dcState[ch][0], y1 = dcState[ch][1];
            const float blocked = v - x1 + dcR * y1;
            dcState[ch][0] = v;
            dcState[ch][1] = blocked;
            v = blocked;
        }

        // ONE gain from the linked peak, applied to both channels — the mono
        // sub must never decorrelate (amendment 11).
        const float peak = juce::jmax (std::abs (xl), std::abs (xr));
        const float g = peak > 1.0e-9f ? 2.0f * std::tanh (0.5f * peak) / peak : 1.0f;
        l[i] = xl * g;
        r[i] = xr * g;
    }
}

} // namespace bass
