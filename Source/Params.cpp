#include "Params.h"
#include "Shared/LfoShaper/LfoParams.h"

namespace fog
{
using APF = juce::AudioParameterFloat;
using APC = juce::AudioParameterChoice;
using Attr = juce::AudioParameterFloatAttributes;

static juce::NormalisableRange<float> logRange (float lo, float hi, float mid)
{
    juce::NormalisableRange<float> r (lo, hi);
    r.setSkewForCentre (mid);
    return r;
}

//==============================================================================
// Human-readable value text — shown in knob popups and in the host's
// automation lanes (Live displays these strings directly).

static Attr fmt (juce::String (*f) (float))
{
    return Attr().withStringFromValueFunction ([f] (float v, int) { return f (v); });
}

static juce::String msText (float v)
{
    return v < 1000.0f ? juce::String ((int) std::round (v)) + " ms"
                       : juce::String (v / 1000.0f, 2) + " s";
}
static juce::String hzText (float v)
{
    return v < 1000.0f ? juce::String (v, v < 10.0f ? 2 : 0) + " Hz"
                       : juce::String (v / 1000.0f, 2) + " kHz";
}
static juce::String pctText (float v)   { return juce::String ((int) std::round (v)) + " %"; }        // 0..100
static juce::String pct01Text (float v) { return juce::String ((int) std::round (v * 100.0f)) + " %"; } // 0..1
static juce::String dbText (float v)    { return (v > 0 ? "+" : "") + juce::String (v, 1) + " dB"; }
static juce::String dbInfText (float v) { return v <= -59.95f ? juce::String ("-inf dB") : dbText (v); }
static juce::String centsText (float v) { return (v > 0 ? "+" : "") + juce::String (v, 1) + " ct"; }
static juce::String semisText (float v) { return (v > 0 ? "+" : "") + juce::String (v, 1) + " st"; }

static juce::String waveText (float v)
{
    static const char* names[] = { "Sine", "Triangle", "Saw", "Pulse" };
    const int seg = juce::jlimit (0, 2, (int) v);
    const float frac = v - (float) seg;
    if (frac < 0.03f) return names[seg];
    if (frac > 0.97f) return names[seg + 1];
    return juce::String (names[seg]) + " > " + names[seg + 1] + "  " + juce::String ((int) std::round (frac * 100)) + " %";
}

static juce::StringArray ratioStrings (const float* vals, size_t n)
{
    juce::StringArray s;
    for (size_t i = 0; i < n; ++i)
        s.add (juce::String (vals[i], vals[i] == (int) vals[i] ? 0 : 2));
    return s;
}

void addParameters (juce::AudioProcessorValueTreeState::ParameterLayout& layout)
{
    auto oscRatioNames  = ratioStrings (oscRatios.data(),  oscRatios.size());
    auto combRatioNames = ratioStrings (combRatios.data(), combRatios.size());

    auto add = [&] (auto param) { layout.add (std::move (param)); };
    auto pid = [] (const char* s) { return juce::ParameterID (s, 1); };

    struct BankDef { const char *wave, *ratio, *fine, *level, *label; float dWave; int dRatio; float dFine, dLevel; };
    const BankDef banks[] = {
        { id::oscAWave, id::oscARatio, id::oscAFine, id::oscALevel, "Osc A", 2.0f, 3, 4.0f, 0.80f },
        { id::oscBWave, id::oscBRatio, id::oscBFine, id::oscBLevel, "Osc B", 1.7f, 3, -6.0f, 0.70f },
        { id::oscCWave, id::oscCRatio, id::oscCFine, id::oscCLevel, "Osc C", 0.0f, 1, 0.0f, 0.55f },
    };
    for (auto& b : banks)
    {
        add (std::make_unique<APF> (pid (b.wave),  juce::String (b.label) + " Wave",
                                    juce::NormalisableRange<float> (0.0f, 3.0f), b.dWave, fmt (waveText)));
        add (std::make_unique<APC> (pid (b.ratio), juce::String (b.label) + " Ratio", oscRatioNames, b.dRatio));
        add (std::make_unique<APF> (pid (b.fine),  juce::String (b.label) + " Fine",
                                    juce::NormalisableRange<float> (-50.0f, 50.0f), b.dFine, fmt (centsText)));
        auto lvlRange = juce::NormalisableRange<float> (0.0f, 1.0f); lvlRange.skew = 0.5f;
        add (std::make_unique<APF> (pid (b.level), juce::String (b.label) + " Level", lvlRange, b.dLevel, fmt (pct01Text)));
    }
    {
        auto lvlRange = juce::NormalisableRange<float> (0.0f, 1.0f); lvlRange.skew = 0.5f;
        add (std::make_unique<APF> (pid (id::noiseLevel), "Noise", lvlRange, 0.0f, fmt (pct01Text)));
    }

    add (std::make_unique<APC> (pid (id::uniCount), "Unison", juce::StringArray { "1", "3", "5", "7" }, 2));
    add (std::make_unique<APF> (pid (id::uniDetune), "Detune", juce::NormalisableRange<float> (0.0f, 50.0f), 18.0f, fmt (centsText)));
    add (std::make_unique<APF> (pid (id::uniSpread), "Spread", juce::NormalisableRange<float> (0.0f, 100.0f), 70.0f, fmt (pctText)));
    add (std::make_unique<APF> (pid (id::glideTime), "Glide", logRange (0.0f, 2000.0f, 200.0f), 0.0f, fmt (msText)));

    add (std::make_unique<APC> (pid (id::comb1Ratio), "Comb 1 Ratio", combRatioNames, 3));
    add (std::make_unique<APF> (pid (id::comb1Fb), "Comb 1 Feedback", juce::NormalisableRange<float> (-100.0f, 100.0f), 55.0f, fmt (pctText)));
    add (std::make_unique<APC> (pid (id::comb2Ratio), "Comb 2 Ratio", combRatioNames, 5));
    add (std::make_unique<APF> (pid (id::comb2Fb), "Comb 2 Feedback", juce::NormalisableRange<float> (-100.0f, 100.0f), 40.0f, fmt (pctText)));
    add (std::make_unique<APF> (pid (id::combDamp), "Comb Damping", logRange (500.0f, 18000.0f, 3000.0f), 6000.0f, fmt (hzText)));
    add (std::make_unique<APF> (pid (id::combTrack), "Comb Keytrack", juce::NormalisableRange<float> (0.0f, 100.0f), 100.0f, fmt (pctText)));
    add (std::make_unique<APF> (pid (id::combMix), "Comb Mix", juce::NormalisableRange<float> (0.0f, 100.0f), 30.0f, fmt (pctText)));
    add (std::make_unique<APC> (pid (id::combRoute), "Comb Routing", juce::StringArray { "Parallel", "Series" }, 0));

    add (std::make_unique<APF> (pid (id::fltCutoff), "Cutoff", logRange (20.0f, 20000.0f, 1000.0f), 2800.0f, fmt (hzText)));
    add (std::make_unique<APF> (pid (id::fltReso), "Resonance", juce::NormalisableRange<float> (0.0f, 100.0f), 15.0f, fmt (pctText)));
    add (std::make_unique<APF> (pid (id::fltTrack), "Filter Keytrack", juce::NormalisableRange<float> (0.0f, 100.0f), 50.0f, fmt (pctText)));
    add (std::make_unique<APF> (pid (id::fltEnv), "Filter Env Amt", juce::NormalisableRange<float> (-100.0f, 100.0f), 25.0f, fmt (pctText)));

    struct EnvDef { const char* pid_; const char* name; float lo, hi, mid, def; };
    const EnvDef envs[] = {
        { id::ampA, "Amp Attack",  1.0f, 20000.0f, 300.0f, 350.0f },
        { id::ampD, "Amp Decay",   1.0f, 20000.0f, 300.0f, 800.0f },
        { id::ampR, "Amp Release", 5.0f, 20000.0f, 800.0f, 2500.0f },
        { id::modA, "Mod Attack",  1.0f, 20000.0f, 300.0f, 900.0f },
        { id::modD, "Mod Decay",   1.0f, 20000.0f, 300.0f, 1500.0f },
        { id::modR, "Mod Release", 5.0f, 20000.0f, 800.0f, 2500.0f },
    };
    for (auto& e : envs)
        add (std::make_unique<APF> (pid (e.pid_), e.name, logRange (e.lo, e.hi, e.mid), e.def, fmt (msText)));
    add (std::make_unique<APF> (pid (id::ampS), "Amp Sustain", juce::NormalisableRange<float> (0.0f, 1.0f), 0.8f, fmt (pct01Text)));
    add (std::make_unique<APF> (pid (id::modS), "Mod Sustain", juce::NormalisableRange<float> (0.0f, 1.0f), 0.4f, fmt (pct01Text)));
    add (std::make_unique<APF> (pid (id::penvAmt), "Pitch Env Amt", juce::NormalisableRange<float> (-24.0f, 24.0f), 0.0f, fmt (semisText)));
    add (std::make_unique<APF> (pid (id::penvTime), "Pitch Env Time", logRange (10.0f, 5000.0f, 500.0f), 600.0f, fmt (msText)));

    add (std::make_unique<APF> (pid (id::driftRate), "Drift Rate", logRange (0.05f, 2.0f, 0.3f), 0.25f, fmt (hzText)));
    add (std::make_unique<APF> (pid (id::driftDepth), "Drift Depth", juce::NormalisableRange<float> (0.0f, 25.0f), 5.0f, fmt (centsText)));
    add (std::make_unique<APF> (pid (id::vibRate), "Vibrato Rate", logRange (0.1f, 8.0f, 4.0f), 4.5f, fmt (hzText)));
    add (std::make_unique<APF> (pid (id::vibDepth), "Vibrato Depth", juce::NormalisableRange<float> (0.0f, 50.0f), 0.0f, fmt (centsText)));

    // Audible-taper skews (owner feel pass): most of the knob travel lives in
    // the musically useful region. NB: skew changes remap normalized values —
    // acceptable pre-release, no shipped automation exists.
    {
        juce::NormalisableRange<float> driveRange (0.0f, 24.0f);
        driveRange.setSkewForCentre (8.0f);
        add (std::make_unique<APF> (pid (id::fxDrive), "Saturation", driveRange, 4.0f, fmt (dbText)));
    }
    add (std::make_unique<APF> (pid (id::choRate), "Chorus Rate", logRange (0.05f, 2.0f, 0.5f), 0.4f, fmt (hzText)));
    add (std::make_unique<APF> (pid (id::choDepth), "Chorus Depth", juce::NormalisableRange<float> (0.0f, 100.0f), 45.0f, fmt (pctText)));
    add (std::make_unique<APF> (pid (id::choMix), "Chorus Mix", juce::NormalisableRange<float> (0.0f, 100.0f), 30.0f, fmt (pctText)));
    add (std::make_unique<APF> (pid (id::fxWidth), "Width", juce::NormalisableRange<float> (0.0f, 150.0f), 100.0f, fmt (pctText)));
    add (std::make_unique<APF> (pid (id::revSize), "Reverb Size", juce::NormalisableRange<float> (0.0f, 100.0f), 65.0f, fmt (pctText)));
    add (std::make_unique<APF> (pid (id::revDamp), "Reverb Damp", juce::NormalisableRange<float> (0.0f, 100.0f), 50.0f, fmt (pctText)));
    add (std::make_unique<APF> (pid (id::revMix), "Reverb Mix", juce::NormalisableRange<float> (0.0f, 100.0f), 25.0f, fmt (pctText)));
    {
        juce::NormalisableRange<float> outRange (-60.0f, 12.0f);
        outRange.setSkewForCentre (-9.0f);   // audio taper; bottom = "-inf dB"
        add (std::make_unique<APF> (pid (id::outGain), "Output", outRange, -6.0f, fmt (dbInfText)));
    }

    const std::pair<const char*, float> macros[] = {
        { id::macHollow, 0.15f }, { id::macBloom, 0.2f }, { id::macSpread, 0.3f },
        { id::macDrift, 0.2f },   { id::macAir, 0.1f },   { id::macSag, 0.0f },
    };
    const char* macroNames[] = { "HOLLOW", "BLOOM", "SPREAD", "DRIFT", "AIR", "SAG" };
    for (int i = 0; i < 6; ++i)
        add (std::make_unique<APF> (pid (macros[i].first), macroNames[i],
                                    juce::NormalisableRange<float> (0.0f, 1.0f), macros[i].second, fmt (pct01Text)));

    add (std::make_unique<APC> (pid (id::poly), "Voices", juce::StringArray { "4", "8", "12", "16" }, 2));

    // LFO slots + depth params (inert until the shaper platform lands).
    lfo::addSlotParams (layout, "fog_lfo1");
    lfo::addSlotParams (layout, "fog_lfo2");
    lfo::addDepthParam (layout, id::lfo1Cutoff,   "LFO1 > Cutoff");
    lfo::addDepthParam (layout, id::lfo1CombMix,  "LFO1 > Comb Mix");
    lfo::addDepthParam (layout, id::lfo1CombDamp, "LFO1 > Comb Damp");
    lfo::addDepthParam (layout, id::lfo1Wave,     "LFO1 > Wave");
    lfo::addDepthParam (layout, id::lfo1Drift,    "LFO1 > Drift");
    lfo::addDepthParam (layout, id::lfo2Cutoff,   "LFO2 > Cutoff");
    lfo::addDepthParam (layout, id::lfo2CombMix,  "LFO2 > Comb Mix");
    lfo::addDepthParam (layout, id::lfo2CombDamp, "LFO2 > Comb Damp");
    lfo::addDepthParam (layout, id::lfo2Wave,     "LFO2 > Wave");
    lfo::addDepthParam (layout, id::lfo2Drift,    "LFO2 > Drift");
}

//==============================================================================
struct ParamReader::Ptrs
{
    std::atomic<float> *oscAWave, *oscARatio, *oscAFine, *oscALevel,
                       *oscBWave, *oscBRatio, *oscBFine, *oscBLevel,
                       *oscCWave, *oscCRatio, *oscCFine, *oscCLevel,
                       *noiseLevel,
                       *uniCount, *uniDetune, *uniSpread, *glideTime,
                       *comb1Ratio, *comb1Fb, *comb2Ratio, *comb2Fb,
                       *combDamp, *combTrack, *combMix, *combRoute,
                       *fltCutoff, *fltReso, *fltTrack, *fltEnv,
                       *ampA, *ampD, *ampS, *ampR, *modA, *modD, *modS, *modR,
                       *penvAmt, *penvTime,
                       *driftRate, *driftDepth, *vibRate, *vibDepth,
                       *fxDrive, *choRate, *choDepth, *choMix, *fxWidth,
                       *revSize, *revDamp, *revMix, *outGain,
                       *macHollow, *macBloom, *macSpread, *macDrift, *macAir, *macSag,
                       *poly;
};

std::atomic<float>* ParamReader::p (const char* paramId) const
{
    auto* raw = apvts.getRawParameterValue (paramId);
    jassert (raw != nullptr);
    return raw;
}

ParamReader::ParamReader (juce::AudioProcessorValueTreeState& state) : apvts (state)
{
    ptrs = std::make_unique<Ptrs>();
    auto& q = *ptrs;
    q.oscAWave = p (id::oscAWave); q.oscARatio = p (id::oscARatio); q.oscAFine = p (id::oscAFine); q.oscALevel = p (id::oscALevel);
    q.oscBWave = p (id::oscBWave); q.oscBRatio = p (id::oscBRatio); q.oscBFine = p (id::oscBFine); q.oscBLevel = p (id::oscBLevel);
    q.oscCWave = p (id::oscCWave); q.oscCRatio = p (id::oscCRatio); q.oscCFine = p (id::oscCFine); q.oscCLevel = p (id::oscCLevel);
    q.noiseLevel = p (id::noiseLevel);
    q.uniCount = p (id::uniCount); q.uniDetune = p (id::uniDetune); q.uniSpread = p (id::uniSpread); q.glideTime = p (id::glideTime);
    q.comb1Ratio = p (id::comb1Ratio); q.comb1Fb = p (id::comb1Fb); q.comb2Ratio = p (id::comb2Ratio); q.comb2Fb = p (id::comb2Fb);
    q.combDamp = p (id::combDamp); q.combTrack = p (id::combTrack); q.combMix = p (id::combMix); q.combRoute = p (id::combRoute);
    q.fltCutoff = p (id::fltCutoff); q.fltReso = p (id::fltReso); q.fltTrack = p (id::fltTrack); q.fltEnv = p (id::fltEnv);
    q.ampA = p (id::ampA); q.ampD = p (id::ampD); q.ampS = p (id::ampS); q.ampR = p (id::ampR);
    q.modA = p (id::modA); q.modD = p (id::modD); q.modS = p (id::modS); q.modR = p (id::modR);
    q.penvAmt = p (id::penvAmt); q.penvTime = p (id::penvTime);
    q.driftRate = p (id::driftRate); q.driftDepth = p (id::driftDepth);
    q.vibRate = p (id::vibRate); q.vibDepth = p (id::vibDepth);
    q.fxDrive = p (id::fxDrive); q.choRate = p (id::choRate); q.choDepth = p (id::choDepth); q.choMix = p (id::choMix);
    q.fxWidth = p (id::fxWidth); q.revSize = p (id::revSize); q.revDamp = p (id::revDamp); q.revMix = p (id::revMix);
    q.outGain = p (id::outGain);
    q.macHollow = p (id::macHollow); q.macBloom = p (id::macBloom); q.macSpread = p (id::macSpread);
    q.macDrift = p (id::macDrift); q.macAir = p (id::macAir); q.macSag = p (id::macSag);
    q.poly = p (id::poly);
}

ParamReader::~ParamReader() = default;

static float lerp (float a, float b, float t) { return a + (b - a) * t; }

void ParamReader::buildSnapshot (ParamSnapshot& out) const
{
    const auto& q = *ptrs;
    const float hollow = q.macHollow->load(), bloom = q.macBloom->load(), spread = q.macSpread->load(),
                drift = q.macDrift->load(),  air = q.macAir->load(),     sag = q.macSag->load();

    auto bank = [] (std::atomic<float>* w, std::atomic<float>* r, std::atomic<float>* f, std::atomic<float>* l)
    {
        ParamSnapshot::Bank b;
        b.wave  = w->load();
        b.ratio = oscRatios[(size_t) juce::jlimit (0, (int) oscRatios.size() - 1, (int) std::lround (r->load()))];
        b.fine  = f->load();
        b.level = l->load();
        return b;
    };
    out.bankA = bank (q.oscAWave, q.oscARatio, q.oscAFine, q.oscALevel);
    out.bankB = bank (q.oscBWave, q.oscBRatio, q.oscBFine, q.oscBLevel);
    out.bankC = bank (q.oscCWave, q.oscCRatio, q.oscCFine, q.oscCLevel);

    // AIR adds breath noise on top of the base noise level.
    out.noiseLevel = juce::jlimit (0.0f, 1.0f, q.noiseLevel->load() + 0.18f * air);

    out.uniCount = unisonCounts[(size_t) juce::jlimit (0, 3, (int) std::lround (q.uniCount->load()))];
    // SPREAD widens toward (base+30ct, 100%) — lerp-to-target composition.
    out.uniDetuneCents = lerp (q.uniDetune->load(), juce::jmin (50.0f, q.uniDetune->load() + 30.0f), spread);
    out.uniSpread      = lerp (q.uniSpread->load() * 0.01f, 1.0f, spread);
    out.glideSeconds   = q.glideTime->load() * 0.001f;

    out.comb1Ratio = combRatios[(size_t) juce::jlimit (0, (int) combRatios.size() - 1, (int) std::lround (q.comb1Ratio->load()))];
    out.comb2Ratio = combRatios[(size_t) juce::jlimit (0, (int) combRatios.size() - 1, (int) std::lround (q.comb2Ratio->load()))];
    // HOLLOW pulls both feedbacks toward -0.85 (through zero — the comb handles
    // polarity crossfading), raises mix toward 75%, darkens damping.
    out.comb1Fb = lerp (q.comb1Fb->load() * 0.0098f, -0.85f, hollow);
    out.comb2Fb = lerp (q.comb2Fb->load() * 0.0098f, -0.85f, hollow);
    out.combMix = lerp (q.combMix->load() * 0.01f, juce::jmax (q.combMix->load() * 0.01f, 0.75f), hollow);
    // Damping: HOLLOW closes toward 1.5 kHz, AIR opens toward 18 kHz. Combine as
    // summed log-frequency offsets so the order is deterministic.
    {
        const float base = q.combDamp->load();
        float logHz = std::log (base)
                    + hollow * (std::log (juce::jmin (base, 1500.0f)) - std::log (base))
                    + air    * (std::log (18000.0f) - std::log (base)) * 0.5f;
        out.combDampHz = juce::jlimit (500.0f, 18000.0f, std::exp (logHz));
    }
    out.combTrack  = q.combTrack->load() * 0.01f;
    out.combSeries = q.combRoute->load() >= 0.5f;

    // AIR opens the filter up to +0.7 octaves.
    out.fltCutoffHz = juce::jlimit (20.0f, 20000.0f, q.fltCutoff->load() * std::exp2 (0.7f * air));
    out.fltQ        = 0.5f + (q.fltReso->load() * 0.01f) * 7.5f;
    out.fltTrack    = q.fltTrack->load() * 0.01f;
    out.fltEnvOct   = (q.fltEnv->load() * 0.01f) * 5.0f;

    // BLOOM scales envelope times multiplicatively (log-space lerp).
    const float aScale = std::exp (bloom * std::log (40.0f));
    const float rScale = std::exp (bloom * std::log (6.0f));
    const float mScale = std::exp (bloom * std::log (20.0f));
    out.ampA = juce::jmin (20.0f, q.ampA->load() * 0.001f * aScale);
    out.ampD = q.ampD->load() * 0.001f;
    out.ampS = q.ampS->load();
    out.ampR = juce::jmin (20.0f, q.ampR->load() * 0.001f * rScale);
    out.modA = juce::jmin (20.0f, q.modA->load() * 0.001f * mScale);
    out.modD = q.modD->load() * 0.001f;
    out.modS = q.modS->load();
    out.modR = q.modR->load() * 0.001f;

    // SAG pulls the pitch envelope toward -4 st / 700 ms.
    out.penvSemis   = lerp (q.penvAmt->load(), -4.0f, sag);
    out.penvSeconds = lerp (q.penvTime->load() * 0.001f, 0.7f, sag);

    // DRIFT deepens and slightly speeds the wander.
    out.driftRateHz     = q.driftRate->load() + 0.3f * drift;
    out.driftDepthCents = juce::jmin (25.0f, q.driftDepth->load() + 15.0f * drift);
    out.vibRateHz       = q.vibRate->load();
    out.vibDepthCents   = q.vibDepth->load();

    out.driveDb  = q.fxDrive->load();
    out.choRateHz = q.choRate->load();
    out.choDepth  = q.choDepth->load() * 0.01f;
    out.choMix    = lerp (q.choMix->load() * 0.01f, juce::jmin (1.0f, q.choMix->load() * 0.01f + 0.35f), spread);
    out.width     = q.fxWidth->load() * 0.01f;
    out.revSize   = q.revSize->load() * 0.01f;
    out.revDamp   = q.revDamp->load() * 0.01f;
    out.revMix    = juce::jmin (1.0f, q.revMix->load() * 0.01f + 0.15f * air);
    out.outGainDb = q.outGain->load();

    out.polyLimit = polyChoices[(size_t) juce::jlimit (0, 3, (int) std::lround (q.poly->load()))];
}

} // namespace fog
