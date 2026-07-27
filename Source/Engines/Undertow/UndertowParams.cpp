#include "UndertowParams.h"
#include "../../Shared/ParamFormat.h"
#include "../../Shared/LfoShaper/LfoParams.h"

namespace bass
{
using APF = juce::AudioParameterFloat;
using APC = juce::AudioParameterChoice;

void addParameters (juce::AudioProcessorValueTreeState::ParameterLayout& layout)
{
    auto add = [&] (auto p) { layout.add (std::move (p)); };
    auto pid = [] (const char* s) { return juce::ParameterID (s, 2); };
    using namespace pf;

    auto lvl = [] { juce::NormalisableRange<float> r (0.0f, 1.0f); r.skew = 0.5f; return r; };

    // ---- SUB ----
    add (std::make_unique<APF> (pid (id::subLevel), "Sub Level", lvl(), 0.85f, fmt (pct01Text)));
    add (std::make_unique<APF> (pid (id::subHarm), "Sub Harmonics", juce::NormalisableRange<float> (0.0f, 100.0f), 15.0f, fmt (pctText)));
    // Audible tapers (owner feel pass): skew centres put most knob travel in
    // the useful region. NB: skew changes remap normalized values — accepted
    // pre-release, no shipped automation exists.
    {
        juce::NormalisableRange<float> r (0.0f, 24.0f);
        r.setSkewForCentre (8.0f);
        add (std::make_unique<APF> (pid (id::subDrive), "Sub Drive", r, 3.0f, fmt (dbText)));
    }
    add (std::make_unique<APF> (pid (id::subA), "Sub Attack", logRange (1.0f, 500.0f, 20.0f), 4.0f, fmt (msText)));
    add (std::make_unique<APF> (pid (id::subD), "Sub Decay", logRange (10.0f, 20000.0f, 400.0f), 800.0f, fmt (msText)));
    add (std::make_unique<APF> (pid (id::subS), "Sub Sustain", juce::NormalisableRange<float> (0.0f, 1.0f), 0.85f, fmt (pct01Text)));
    add (std::make_unique<APF> (pid (id::subR), "Sub Release", logRange (5.0f, 5000.0f, 200.0f), 120.0f, fmt (msText)));

    // ---- SPLIT / CLICK ----
    add (std::make_unique<APF> (pid (id::split), "Split Freq", logRange (60.0f, 250.0f, 120.0f), 110.0f, fmt (hzText)));
    add (std::make_unique<APF> (pid (id::clickLevel), "Click", lvl(), 0.25f, fmt (pct01Text)));
    add (std::make_unique<APF> (pid (id::clickTone), "Click Tone", logRange (400.0f, 8000.0f, 2000.0f), 2000.0f, fmt (hzText)));
    add (std::make_unique<APF> (pid (id::clickDecay), "Click Decay", juce::NormalisableRange<float> (2.0f, 40.0f), 9.0f, fmt (msText)));

    // ---- TOP OSC ----
    add (std::make_unique<APC> (pid (id::topTable), "Table",
                                juce::StringArray { "Glass", "Talk", "Reese", "Fold" }, 2));
    add (std::make_unique<APF> (pid (id::topMorph), "Morph", juce::NormalisableRange<float> (0.0f, 1.0f), 0.30f, fmt (pct01Text)));
    add (std::make_unique<APF> (pid (id::topLevel), "Top Level", lvl(), 0.45f, fmt (pct01Text)));
    add (std::make_unique<APC> (pid (id::topCoarse), "Top Octave",
                                juce::StringArray { "0", "+7", "+12", "+19", "+24" }, 2));
    add (std::make_unique<APF> (pid (id::topFine), "Top Fine", juce::NormalisableRange<float> (-50.0f, 50.0f), 0.0f, fmt (centsText)));
    add (std::make_unique<APC> (pid (id::uniCount), "Unison",
                                juce::StringArray { "1", "2", "3", "4", "5" }, 2));
    add (std::make_unique<APF> (pid (id::uniDetune), "Detune", juce::NormalisableRange<float> (0.0f, 50.0f), 12.0f, fmt (centsText)));
    add (std::make_unique<APF> (pid (id::uniSpread), "Spread", juce::NormalisableRange<float> (0.0f, 100.0f), 60.0f, fmt (pctText)));

    // ---- TOP FILTER ----
    add (std::make_unique<APF> (pid (id::fltCutoff), "Cutoff", logRange (100.0f, 18000.0f, 1200.0f), 2200.0f, fmt (hzText)));
    add (std::make_unique<APF> (pid (id::fltReso), "Resonance", juce::NormalisableRange<float> (0.0f, 100.0f), 12.0f, fmt (pctText)));
    add (std::make_unique<APF> (pid (id::fltEnv), "Filter Env", juce::NormalisableRange<float> (-100.0f, 100.0f), 35.0f, fmt (pctText)));
    add (std::make_unique<APF> (pid (id::fltTrack), "Keytrack", juce::NormalisableRange<float> (0.0f, 100.0f), 40.0f, fmt (pctText)));

    // ---- ENVELOPES ----
    add (std::make_unique<APF> (pid (id::ampA), "Amp Attack", logRange (1.0f, 5000.0f, 100.0f), 2.0f, fmt (msText)));
    add (std::make_unique<APF> (pid (id::ampD), "Amp Decay", logRange (10.0f, 20000.0f, 400.0f), 600.0f, fmt (msText)));
    add (std::make_unique<APF> (pid (id::ampS), "Amp Sustain", juce::NormalisableRange<float> (0.0f, 1.0f), 0.70f, fmt (pct01Text)));
    add (std::make_unique<APF> (pid (id::ampR), "Amp Release", logRange (5.0f, 10000.0f, 300.0f), 180.0f, fmt (msText)));
    add (std::make_unique<APF> (pid (id::modA), "Mod Attack", logRange (1.0f, 5000.0f, 100.0f), 1.0f, fmt (msText)));
    add (std::make_unique<APF> (pid (id::modD), "Mod Decay", logRange (10.0f, 10000.0f, 350.0f), 350.0f, fmt (msText)));
    add (std::make_unique<APF> (pid (id::modMorph), "Mod>Morph", juce::NormalisableRange<float> (-100.0f, 100.0f), 20.0f, fmt (pctText)));

    // ---- PITCH ----
    add (std::make_unique<APF> (pid (id::dropAmt), "Drop", juce::NormalisableRange<float> (0.0f, 48.0f), 0.0f, fmt (semisText)));
    add (std::make_unique<APF> (pid (id::dropTime), "Drop Time", logRange (5.0f, 800.0f, 80.0f), 60.0f, fmt (msText)));
    add (std::make_unique<APF> (pid (id::glide), "Glide", logRange (0.0f, 2000.0f, 150.0f), 40.0f, fmt (msText)));
    add (std::make_unique<APC> (pid (id::trigMode), "Trigger", juce::StringArray { "Retrig", "Legato" }, 1));

    // ---- LFO DEPTHS ----
    lfo::addDepthParam (layout, id::lfo1Morph,  "LFO1 > Morph");
    lfo::addDepthParam (layout, id::lfo1Cutoff, "LFO1 > Cutoff");
    lfo::addDepthParam (layout, id::lfo1Pitch,  "LFO1 > Pitch");
    lfo::addDepthParam (layout, id::lfo2Drive,  "LFO2 > Drive");
    lfo::addDepthParam (layout, id::lfo2Width,  "LFO2 > Width");
    lfo::addDepthParam (layout, id::lfo2Sub,    "LFO2 > Sub Duck");

    // ---- FX ----
    {
        juce::NormalisableRange<float> r (0.0f, 36.0f);
        r.setSkewForCentre (12.0f);
        add (std::make_unique<APF> (pid (id::driveDb), "Crunch", r, 6.0f, fmt (dbText)));
    }
    add (std::make_unique<APC> (pid (id::driveMode), "Character", juce::StringArray { "Soft", "Clip", "Fold" }, 0));
    add (std::make_unique<APF> (pid (id::choAmt), "Ensemble", juce::NormalisableRange<float> (0.0f, 100.0f), 15.0f, fmt (pctText)));
    add (std::make_unique<APC> (pid (id::dlyTime), "Delay Time",
                                juce::StringArray { "1/32", "1/16", "1/16.", "1/8", "1/8.", "1/4" }, 3));
    add (std::make_unique<APF> (pid (id::dlyFb), "Delay Feedback", juce::NormalisableRange<float> (0.0f, 90.0f), 35.0f, fmt (pctText)));
    add (std::make_unique<APF> (pid (id::dlyMix), "Delay Mix", juce::NormalisableRange<float> (0.0f, 100.0f), 0.0f, fmt (pctText)));
    add (std::make_unique<APF> (pid (id::revMix), "Reverb Mix", juce::NormalisableRange<float> (0.0f, 100.0f), 6.0f, fmt (pctText)));
    add (std::make_unique<APF> (pid (id::revSize), "Reverb Size", juce::NormalisableRange<float> (0.0f, 100.0f), 30.0f, fmt (pctText)));
    add (std::make_unique<APF> (pid (id::airShelf), "Air Shelf", juce::NormalisableRange<float> (0.0f, 12.0f), 2.5f, fmt (dbText)));
    add (std::make_unique<APF> (pid (id::airNoise), "Air Noise", juce::NormalisableRange<float> (0.0f, 100.0f), 8.0f, fmt (pctText)));
    add (std::make_unique<APF> (pid (id::width), "Width", juce::NormalisableRange<float> (0.0f, 150.0f), 100.0f, fmt (pctText)));
    {
        juce::NormalisableRange<float> r (-60.0f, 12.0f);
        r.setSkewForCentre (-9.0f);   // audio taper; bottom reads "-inf dB"
        add (std::make_unique<APF> (pid (id::outGain), "Output", r, -3.0f, fmt (dbInfText)));
    }

    // ---- MACROS ----
    struct M { const char* pid_; const char* name; float def; };
    const M macros[] = {
        { id::macWeight, "WEIGHT", 0.35f }, { id::macMorph, "MORPH", 0.25f },
        { id::macCrunch, "CRUNCH", 0.20f }, { id::macAir, "AIR", 0.15f },
        { id::macSpace, "SPACE", 0.10f },   { id::macSlide, "SLIDE", 0.00f },
    };
    for (auto& m : macros)
        add (std::make_unique<APF> (pid (m.pid_), m.name,
                                    juce::NormalisableRange<float> (0.0f, 1.0f), m.def, fmt (pct01Text)));

    // ---- LFO slots ----
    lfo::addSlotParams (layout, "bass_lfo1");
    lfo::addSlotParams (layout, "bass_lfo2");

    // ---- post-freeze additions (owner feel pass) ----------------------------
    // Appended at the END only: the frozen manifest's existing order is never
    // disturbed.
    lfo::addDepthParam (layout, id::lfo2Air, "LFO2 > Air");
    add (std::make_unique<APF> (pid (id::rumble), "Rumble",
                                juce::NormalisableRange<float> (0.0f, 100.0f), 12.0f, fmt (pctText)));
}

} // namespace bass
