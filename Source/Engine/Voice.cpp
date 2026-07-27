#include "Voice.h"
#include "SynthEngine.h"

namespace fog
{
static float centsToRatio (float cents) { return std::exp2 (cents / 1200.0f); }

void Voice::prepare (double sampleRate, int maxBlockSize, uint32_t seed)
{
    fs = sampleRate;
    ampEnv.prepare (sampleRate);
    modEnv.prepare (sampleRate);
    pitchEnv.prepare (sampleRate);
    drift.prepare (sampleRate);
    drift.seed (seed);
    combs.prepare (sampleRate, maxBlockSize);

    juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) maxBlockSize, 2 };
    svf.prepare (spec);
    svf.setType (juce::dsp::StateVariableTPTFilterType::lowpass);

    noiseRng = seed * 2654435761u + 1u;
    noiseHpCoef = 1.0f - std::exp (-2.0f * 3.14159265f * 80.0f / (float) sampleRate);
    ampEnv.reset();
    modEnv.reset();
    noiseLp = 0.0f;
    samplesSinceOn = 0;
    if (isVoiceActive())
        clearCurrentNote();   // sample-rate change = hard reset, no stale notes
}

void Voice::startNote (int midiNote, float velocity, juce::SynthesiserSound*, int pitchWheelPos)
{
    const auto& p = engine.params();

    // Latch stepped parameters for the lifetime of this note.
    latched.ratioA = p.bankA.ratio;
    latched.ratioB = p.bankB.ratio;
    latched.ratioC = p.bankC.ratio;
    latched.combRatio1 = p.comb1Ratio;
    latched.combRatio2 = p.comb2Ratio;
    latched.combSeries = p.combSeries;
    latched.uniCount = p.uniCount;

    targetNote = (float) midiNote;
    const bool wasSilent = ! ampEnv.isActive();
    if (wasSilent || p.glideSeconds <= 0.0f)
        currentNote = targetNote;

    bendTarget = bendSemis = ((float) pitchWheelPos - 8192.0f) / 8192.0f * 2.0f;

    velGain   = juce::Decibels::decibelsToGain (-6.0f * (1.0f - velocity));
    velCutOct = velocity;

    // Randomize unison phases each note-on (center copy deterministic at 0 so
    // stab attacks keep their punch).
    for (int b = 0; b < 3; ++b)
        for (int c = 0; c < maxUnison; ++c)
        {
            noiseRng = noiseRng * 1664525u + 1013904223u;
            const bool center = (c == latched.uniCount / 2);
            banks[b].osc[c].reset (center ? 0.0f : (float) (noiseRng >> 8) / 16777216.0f);
        }

    ampEnv.setTimes (p.ampA, p.ampD, p.ampS, p.ampR);
    modEnv.setTimes (p.modA, p.modD, p.modS, p.modR);
    ampEnv.reset();
    modEnv.reset();
    ampEnv.noteOn();
    modEnv.noteOn();
    pitchEnv.trigger (p.penvSemis, p.penvSeconds);

    smoothedFreq = 440.0f * std::exp2 ((currentNote - 69.0f) / 12.0f);
    cutoffSmoothed = p.fltCutoffHz;
    // Compute this note's comb targets BEFORE noteStart so the snap-to-target
    // lands on the new tuning, not the previous note's.
    combs.setTargets (smoothedFreq, makeCombParams (p));
    combs.noteStart();
    svf.reset();
    samplesSinceOn = 0;
    noteOnTime = engine.nextNoteStamp();
}

void Voice::stopNote (float, bool allowTailOff)
{
    if (allowTailOff)
    {
        ampEnv.noteOff();
        modEnv.noteOff();
    }
    else
    {
        hardStop();   // JUCE contract: a hard stop silences and frees the voice now
    }
}

void Voice::hardStop() noexcept
{
    ampEnv.reset();
    modEnv.reset();
    combs.noteStart();   // logical clear of ring state (energy -> 0), no memsets
    svf.reset();
    clearCurrentNote();
}

void Voice::pitchWheelMoved (int newValue)
{
    bendTarget = ((float) newValue - 8192.0f) / 8192.0f * 2.0f;
}

void Voice::controllerMoved (int controllerNumber, int newValue)
{
    if (controllerNumber == 1)
        modWheel = (float) newValue / 127.0f;
}

CombSection::Params Voice::makeCombParams (const ParamSnapshot& p) const
{
    CombSection::Params cp;
    cp.ratio1 = latched.combRatio1;  cp.fb1 = p.comb1Fb;
    cp.ratio2 = latched.combRatio2;  cp.fb2 = p.comb2Fb;
    cp.dampHz = p.combDampHz;
    cp.keytrack = p.combTrack;
    cp.mix = p.combMix;
    cp.series = latched.combSeries;
    return cp;
}

void Voice::updateControlRate (int subLen)
{
    const auto& p = engine.params();

    // --- pitch pipeline (single source of truth for oscs AND combs) ---------
    if (p.glideSeconds > 0.0f)
    {
        const float coef = 1.0f - std::exp (-(float) subLen / ((float) fs * p.glideSeconds / 4.6f));
        currentNote += coef * (targetNote - currentNote);
    }
    else
        currentNote = targetNote;

    bendSemis += 0.3f * (bendTarget - bendSemis);

    driftVal = drift.process (p.driftRateHz, subLen);
    const float driftSemis = driftVal * p.driftDepthCents * 0.01f;

    const float vibFade = juce::jmin (1.0f, (float) samplesSinceOn / (0.3f * (float) fs));
    const float vibCents = (p.vibDepthCents + 25.0f * modWheel) * vibFade;
    const float vib = std::sin (engine.vibratoPhase() * 6.2831853f) * vibCents * 0.01f;

    const float pitchSag = pitchEnv.processBlock (subLen);

    const float note = currentNote + bendSemis + driftSemis + vib + pitchSag;
    smoothedFreq = 440.0f * std::exp2 ((note - 69.0f) / 12.0f);

    // --- oscillator bank setup ---------------------------------------------
    const float ratios[3] = { latched.ratioA, latched.ratioB, latched.ratioC };
    const ParamSnapshot::Bank* defs[3] = { &p.bankA, &p.bankB, &p.bankC };
    const float nyLimit = 0.45f * (float) fs;

    for (int b = 0; b < 3; ++b)
    {
        auto& bank = banks[b];
        const auto& def = *defs[b];
        const int copies = (b == 2) ? 1 : latched.uniCount;
        const float baseFreq = smoothedFreq * ratios[b] * centsToRatio (def.fine);

        bank.copies = copies;
        bank.wave = def.wave;
        bank.active = def.level > 0.0001f && baseFreq < nyLimit;
        bank.gain = def.level / std::sqrt ((float) copies);

        if (! bank.active)
            continue;

        for (int c = 0; c < copies; ++c)
        {
            float x = copies > 1 ? 2.0f * (float) c / (float) (copies - 1) - 1.0f : 0.0f;
            const float det = p.uniDetuneCents * x * (0.4f + 0.6f * std::abs (x));
            float f = baseFreq * centsToRatio (b == 2 ? 0.0f : det);
            if (f >= nyLimit) f = nyLimit * 0.999f;
            bank.inc[c] = f / (float) fs;

            const float pan = (b == 2 ? 0.0f : x * p.uniSpread) * 0.5f + 0.5f;   // 0..1
            bank.panL[c] = std::cos (pan * 1.5707963f);
            bank.panR[c] = std::sin (pan * 1.5707963f);
        }
    }

    // --- comb targets -------------------------------------------------------
    combs.setTargets (smoothedFreq, makeCombParams (p));

    // --- filter -------------------------------------------------------------
    const float keyOct = p.fltTrack * (currentNote - 60.0f) / 12.0f;
    const float envOct = p.fltEnvOct * modEnv.getLevel();
    const float velOct = 0.4f * velCutOct;   // gentle fixed velocity->brightness
    float cutoff = p.fltCutoffHz * std::exp2 (keyOct + envOct + velOct
                                              + driftVal * 0.05f * (p.driftDepthCents / 25.0f));
    cutoff = juce::jlimit (20.0f, juce::jmin (20000.0f, 0.45f * (float) fs), cutoff);
    cutoffSmoothed += 0.25f * (cutoff - cutoffSmoothed);
    svf.setCutoffFrequency (cutoffSmoothed);
    svf.setResonance (juce::jlimit (0.5f, 8.0f, p.fltQ));   // JUCE TPT SVF takes Q directly

    // Amp/mod envelope times follow the (macro-scaled) snapshot each block.
    ampEnv.setTimes (p.ampA, p.ampD, p.ampS, p.ampR);
    modEnv.setTimes (p.modA, p.modD, p.modS, p.modR);
}

void Voice::renderNextBlock (juce::AudioBuffer<float>& output, int startSample, int numSamples)
{
    if (! ampEnv.isActive() && combs.wetEnergy() < 3.16e-5f)
    {
        if (isVoiceActive())
            clearCurrentNote();   // never leave a silent voice marked active
        return;
    }

    const auto& p = engine.params();
    const float drive = 1.2f;

    while (numSamples > 0)
    {
        const int subLen = juce::jmin (subBlock, numSamples);
        updateControlRate (subLen);

        const bool envActive = ampEnv.isActive();
        const bool tailOnly = ! envActive;

        for (int n = 0; n < subLen; ++n)
        {
            const float amp = ampEnv.process() * velGain;
            modEnv.process();

            float l = 0.0f, r = 0.0f;
            if (! tailOnly)
            {
                for (int b = 0; b < 3; ++b)
                {
                    auto& bank = banks[b];
                    if (! bank.active)
                        continue;
                    for (int c = 0; c < bank.copies; ++c)
                    {
                        const float s = bank.osc[c].process (bank.inc[c], bank.wave) * bank.gain;
                        l += s * bank.panL[c];
                        r += s * bank.panR[c];
                    }
                }

                // Noise: white -> 80 Hz HP, shared L/R (mono breath is fine).
                if (p.noiseLevel > 0.0001f)
                {
                    noiseRng = noiseRng * 1664525u + 1013904223u;
                    const float w = (float) (int32_t) noiseRng * 4.6566129e-10f;
                    noiseLp += noiseHpCoef * (w - noiseLp);
                    const float hp = (w - noiseLp) * p.noiseLevel * 0.7f;
                    l += hp;
                    r += hp;
                }

                // Amp envelope on the excitation (pre-comb) so comb tails ring
                // out naturally after release.
                l *= amp;
                r *= amp;

                // Fixed gentle drive bounds resonant peaks entering the combs.
                l = std::tanh (drive * l);
                r = std::tanh (drive * r);
            }

            scratchL[n] = l;
            scratchR[n] = r;
        }

        combs.process (scratchL, scratchR, subLen);

        auto* outL = output.getWritePointer (0, startSample);
        auto* outR = output.getWritePointer (juce::jmin (1, output.getNumChannels() - 1), startSample);
        for (int n = 0; n < subLen; ++n)
        {
            outL[n] += svf.processSample (0, scratchL[n]);
            outR[n] += svf.processSample (1, scratchR[n]);
        }

        samplesSinceOn += subLen;
        startSample += subLen;
        numSamples -= subLen;

        if (! ampEnv.isActive() && combs.wetEnergy() < 3.16e-5f)
        {
            clearCurrentNote();
            svf.reset();
            return;
        }
    }
}

} // namespace fog
