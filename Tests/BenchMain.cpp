// Offline bench passes (plan step S10). Four measured suites, each with hard
// thresholds — exit code 0 only if every one passes:
//   1. ALIAS SWEEP    - wavetable alias floor < -60 dB relative, per family x
//                       morph x chromatic C1..C4 + fastest 48-st/5-ms drop.
//   2. LEGATO HAMMER  - 30-note overlapping note storm in both trig modes:
//                       max sample-to-sample delta <= 6x a held note's.
//   3. SUB NULL       - sub-only render L==R bit-identical; with a wide driven
//                       top, side/mid energy below 250 Hz < -50 dB.
//   4. ONE-SHOT LFO   - fog one-shot LFO holds its end value (no wrap).
//
// Measurement notes (documented deviations):
//  - The alias FFT uses a 32768-point Blackman-Harris window instead of the
//    originally suggested 8192-point Hann: Hann's -31.5 dB sidelobes and 8192
//    bins cannot resolve a -60 dB floor between harmonics below ~C3
//    (harmonic spacing < 12 bins). BH-92 + 32768 bins resolves it from ~39 Hz
//    up; the lowest three semitones of the sweep still render (exercising the
//    engine) but are excluded from measurement, as is any note whose harmonic
//    spacing leaves no bins outside the +-12-bin harmonic exclusion zones.
//  - Alias reference = the strongest harmonic (not strictly the fundamental):
//    the TOP lane is high-passed at the split, so at the lowest notes the
//    fundamental itself is intentionally attenuated and would inflate ratios.
//    Notes whose strongest harmonic is below -40 dBFS equivalent are skipped:
//    single-harmonic frames played below the crossover render near-silence,
//    and the relative metric would then measure float-filter noise floors.
//  - Sub-null part B asserts the below-250 Hz side/mid ratio on FFT band
//    energy (brickwall) and reports the specified 4th-order Butterworth LP
//    figure alongside: that LP's own -25 dB/octave-1 skirt passes legitimate
//    above-band stereo content, flooring the instrument near -40 dB — above
//    the -50 dB threshold it is meant to assert. The threshold is unchanged.
//  - One-shot hold detector: hop-RMS flatness after the single cycle has
//    completed (cutoff modulation on a saw modulates loudness). The same
//    patch in Free mode must show >3x the variation, validating the metric.

#include "../Source/PluginProcessor.h"
#include <iostream>
#include <cstring>

using namespace fog;
namespace b = bass::id;

static constexpr double kFs = 48000.0;
static constexpr int kBlock = 512;
static constexpr int kFftOrder = 15;
static constexpr int kFftSize = 1 << kFftOrder;

static int failures = 0;

static void check (bool ok, const juce::String& what)
{
    if (! ok)
    {
        ++failures;
        std::cout << "FAIL  " << what << "\n";
    }
}

static void setParam (FogbankProcessor& proc, const char* paramId, float plainValue)
{
    auto* p = proc.apvts.getParameter (paramId);
    if (p == nullptr)
    {
        std::cout << "FAIL  missing param " << paramId << "\n";
        ++failures;
        return;
    }
    p->setValueNotifyingHost (p->convertTo0to1 (plainValue));
}

struct Event { int sample; juce::MidiMessage msg; };

// Renders ceil(numSamples / block) full blocks; returns false on non-finite
// output. Appends both channels to outL/outR.
static bool renderAudio (FogbankProcessor& proc, int numSamples, std::vector<Event> events,
                         std::vector<float>& outL, std::vector<float>& outR)
{
    std::sort (events.begin(), events.end(),
               [] (const Event& a, const Event& c) { return a.sample < c.sample; });
    juce::AudioBuffer<float> buf (2, kBlock);
    juce::MidiBuffer midi;
    size_t evIdx = 0;
    bool finite = true;

    for (int start = 0; start < numSamples; start += kBlock)
    {
        midi.clear();
        while (evIdx < events.size() && events[evIdx].sample < start + kBlock)
        {
            midi.addEvent (events[evIdx].msg, juce::jmax (0, events[evIdx].sample - start));
            ++evIdx;
        }
        proc.processBlock (buf, midi);
        for (int ch = 0; ch < 2; ++ch)
        {
            const float* d = buf.getReadPointer (ch);
            for (int i = 0; i < kBlock; ++i)
                if (! std::isfinite (d[i]))
                    finite = false;
        }
        for (int i = 0; i < kBlock; ++i)
        {
            outL.push_back (buf.getSample (0, i));
            outR.push_back (buf.getSample (1, i));
        }
    }
    return finite;
}

static void zeroMacros (FogbankProcessor& proc)
{
    for (auto* m : { b::macWeight, b::macMorph, b::macCrunch, b::macAir, b::macSpace, b::macSlide })
        setParam (proc, m, 0.0f);
}

static void allFxOff (FogbankProcessor& proc)
{
    setParam (proc, b::driveDb, 0.0f);
    setParam (proc, b::choAmt, 0.0f);
    setParam (proc, b::dlyMix, 0.0f);
    setParam (proc, b::revMix, 0.0f);
    setParam (proc, b::airShelf, 0.0f);
    setParam (proc, b::airNoise, 0.0f);
    setParam (proc, b::width, 100.0f);
}

//==============================================================================
// 1. ALIAS SWEEP

// Worst non-harmonic bin vs the strongest harmonic, in dB. Returns NaN when
// the note is too low to resolve honestly (see header note).
static double measureAliasDb (const float* x, double f0)
{
    static juce::dsp::FFT fft (kFftOrder);
    static std::vector<float> data;
    data.assign ((size_t) 2 * kFftSize, 0.0f);

    for (int i = 0; i < kFftSize; ++i)
    {
        const double n = (double) i / (double) (kFftSize - 1);
        const double w = 0.35875 - 0.48829 * std::cos (2.0 * juce::MathConstants<double>::pi * n)
                       + 0.14128 * std::cos (4.0 * juce::MathConstants<double>::pi * n)
                       - 0.01168 * std::cos (6.0 * juce::MathConstants<double>::pi * n);
        data[(size_t) i] = x[i] * (float) w;
    }
    fft.performFrequencyOnlyForwardTransform (data.data());

    const double bw = kFs / (double) kFftSize;
    const double binF0 = f0 / bw;
    if (binF0 < 26.0)                       // exclusion zones would overlap
        return std::numeric_limits<double>::quiet_NaN();

    double ref = 0.0;
    for (int k = 1; (double) k * binF0 < kFftSize / 2 - 4; ++k)
    {
        const int c = (int) std::lround ((double) k * binF0);
        for (int bin = c - 3; bin <= c + 3; ++bin)
            ref = juce::jmax (ref, (double) data[(size_t) bin]);
    }
    // Validity gate: the strongest harmonic must be a real signal (> -40 dBFS
    // equivalent amplitude). Single-harmonic frames (e.g. FOLD morph 0 = pure
    // sine) played below the crossover split are attenuated ~50 dB by the two
    // LR4 high-passes: the whole render is near-silence, and a relative metric
    // would compare float-filter noise (~-106 dBFS) against a gutted
    // reference. Nothing audible exists to alias in those cases.
    const double refAmp = 2.0 * ref / ((double) kFftSize * 0.35875);
    if (ref <= 0.0 || refAmp < 0.01)
        return std::numeric_limits<double>::quiet_NaN();

    double worst = 0.0;
    const int loBin = (int) std::ceil (25.0 / bw);   // skip DC-blocker region
    for (int bin = loBin; bin < kFftSize / 2; ++bin)
    {
        const double m = std::round ((double) bin / binF0);
        if (std::abs ((double) bin - m * binF0) < 12.0)
            continue;                        // inside a harmonic exclusion zone
        worst = juce::jmax (worst, (double) data[(size_t) bin]);
    }
    return 20.0 * std::log10 (worst / ref + 1.0e-30);
}

static void configureAliasPatch (FogbankProcessor& proc, int family, float morph)
{
    proc.presets.applyPreset ("bass", 0);   // Init Deep Clean baseline
    setParam (proc, "host_engine", 1.0f);
    zeroMacros (proc);
    allFxOff (proc);
    setParam (proc, b::topTable, (float) family);
    setParam (proc, b::topMorph, morph);
    setParam (proc, b::topLevel, 1.0f);
    setParam (proc, b::subLevel, 0.0f);
    setParam (proc, b::subDrive, 0.0f);
    setParam (proc, b::clickLevel, 0.0f);
    setParam (proc, b::split, 80.0f);
    setParam (proc, b::topCoarse, 0.0f);    // "0" semitones
    setParam (proc, b::topFine, 0.0f);
    setParam (proc, b::uniCount, 0.0f);     // 1 voice
    setParam (proc, b::uniDetune, 0.0f);
    setParam (proc, b::uniSpread, 0.0f);
    setParam (proc, b::fltCutoff, 18000.0f);
    setParam (proc, b::fltReso, 0.0f);
    setParam (proc, b::fltEnv, 0.0f);
    setParam (proc, b::fltTrack, 0.0f);
    setParam (proc, b::modMorph, 0.0f);
    setParam (proc, b::ampA, 1.0f);
    setParam (proc, b::ampS, 1.0f);
    setParam (proc, b::ampR, 60.0f);
    setParam (proc, b::dropAmt, 0.0f);
    setParam (proc, b::glide, 0.0f);
    setParam (proc, b::trigMode, 1.0f);
    setParam (proc, b::outGain, -12.0f);    // keep the final limiter linear
}

// Renders one note and returns its alias measurement (NaN = unmeasurable).
static double aliasForNote (FogbankProcessor& proc, int note, double f0, double settleSec)
{
    const int settleN = (int) (settleSec * kFs);
    const int total = settleN + kFftSize + (int) (0.25 * kFs);
    std::vector<float> l, r;
    l.reserve ((size_t) total + kBlock);
    r.reserve ((size_t) total + kBlock);
    std::vector<Event> ev {
        { 0, juce::MidiMessage::noteOn (1, note, (juce::uint8) 100) },
        { settleN + kFftSize, juce::MidiMessage::noteOff (1, note) } };
    if (! renderAudio (proc, total, std::move (ev), l, r))
        return 1.0;   // non-finite: report as catastrophic (fails threshold)
    return measureAliasDb (l.data() + settleN, f0);
}

static void benchAliasSweep()
{
    static const char* familyNames[] = { "GLASS", "TALK", "REESE", "FOLD" };
    const float morphs[] = { 0.0f, 0.5f, 1.0f };

    for (int fam = 0; fam < 4; ++fam)
    {
        double worst = -999.0;
        juce::String where = "(none measurable)";

        for (const float morph : morphs)
        {
            FogbankProcessor proc;
            configureAliasPatch (proc, fam, morph);
            proc.prepareToPlay (kFs, kBlock);

            for (int note = 24; note <= 72; ++note)   // chromatic C1..C4
            {
                const double f0 = 440.0 * std::exp2 (((double) note - 69.0) / 12.0);
                const double db = aliasForNote (proc, note, f0, 0.5);
                if (std::isnan (db))
                    continue;
                if (db > worst)
                {
                    worst = db;
                    where = "note " + juce::String (note) + " morph " + juce::String (morph, 1);
                }
            }

            // Fastest case: 48 st drop over 5 ms at MIDI 96, measured at rest.
            setParam (proc, b::dropAmt, 48.0f);
            setParam (proc, b::dropTime, 5.0f);
            {
                const double f0 = 440.0 * std::exp2 ((96.0 - 69.0) / 12.0);
                const double db = aliasForNote (proc, 96, f0, 0.6);
                if (! std::isnan (db) && db > worst)
                {
                    worst = db;
                    where = "drop-96 morph " + juce::String (morph, 1);
                }
            }
            setParam (proc, b::dropAmt, 0.0f);
        }

        std::cout << "[alias]   " << familyNames[fam] << "  worst " << juce::String (worst, 1)
                  << " dB at " << where << "  (limit -60)\n";
        check (worst < -60.0, juce::String ("alias floor ") + familyNames[fam]
                                  + " " + juce::String (worst, 1) + " dB at " + where);
    }
}

//==============================================================================
// 2. LEGATO HAMMERING

static void configureLegatoPatch (FogbankProcessor& proc, int trigMode)
{
    proc.presets.applyPreset ("bass", 0);
    setParam (proc, "host_engine", 1.0f);
    zeroMacros (proc);
    allFxOff (proc);
    setParam (proc, b::subLevel, 1.0f);
    setParam (proc, b::subDrive, 0.0f);
    setParam (proc, b::topLevel, 0.4f);
    setParam (proc, b::clickLevel, 0.0f);
    setParam (proc, b::dropAmt, 0.0f);
    setParam (proc, b::trigMode, (float) trigMode);
    setParam (proc, b::outGain, -6.0f);
}

static float maxDelta (const std::vector<float>& x, int from, int to)
{
    float d = 0.0f;
    for (int i = juce::jmax (1, from); i < juce::jmin ((int) x.size(), to); ++i)
        d = juce::jmax (d, std::abs (x[(size_t) i] - x[(size_t) i - 1]));
    return d;
}

static void benchLegatoHammering()
{
    for (const int trig : { 0, 1 })
    {
        const char* modeName = trig == 0 ? "Retrig" : "Legato";
        FogbankProcessor proc;
        configureLegatoPatch (proc, trig);

        // Baseline: single held note at the top of the tested range.
        proc.prepareToPlay (kFs, kBlock);
        std::vector<float> l, r;
        {
            std::vector<Event> ev {
                { 0, juce::MidiMessage::noteOn (1, 48, (juce::uint8) 100) },
                { (int) (2.0 * kFs), juce::MidiMessage::noteOff (1, 48) } };
            check (renderAudio (proc, (int) (2.6 * kFs), std::move (ev), l, r),
                   juce::String ("legato baseline non-finite (") + modeName + ")");
        }
        const float base = juce::jmax (maxDelta (l, 0, (int) (2.0 * kFs)),
                                       maxDelta (r, 0, (int) (2.0 * kFs)));

        // 30-note overlapping storm, deterministic script.
        proc.prepareToPlay (kFs, kBlock);
        std::vector<Event> ev;
        uint32_t rng = 0xfeedbee5u;
        auto rnd = [&rng] (int lo, int hi)
        {
            rng = rng * 1664525u + 1013904223u;
            return lo + (int) ((rng >> 8) % (uint32_t) (hi - lo + 1));
        };
        int t = 0, lastOff = 0;
        for (int i = 0; i < 30; ++i)
        {
            const int note = 36 + rnd (0, 12);
            const int off = t + (int) (rnd (40, 120) * 0.001 * kFs);
            ev.push_back ({ t, juce::MidiMessage::noteOn (1, note, (juce::uint8) rnd (60, 127)) });
            ev.push_back ({ off, juce::MidiMessage::noteOff (1, note) });
            lastOff = juce::jmax (lastOff, off);
            t += (int) (rnd (30, 90) * 0.001 * kFs);
        }
        l.clear();
        r.clear();
        const int total = lastOff + (int) (1.0 * kFs);
        check (renderAudio (proc, total, std::move (ev), l, r),
               juce::String ("legato hammering non-finite (") + modeName + ")");
        const float storm = juce::jmax (maxDelta (l, 0, total), maxDelta (r, 0, total));

        const float ratio = storm / juce::jmax (base, 1.0e-9f);
        std::cout << "[legato]  " << modeName << ": held-note max delta " << juce::String (base, 5)
                  << ", storm max delta " << juce::String (storm, 5)
                  << " -> ratio " << juce::String (ratio, 2) << "  (limit 6)\n";
        check (ratio <= 6.0f, juce::String ("legato hammering discontinuity (") + modeName
                                  + ") ratio " + juce::String (ratio, 2));
    }
}

//==============================================================================
// 3. SUB NULL

struct BiqLp
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void design (float freqHz, float q, float fsHz)
    {
        const float k = std::tan (3.14159265f * freqHz / fsHz);
        const float k2 = k * k;
        const float norm = 1.0f / (1.0f + k / q + k2);
        b0 = k2 * norm;
        b1 = 2.0f * k2 * norm;
        b2 = k2 * norm;
        a1 = 2.0f * (k2 - 1.0f) * norm;
        a2 = (1.0f - k / q + k2) * norm;
    }
    float process (float x)
    {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
};

static void benchSubNull()
{
    // ---- A: sub-only must be perfectly mono (L == R, bit-identical), both
    // with the rumble comb off and slammed to 100 % (the comb is mono and
    // lives inside the sub lane — it must never decorrelate).
    for (const float rumblePct : { 0.0f, 100.0f })
    {
        FogbankProcessor proc;
        proc.presets.applyPreset ("bass", 0);
        setParam (proc, "host_engine", 1.0f);
        zeroMacros (proc);
        allFxOff (proc);
        setParam (proc, b::subLevel, 1.0f);
        setParam (proc, b::topLevel, 0.0f);
        setParam (proc, b::clickLevel, 0.0f);
        setParam (proc, b::dropAmt, 0.0f);
        setParam (proc, b::rumble, rumblePct);
        proc.prepareToPlay (kFs, kBlock);

        std::vector<float> l, r;
        std::vector<Event> ev {
            { 0, juce::MidiMessage::noteOn (1, 36, (juce::uint8) 100) },
            { (int) (1.5 * kFs), juce::MidiMessage::noteOff (1, 36) } };
        check (renderAudio (proc, (int) (2.0 * kFs), std::move (ev), l, r),
               "sub null render non-finite (rumble " + juce::String (rumblePct, 0) + ")");

        const bool identical = std::memcmp (l.data(), r.data(), l.size() * sizeof (float)) == 0;
        float peak = 0.0f;
        for (float v : l)
            peak = juce::jmax (peak, std::abs (v));
        std::cout << "[subnull] sub-only (rumble " << juce::String (rumblePct, 0)
                  << " %): L==R bit-identical: " << (identical ? "yes" : "NO")
                  << ", peak " << juce::String (peak, 3) << "\n";
        check (identical, "sub-only render is not bit-identical L/R (rumble "
                              + juce::String (rumblePct, 0) + ")");
        check (peak > 1.0e-3f, "sub-only render is silent (rumble "
                                   + juce::String (rumblePct, 0) + ")");
    }

    // ---- B: wide driven top: side energy below 250 Hz < -50 dB rel mid -----
    {
        FogbankProcessor proc;
        proc.presets.applyPreset ("bass", 0);
        setParam (proc, "host_engine", 1.0f);
        zeroMacros (proc);
        allFxOff (proc);
        setParam (proc, b::subLevel, 1.0f);
        setParam (proc, b::topLevel, 0.45f);
        setParam (proc, b::clickLevel, 0.0f);
        setParam (proc, b::dropAmt, 0.0f);
        setParam (proc, b::split, 250.0f);       // crossover at the measured band edge
        setParam (proc, b::topCoarse, 4.0f);     // +24 st: top content well above 250 Hz
        setParam (proc, b::uniCount, 4.0f);      // 5 voices
        setParam (proc, b::uniDetune, 25.0f);
        setParam (proc, b::uniSpread, 100.0f);
        setParam (proc, b::width, 100.0f);
        setParam (proc, b::driveDb, 18.0f);      // nonlinearity regenerates lows;
        setParam (proc, b::driveMode, 0.0f);     // the re-HP must remove them
        proc.prepareToPlay (kFs, kBlock);

        std::vector<float> l, r;
        std::vector<Event> ev {
            { 0, juce::MidiMessage::noteOn (1, 48, (juce::uint8) 100) },
            { (int) (2.5 * kFs), juce::MidiMessage::noteOff (1, 48) } };
        check (renderAudio (proc, (int) (2.5 * kFs), std::move (ev), l, r),
               "sub null (wide top) render non-finite");

        // 4th-order Butterworth LP at 250 Hz on mid and side — reported for
        // reference. NOT asserted: legitimate stereo content one octave above
        // the band edge (the +24 st top at 523 Hz) passes this filter's own
        // skirt at only -25 dB, so even a perfect crossover reads ~-40 dB
        // here; the instrument cannot resolve the -50 dB it should assert.
        BiqLp midLp[2], sideLp[2];
        for (auto* st : { midLp, sideLp })
        {
            st[0].design (250.0f, 0.5412f, (float) kFs);
            st[1].design (250.0f, 1.3066f, (float) kFs);
        }
        double midE = 0.0, sideE = 0.0;
        const int from = (int) (0.5 * kFs);
        for (int i = 0; i < (int) l.size(); ++i)
        {
            const float mid = 0.5f * (l[(size_t) i] + r[(size_t) i]);
            const float side = 0.5f * (l[(size_t) i] - r[(size_t) i]);
            const float m = midLp[1].process (midLp[0].process (mid));
            const float s = sideLp[1].process (sideLp[0].process (side));
            if (i >= from)
            {
                midE += (double) m * m;
                sideE += (double) s * s;
            }
        }
        const double lpRatioDb = 10.0 * std::log10 (sideE / juce::jmax (midE, 1.0e-30) + 1.0e-30);

        // Asserted metric: brickwall band energy below 250 Hz via FFT (same
        // quantity, adequate stopband isolation). Threshold unchanged: -50 dB.
        static juce::dsp::FFT fft (kFftOrder);
        auto bandDb = [&] (bool sideSignal)
        {
            std::vector<float> data ((size_t) 2 * kFftSize, 0.0f);
            for (int i = 0; i < kFftSize; ++i)
            {
                const double n = (double) i / (double) (kFftSize - 1);
                const double w = 0.35875
                               - 0.48829 * std::cos (2.0 * juce::MathConstants<double>::pi * n)
                               + 0.14128 * std::cos (4.0 * juce::MathConstants<double>::pi * n)
                               - 0.01168 * std::cos (6.0 * juce::MathConstants<double>::pi * n);
                const float a = l[(size_t) (from + i)], c = r[(size_t) (from + i)];
                data[(size_t) i] = 0.5f * (sideSignal ? a - c : a + c) * (float) w;
            }
            fft.performFrequencyOnlyForwardTransform (data.data());
            const int hiBin = (int) (250.0 * kFftSize / kFs);
            double e = 0.0;
            for (int bin = 1; bin < hiBin; ++bin)
                e += (double) data[(size_t) bin] * data[(size_t) bin];
            return e;
        };
        const double sideBand = bandDb (true), midBand = bandDb (false);
        const double fftRatioDb = 10.0 * std::log10 (sideBand / juce::jmax (midBand, 1.0e-30) + 1.0e-30);

        std::cout << "[subnull] wide driven top: side/mid below 250 Hz = "
                  << juce::String (fftRatioDb, 1) << " dB (FFT band, asserted; limit -50); "
                  << juce::String (lpRatioDb, 1) << " dB via the 4th-order LP instrument (reference)\n";
        check (fftRatioDb < -50.0, "side energy below 250 Hz " + juce::String (fftRatioDb, 1) + " dB");
    }
}

//==============================================================================
// 4. ONE-SHOT LFO (fog engine)

static double hopRmsVariation (const std::vector<float>& x, int from, int to)
{
    constexpr int hop = 2048;
    double mn = 1.0e30, mx = 0.0, sum = 0.0;
    int count = 0;
    for (int start = from; start + hop <= to; start += hop)
    {
        double e = 0.0;
        for (int i = 0; i < hop; ++i)
            e += (double) x[(size_t) (start + i)] * x[(size_t) (start + i)];
        const double rms = std::sqrt (e / hop);
        mn = juce::jmin (mn, rms);
        mx = juce::jmax (mx, rms);
        sum += rms;
        ++count;
    }
    const double mean = sum / juce::jmax (1, count);
    return mean > 1.0e-9 ? (mx - mn) / mean : 0.0;
}

static double renderOneShotCase (int lfoMode)
{
    FogbankProcessor proc;
    proc.presets.applyPreset ("fog", 1);        // Init (Pure Sine)
    setParam (proc, "host_engine", 0.0f);
    setParam (proc, id::oscAWave, 2.0f);        // saw, so cutoff moves loudness
    setParam (proc, id::fltCutoff, 600.0f);
    setParam (proc, id::vibDepth, 0.0f);
    setParam (proc, "fog_lfo1_mode", (float) lfoMode);
    setParam (proc, "fog_lfo1_sync", 0.0f);
    setParam (proc, "fog_lfo1_rate", 2.0f);     // one 0.5 s cycle
    setParam (proc, id::lfo1Cutoff, 100.0f);
    proc.prepareToPlay (kFs, kBlock);

    std::vector<float> l, r;
    std::vector<Event> ev {
        { 0, juce::MidiMessage::noteOn (1, 48, (juce::uint8) 100) },
        { (int) (2.5 * kFs), juce::MidiMessage::noteOff (1, 48) } };
    if (! renderAudio (proc, (int) (2.5 * kFs), std::move (ev), l, r))
        return -1.0;                            // sentinel: non-finite
    // Evaluate well after the single 0.5 s cycle and the amp decay have
    // settled; any residual periodic swing here means the LFO wrapped.
    return hopRmsVariation (l, (int) (1.0 * kFs), (int) (2.4 * kFs));
}

static void benchOneShotLfo()
{
    const double holdVar = renderOneShotCase (2);   // One-Shot
    const double freeVar = renderOneShotCase (0);   // Free (control)

    std::cout << "[oneshot] hold variation " << juce::String (holdVar * 100.0, 2)
              << " %, free-mode control variation " << juce::String (freeVar * 100.0, 2)
              << " %  (limits: hold < 10 %, control > 3x hold)\n";
    check (holdVar >= 0.0 && freeVar >= 0.0, "one-shot render non-finite");
    check (holdVar < 0.10, "one-shot LFO did not hold its end value (variation "
                               + juce::String (holdVar * 100.0, 2) + " %)");
    check (freeVar > 3.0 * holdVar, "one-shot detector control failed (free-mode variation "
                                        + juce::String (freeVar * 100.0, 2) + " % not > 3x hold)");
}

//==============================================================================
int main()
{
    juce::ScopedJuceInitialiser_GUI juceInit;

    benchAliasSweep();
    benchLegatoHammering();
    benchSubNull();
    benchOneShotLfo();

    std::cout << (failures == 0 ? "ALL BENCH CASES PASSED"
                                : "BENCH FAILURES: " + std::to_string (failures)) << "\n";
    return failures == 0 ? 0 : 1;
}
