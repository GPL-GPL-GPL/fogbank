#include "BassVoice.h"

namespace bass
{
static float centsToRatio (float cents) { return std::exp2 (cents / 1200.0f); }

void BassVoice::prepare (double sampleRate, int maxBlockSize, uint32_t seed)
{
    fs = sampleRate;
    sub.prepare (sampleRate);
    rumble.prepare (sampleRate);
    click.prepare (sampleRate, seed);
    subEnv.prepare (sampleRate);
    topEnv.prepare (sampleRate);
    modEnv.prepare (sampleRate);
    dropEnv.prepare (sampleRate);

    juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) maxBlockSize, 2 };
    svf.prepare (spec);
    svf.setType (juce::dsp::StateVariableTPTFilterType::lowpass);

    // Control-rate one-pole: ~10 ms for a 32-sample update interval,
    // sample-rate defined so it persists identically across chunk boundaries.
    smoothCtl = 1.0f - std::exp (-(float) subBlock / (0.010f * (float) sampleRate));

    rng = seed * 2246822519u + 3266489917u;
    hardStop();
    splitSm = 110.0f;
    cutoffSm = 2200.0f;
    setHpCoefficients (splitSm);
}

void BassVoice::noteOn (int midiNote, float velocity01, bool fresh, bool retrigger)
{
    jassert (snap != nullptr);
    const auto& p = *snap;

    targetNote = (float) midiNote;
    velGainTarget = juce::Decibels::decibelsToGain (-6.0f * (1.0f - velocity01));
    vel01 = velocity01;

    // Stepped params latch on every note-on (never mid-note).
    latched.table = juce::jlimit (0, WavetableBank::numFamilies - 1, p.topTable);
    latched.coarseSemis = p.topCoarseSemis;
    latched.uniCount = juce::jlimit (1, maxUnison, p.uniCount);

    if (fresh)
    {
        // FRESH note (voice fully silent): the only place phase resets, the
        // 808 drop, the click and velocity-snap ever happen (amendment 10).
        currentNote = targetNote;
        const float f0 = 440.0f * std::exp2 ((currentNote - 69.0f) / 12.0f);
        lastFreq = f0;
        // Audit fix 8: the very first rendered increment starts at the FULL
        // drop offset (note + dropSemis) and ramps down to the first control
        // block's decayed value — never upward from base pitch.
        incCur = f0 * std::exp2 (p.dropSemis / 12.0f) / (float) fs;
        incStep = 0.0f;
        velGainSm = velGainTarget;

        sub.resetPhase();
        rumble.setTargets (f0, p.rumble01);
        rumble.noteStart();   // logical clear + snap tuning to this note
        for (int c = 0; c < maxUnison; ++c)
        {
            rng = rng * 1664525u + 1013904223u;
            const bool center = (c == latched.uniCount / 2);
            wt[c].resetPhase (center ? 0.0f : (float) (rng >> 8) / 16777216.0f);
        }

        subEnv.reset();
        topEnv.reset();
        modEnv.reset();
        dropEnv.trigger (p.dropSemis, p.dropTimeSec);
        click.trigger (p.clickLevel, p.clickToneHz, p.clickDecaySec, f0);

        svf.reset();
        for (auto& chs : hp)
            for (auto& st : chs)
                st.reset();
        cutoffSm = p.fltCutoffHz;
        morphCur = juce::jlimit (0.0f, 1.0f, p.topMorph);
        morphStep = 0.0f;
        topLevelSm = p.topLevel;

        subEnv.setTimes (p.subA, p.subD, p.subS, p.subR);
        topEnv.setTimes (p.ampA, p.ampD, p.ampS, p.ampR);
        modEnv.setTimes (p.modA, p.modD, 0.0f, p.modD);
        subEnv.noteOn();
        topEnv.noteOn();
        modEnv.noteOn();
    }
    else if (retrigger)
    {
        // Retrig overlap (or a note landing on a releasing tail): envelopes
        // restart FROM THEIR CURRENT LEVEL (ExpADSR attacks chase from
        // wherever they are); no phase reset while the previous note still
        // sounds, no drop, no click (amendment 10).
        subEnv.noteOn();
        topEnv.noteOn();
        modEnv.noteOn();
    }
    // Legato overlap: glide only — envelopes, phase, drop and click continue.
}

void BassVoice::noteOff() noexcept
{
    subEnv.noteOff();
    topEnv.noteOff();
    modEnv.noteOff();
}

void BassVoice::hardStop() noexcept
{
    subEnv.reset();
    topEnv.reset();
    modEnv.reset();
    click.reset();
    sub.resetState();
    rumble.noteStart();   // logical invalidation only
    svf.reset();
    for (auto& chs : hp)
        for (auto& st : chs)
            st.reset();
    incStep = 0.0f;
}

void BassVoice::setHpCoefficients (float freqHz)
{
    // 2nd-order Butterworth HP (Q = 1/sqrt(2)); two identical stages = LR4.
    const float f = juce::jlimit (20.0f, 0.45f * (float) fs, freqHz);
    const float w = 3.14159265f * f / (float) fs;
    const float k = std::tan (w);
    const float k2 = k * k;
    const float sq2k = 1.41421356f * k;
    const float norm = 1.0f / (1.0f + sq2k + k2);

    const float b0 = norm;
    const float b1 = -2.0f * norm;
    const float b2 = norm;
    const float a1 = 2.0f * (k2 - 1.0f) * norm;
    const float a2 = (1.0f - sq2k + k2) * norm;

    for (auto& chs : hp)
        for (auto& st : chs)
        {
            st.b0 = b0; st.b1 = b1; st.b2 = b2;
            st.a1 = a1; st.a2 = a2;
        }
}

void BassVoice::updateControlRate (int subLen)
{
    const auto& p = *snap;

    // ---- pitch pipeline ----------------------------------------------------
    if (p.glideSec > 0.001f)
    {
        const float coef = 1.0f - std::exp (-(float) subLen / ((float) fs * p.glideSec / 4.6f));
        currentNote += coef * (targetNote - currentNote);
    }
    else
        currentNote = targetNote;

    const float dropVal = dropEnv.processBlock (subLen);
    const float note = currentNote + dropVal + p.lfoPitchCents * 0.01f;
    const float freq = 440.0f * std::exp2 ((note - 69.0f) / 12.0f);
    lastFreq = freq;

    // Ramp the sub-lane increment linearly to the new target across this
    // sub-block: per-sample smoothed instantaneous frequency feeds the mip.
    const float incTarget = freq / (float) fs;
    incStep = (incTarget - incCur) / (float) subLen;

    // ---- sub oscillator + rumble comb --------------------------------------
    sub.setParams (p.subHarm, p.subDriveDb, freq);
    rumble.setTargets (freq, p.rumble01);

    // ---- top oscillator stack ----------------------------------------------
    topRatio = std::exp2 ((latched.coarseSemis + p.topFineCents * 0.01f) / 12.0f);
    const int copies = latched.uniCount;
    uniGain = 1.0f / std::sqrt ((float) copies);
    for (int c = 0; c < copies; ++c)
    {
        const float x = copies > 1 ? 2.0f * (float) c / (float) (copies - 1) - 1.0f : 0.0f;
        const float det = p.uniDetuneCents * x * (0.4f + 0.6f * std::abs (x));
        detRatio[c] = centsToRatio (det);
        const float pan = x * p.uniSpread * 0.5f + 0.5f;
        panL[c] = std::cos (pan * 1.5707963f);
        panR[c] = std::sin (pan * 1.5707963f);
    }

    // ---- morph target (base incl. macro/LFO1 + mod envelope) ---------------
    const float morphTarget = juce::jlimit (0.0f, 1.0f,
        p.topMorph + p.modMorph * modEnv.getLevel());
    morphStep = (morphTarget - morphCur) / (float) subLen;

    // ---- split HP + filter -------------------------------------------------
    splitSm += smoothCtl * (p.splitHz - splitSm);
    setHpCoefficients (splitSm);

    const float keyOct = p.fltTrack * (currentNote - 48.0f) / 12.0f;
    const float envOct = p.fltEnvOct * modEnv.getLevel();
    float cutoff = p.fltCutoffHz * std::exp2 (keyOct + envOct);
    cutoff = juce::jlimit (20.0f, juce::jmin (20000.0f, 0.45f * (float) fs), cutoff);
    cutoffSm += smoothCtl * (cutoff - cutoffSm);
    svf.setCutoffFrequency (cutoffSm);
    svf.setResonance (juce::jlimit (0.5f, 8.0f, p.fltQ));

    // ---- gains + envelope times (follow the macro-scaled snapshot) ---------
    topLevelSm += smoothCtl * (p.topLevel - topLevelSm);
    velGainSm += smoothCtl * (velGainTarget - velGainSm);

    subEnv.setTimes (p.subA, p.subD, p.subS, p.subR);
    topEnv.setTimes (p.ampA, p.ampD, p.ampS, p.ampR);
    modEnv.setTimes (p.modA, p.modD, 0.0f, p.modD);
}

void BassVoice::render (juce::AudioBuffer<float>& subMono, juce::AudioBuffer<float>& topStereo,
                        int startSample, int numSamples)
{
    if (! isActive() || snap == nullptr)
        return;

    while (numSamples > 0)
    {
        const int subLen = juce::jmin (subBlock, numSamples);
        updateControlRate (subLen);

        auto* subOut = subMono.getWritePointer (0, startSample);
        auto* topL = topStereo.getWritePointer (0, startSample);
        auto* topR = topStereo.getWritePointer (1, startSample);

        const int copies = latched.uniCount;
        const int family = latched.table;
        const bool topActive = topEnv.isActive() && bank.isReady();
        const bool subActive = subEnv.isActive();
        const bool clickActive = click.isActive();

        // ---- SUB lane (mono): 2x synthesis + half-band decimation, then the
        // key-tracked RUMBLE comb (post-drive, pre-ADSR gain) ---------------
        if (subActive)
        {
            sub.processBlock (subScratch, subLen, incCur + incStep, incStep);
            rumble.processBlock (subScratch, subLen);
            for (int n = 0; n < subLen; ++n)
                subOut[n] += subScratch[n] * subEnv.process() * velGainSm;
        }

        for (int n = 0; n < subLen; ++n)
        {
            incCur += incStep;

            // ---- TOP lane (stereo) -----------------------------------------
            float l = 0.0f, r = 0.0f;
            if (topActive)
            {
                morphCur += morphStep;
                const float m = morphCur < 0.0f ? 0.0f : (morphCur > 1.0f ? 1.0f : morphCur);
                const float baseInc = incCur * topRatio;
                for (int c = 0; c < copies; ++c)
                {
                    const float s = wt[c].process (bank, family, m, baseInc * detRatio[c]) * uniGain;
                    l += s * panL[c];
                    r += s * panR[c];
                }

                const float amp = topEnv.process() * velGainSm * topLevelSm;
                modEnv.process();

                // LR4 high-pass at the split (both stages per channel).
                l = hp[0][1].process (hp[0][0].process (l));
                r = hp[1][1].process (hp[1][0].process (r));

                // SVF low-pass, then the top amp envelope.
                l = svf.processSample (0, l) * amp;
                r = svf.processSample (1, r) * amp;
            }

            // CLICK: post-HP, pre-drive-lane; its own envelope, not the top
            // ADSR (it is the attack transient).
            if (clickActive)
            {
                const float c = click.process() * velGainSm * 0.7071f;
                l += c;
                r += c;
            }

            topL[n] += l;
            topR[n] += r;
        }

        startSample += subLen;
        numSamples -= subLen;

        if (! isActive())
        {
            // Never leave stale filter energy for the next fresh note.
            svf.reset();
            for (auto& chs : hp)
                for (auto& st : chs)
                    st.reset();
            return;
        }
    }
}

} // namespace bass
