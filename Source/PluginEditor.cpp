#include "PluginEditor.h"
#include "Params.h"

namespace fog
{
static constexpr int designW = 1000, designH = 620;

void PanelCanvas::paint (juce::Graphics& g)
{
    if (sections == nullptr)
        return;
    for (auto& s : *sections)
    {
        const auto r = s.bounds.toFloat();
        g.setColour (colours::panel);
        g.fillRoundedRectangle (r, 8.0f);
        g.setColour (colours::panelLine);
        g.drawRoundedRectangle (r.reduced (0.5f), 8.0f, 1.0f);
        if (s.title.isNotEmpty())
        {
            g.setColour (colours::textDim);
            g.setFont (juce::Font (juce::FontOptions (11.0f, juce::Font::bold)));
            g.drawText (s.title, s.bounds.getX() + 12, s.bounds.getY() + 6,
                        s.bounds.getWidth() - 24, 14, juce::Justification::left);
        }
    }
}

//==============================================================================
Knob::Knob (juce::AudioProcessorValueTreeState& apvts, const char* paramId,
            const juce::String& name, const juce::String& tooltip, bool isMacro)
{
    if (isMacro)
    {
        slider.getProperties().set ("macro", true);
        label.getProperties().set ("macroLabel", true);
    }
    slider.setPopupDisplayEnabled (true, true, nullptr);
    slider.setTooltip (tooltip);
    addAndMakeVisible (slider);

    label.setText (name, juce::dontSendNotification);
    label.setJustificationType (juce::Justification::centred);
    label.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (label);

    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, paramId, slider);
}

void Knob::resized()
{
    auto r = getLocalBounds();
    label.setBounds (r.removeFromBottom (16));
    slider.setBounds (r);
}

Choice::Choice (juce::AudioProcessorValueTreeState& apvts, const char* paramId,
                const juce::String& name, const juce::String& tooltip)
{
    // ComboBoxAttachment maps parameter indices onto existing items — it does
    // NOT populate the box. Fill it from the parameter's choice list first.
    if (auto* choiceParam = dynamic_cast<juce::AudioParameterChoice*> (apvts.getParameter (paramId)))
        box.addItemList (choiceParam->choices, 1);
    else
        jassertfalse;   // Choice widgets are only for AudioParameterChoice params

    box.setTooltip (tooltip);
    addAndMakeVisible (box);
    label.setText (name, juce::dontSendNotification);
    label.setJustificationType (juce::Justification::centred);
    label.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (label);
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (apvts, paramId, box);
}

void Choice::resized()
{
    auto r = getLocalBounds();
    label.setBounds (r.removeFromBottom (16));
    box.setBounds (r.reduced (2, r.getHeight() > 40 ? (r.getHeight() - 26) / 2 : 0));
}

//==============================================================================
FogbankEditor::FogbankEditor (FogbankProcessor& p)
    : AudioProcessorEditor (p), proc (p), visualizer (p)
{
    setLookAndFeel (&lnf);
    content.setLookAndFeel (&lnf);

    addAndMakeVisible (content);
    content.addAndMakeVisible (visualizer);
    visualizer.setBounds (0, 0, designW, designH);
    panels.sections = &sections;
    panels.setInterceptsMouseClicks (false, false);
    content.addAndMakeVisible (panels);
    panels.setBounds (0, 0, designW, designH);

    title.setText ("F O G B A N K", juce::dontSendNotification);
    title.setFont (juce::Font (juce::FontOptions (22.0f, juce::Font::bold)));
    title.setColour (juce::Label::textColourId, colours::accent);
    content.addAndMakeVisible (title);

    presetBox.addItemList (proc.presets.getNames(), 1);
    presetBox.setSelectedId (proc.presets.getCurrentIndex() + 1, juce::dontSendNotification);
    presetBox.setTextWhenNothingSelected ("Presets");
    presetBox.onChange = [this] {
        const int idx = presetBox.getSelectedId() - 1;
        if (idx >= 0) selectPreset (idx);
    };
    content.addAndMakeVisible (presetBox);

    prevBtn.onClick = [this] { selectPreset (juce::jmax (0, proc.presets.getCurrentIndex() - 1)); };
    nextBtn.onClick = [this] { selectPreset (juce::jmin ((int) proc.presets.getNames().size() - 1,
                                                         proc.presets.getCurrentIndex() + 1)); };
    saveBtn.onClick = [this] {
        chooser = std::make_unique<juce::FileChooser> ("Save preset", juce::File(), "*.fogbank");
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& fc) {
                                  if (fc.getResult() != juce::File())
                                      proc.presets.saveToFile (fc.getResult().withFileExtension ("fogbank"));
                              });
    };
    loadBtn.onClick = [this] {
        chooser = std::make_unique<juce::FileChooser> ("Load preset", juce::File(), "*.fogbank");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& fc) {
                                  if (fc.getResult().existsAsFile())
                                      proc.presets.loadFromFile (fc.getResult());
                              });
    };
    for (auto* b : { &prevBtn, &nextBtn, &saveBtn, &loadBtn })
        content.addAndMakeVisible (*b);

    addChoice (poly, id::poly, "Voices",
        "Maximum simultaneous notes. When exceeded, the quietest already-released voice is stolen first.");

    addKnob (macHollow, id::macHollow, "HOLLOW",
        "The foghorn knob. Raises comb mix, pulls both comb feedbacks toward strong NEGATIVE "
        "(hollow odd-harmonic 'closed pipe' resonance) and darkens the damping. "
        "Left = subtle shimmer, right = harbor foghorn body.", true);
    addKnob (macBloom, id::macBloom, "BLOOM",
        "Stretches the envelopes: attack up to 40x longer, release up to 6x. "
        "Left = stab, right = slow-swelling pad. Multiplies whatever the ENVELOPES section is set to.", true);
    addKnob (macSpread, id::macSpread, "SPREAD",
        "Widens everything: more unison detune, full stereo spread, extra chorus. Mono-ish to huge.", true);
    addKnob (macDrift, id::macDrift, "DRIFT",
        "Slow random pitch wander, independent per voice — like aging analog oscillators. "
        "Also moves the filter subtly. This is the 'alive' knob.", true);
    addKnob (macAir, id::macAir, "AIR",
        "Breath and light: blends in noise (the combs tune it to the note), opens the comb damping "
        "and the filter, adds a little reverb. Dark to airy.", true);
    addKnob (macSag, id::macSag, "SAG",
        "Horn scoop: each note starts up to 4 semitones flat and rises into pitch (~700 ms) — "
        "the way a big horn 'speaks'. Combs scoop with it, so the whole resonant body moves.", true);

    const juce::String waveTip =
        "Waveform morph: Sine > Triangle > Saw > Pulse, crossfading between neighbours. "
        "Sine = pure, Triangle = soft & hollow, Saw = bright & full (pads), Pulse = buzzy & woody.";
    const juce::String ratioTip =
        "Pitch ratio vs the played note, Operator-style. 1 = as played, 2 = octave up, 0.5 = octave "
        "down, 1.5 = a fifth up. Mix ratios across banks to build chord-like or organ-like spectra.";
    const juce::String fineTip =
        "Fine detune in cents (100 ct = 1 semitone). A few cents between banks = natural thickness; "
        "more = audible beating/chorus.";
    const juce::String levelTip = "Bank volume into the voice mix.";

    addKnob (aWave, id::oscAWave, "Wave", waveTip);   addKnob (aFine, id::oscAFine, "Fine", fineTip);
    addKnob (aLevel, id::oscALevel, "Level", levelTip); addChoice (aRatio, id::oscARatio, "Ratio", ratioTip);
    addKnob (bWave, id::oscBWave, "Wave", waveTip);   addKnob (bFine, id::oscBFine, "Fine", fineTip);
    addKnob (bLevel, id::oscBLevel, "Level", levelTip); addChoice (bRatio, id::oscBRatio, "Ratio", ratioTip);
    addKnob (cWave, id::oscCWave, "Wave", waveTip + " Osc C is the sub anchor: always a single centred voice, no unison smear.");
    addKnob (cFine, id::oscCFine, "Fine", fineTip);
    addKnob (cLevel, id::oscCLevel, "Level", levelTip); addChoice (cRatio, id::oscCRatio, "Ratio", ratioTip);
    addKnob (noise, id::noiseLevel, "Noise",
        "White noise (highpassed at 80 Hz) fed through the combs, which tune it into pitched breath. "
        "Air for pads, attack chuff for horns.");

    addChoice (uniCount, id::uniCount, "Voices",
        "Detuned copies per oscillator (banks A & B only). More copies = denser and wider. 1 = clean single voice.");
    addKnob (uniDetune, id::uniDetune, "Detune",
        "Maximum detune across the unison copies, in cents. The heart of 'lush'. Small = gentle "
        "shimmer, large = seasick chorus.");
    addKnob (uniSpread, id::uniSpread, "Spread",
        "Stereo placement of the unison copies. 0% = all centre (mono), 100% = spread hard left-to-right.");
    addKnob (glide, id::glideTime, "Glide",
        "Portamento: each note slides from the previous note's pitch over this time. "
        "The combs slide too — very vocal on foghorn patches. 0 = off.");

    const juce::String fbTip =
        "Comb feedback. POSITIVE: rings at the note's full harmonic series — strings/organ sheen. "
        "NEGATIVE: rings at odd harmonics only — the hollow 'closed pipe' tone, i.e. THE FOGHORN. "
        "Further from zero = stronger, longer ring.";
    addKnob (comb1Fb, id::comb1Fb, "Fb 1", fbTip);
    addKnob (comb2Fb, id::comb2Fb, "Fb 2", fbTip);
    addKnob (combDamp, id::combDamp, "Damp",
        "Lowpass inside the comb's feedback loop: high harmonics die faster each pass. "
        "Low = dark, woody, thumpy (foghorn ~1.2 kHz). High = bright metallic ring.");
    addKnob (combTrack, id::combTrack, "Track",
        "Keyboard tracking of the comb tuning. 100% = the resonance follows every note. "
        "0% = fixed formant around 220 Hz x ratio — the same colour on every key, choir/vowel-like.");
    addKnob (combMix, id::combMix, "Mix",
        "Dry/wet balance of the whole comb section — how much of the signature you hear.");
    addChoice (comb1Ratio, id::comb1Ratio, "Ratio 1",
        "Comb 1 tuning vs the note: 1 = at pitch, 1.5 = a fifth up, 0.5 = an octave down. "
        "Two combs at different ratios = a chord of resonances.");
    addChoice (comb2Ratio, id::comb2Ratio, "Ratio 2",
        "Comb 2 tuning vs the note. Try 1 + 1.5 (root + fifth) for horns, 1 + 2 for octave shine.");
    addChoice (combRoute, id::combRoute, "Route",
        "Parallel: two independent resonators, summed — open, airy. "
        "Series: comb 1 feeds comb 2 — stronger, formant-like, more vowel (feedback is auto-derated for stability).");

    addKnob (cutoff, id::fltCutoff, "Cutoff",
        "Lowpass filter cutoff — everything above rolls off. The master brightness control, after the combs.");
    addKnob (reso, id::fltReso, "Reso",
        "Resonant peak at the cutoff. Deliberately modest — in this synth the COMBS are the real resonators.");
    addKnob (fltTrack, id::fltTrack, "Track",
        "Cutoff follows the keyboard so high notes stay open and low notes stay warm.");
    addKnob (fltEnv, id::fltEnv, "Env",
        "How much the MOD envelope (middle row of ENVELOPES) sweeps the cutoff — up to ±5 octaves. "
        "Positive = brightens then settles: the classic brass swell.");

    addKnob (ampA, id::ampA, "A", "Attack: fade-in time of each note. 5-40 ms = stab, 0.5-4 s = pad swell.");
    addKnob (ampD, id::ampD, "D", "Decay: time to fall from the attack peak to the sustain level.");
    addKnob (ampS, id::ampS, "S", "Sustain: the held level while the key is down.");
    addKnob (ampR, id::ampR, "R",
        "Release: fade-out after the key is lifted — up to 20 s. Comb rings decay naturally on top of it.");
    addKnob (modA, id::modA, "A", "Filter-sweep envelope attack (this row shapes the cutoff via FILTER > Env).");
    addKnob (modD, id::modD, "D", "Filter-sweep envelope decay.");
    addKnob (modS, id::modS, "S", "Filter-sweep envelope sustain level.");
    addKnob (modR, id::modR, "R", "Filter-sweep envelope release.");
    addKnob (penvAmt, id::penvAmt, "Amt",
        "Pitch offset each note STARTS from, in semitones. Negative = starts flat and scoops up into "
        "pitch like a horn. The SAG macro drives this same control.");
    addKnob (penvTime, id::penvTime, "Time", "How long the pitch scoop takes to settle on true pitch.");

    addKnob (driftRate, id::driftRate, "Rate", "Speed of the random per-voice pitch wander.");
    addKnob (driftDepth, id::driftDepth, "Depth",
        "Depth of the wander in cents. Every voice drifts on its own path — instant vintage-analog looseness.");
    addKnob (vibRate, id::vibRate, "Rate", "Vibrato speed (one shared LFO, fades in over 300 ms per note).");
    addKnob (vibDepth, id::vibDepth, "Depth", "Vibrato depth in cents. Your mod wheel adds up to 25 ct on top.");

    addKnob (drive, id::fxDrive, "Drive",
        "Tanh saturation (2x oversampled) on the summed voices, before the chorus. "
        "Low = glue and warmth, high = growl. Loudness is auto-compensated.");
    addKnob (width, id::fxWidth, "Width",
        "Mid/side stereo width. 0% = mono, 100% = natural, 150% = extra wide (check mono compatibility).");
    addKnob (outGain, id::outGain, "Out",
        "Master output level. A soft limiter with a +6 dBFS ceiling sits at the very end as a safety net.");
    addKnob (choRate, id::choRate, "Rate", "Ensemble chorus LFO speed. Slow = tape-like sway, fast = shimmer.");
    addKnob (choDepth, id::choDepth, "Depth", "How far the three chorus taps modulate (up to 8 ms).");
    addKnob (choMix, id::choMix, "Mix",
        "Ensemble amount — the Solina 'string machine' halo. SPREAD adds to this too.");
    addKnob (revSize, id::revSize, "Size", "Reverb room size. Big + dark = the harbor at night.");
    addKnob (revDamp, id::revDamp, "Damp", "Reverb high-frequency damping — higher = darker, more distant tail.");
    addKnob (revMix, id::revMix, "Mix", "Reverb wet amount (true linear mix, unity gain at 0%).");

    layout();

    setResizable (true, true);
    getConstrainer()->setFixedAspectRatio ((double) designW / designH);
    setResizeLimits (700, (int) (700.0 * designH / designW), 2000, (int) (2000.0 * designH / designW));
    setSize (designW, designH);
}

FogbankEditor::~FogbankEditor()
{
    content.setLookAndFeel (nullptr);
    setLookAndFeel (nullptr);
}

void FogbankEditor::selectPreset (int index)
{
    proc.presets.applyPreset (index);
    presetBox.setSelectedId (index + 1, juce::dontSendNotification);
}

void FogbankEditor::addKnob (std::unique_ptr<Knob>& slot, const char* paramId,
                             const juce::String& name, const juce::String& tooltip, bool macro)
{
    slot = std::make_unique<Knob> (proc.apvts, paramId, name, tooltip, macro);
    content.addAndMakeVisible (*slot);
}

void FogbankEditor::addChoice (std::unique_ptr<Choice>& slot, const char* paramId,
                               const juce::String& name, const juce::String& tooltip)
{
    slot = std::make_unique<Choice> (proc.apvts, paramId, name, tooltip);
    content.addAndMakeVisible (*slot);
}

void FogbankEditor::addCaption (const juce::String& text, int x, int y, int w)
{
    auto label = std::make_unique<juce::Label>();
    label->setText (text, juce::dontSendNotification);
    label->setJustificationType (juce::Justification::centredLeft);
    label->setColour (juce::Label::textColourId, colours::textDim);
    label->setFont (juce::Font (juce::FontOptions (10.0f, juce::Font::bold)));
    label->setInterceptsMouseClicks (false, false);
    label->setBounds (x, y, w, 12);
    content.addAndMakeVisible (*label);
    captions.push_back (std::move (label));
}

void FogbankEditor::layout()
{
    sections.clear();

    // ---- header ----
    title.setBounds (20, 8, 240, 36);
    presetBox.setBounds (300, 12, 210, 28);
    prevBtn.setBounds (514, 12, 28, 28);
    nextBtn.setBounds (544, 12, 28, 28);
    saveBtn.setBounds (580, 12, 52, 28);
    loadBtn.setBounds (636, 12, 52, 28);
    poly->setBounds (896, 4, 92, 44);

    // ---- macro hero row ----
    sections.push_back ({ { 12, 52, 976, 140 }, "" });
    {
        const int cell = 976 / 6;
        const char* dummy = nullptr; juce::ignoreUnused (dummy);
        Knob* macros[] = { macHollow.get(), macBloom.get(), macSpread.get(),
                           macDrift.get(), macAir.get(), macSag.get() };
        for (int i = 0; i < 6; ++i)
            macros[i]->setBounds (12 + i * cell + (cell - 118) / 2, 58, 118, 128);
    }

    // ---- row 2: oscillators + unison ----
    auto oscSection = [&] (int x, const juce::String& name, Knob* w, Knob* f, Knob* l, Choice* r)
    {
        sections.push_back ({ { x, 200, 228, 190 }, name });
        w->setBounds (x + 8,   224, 68, 84);
        f->setBounds (x + 80,  224, 68, 84);
        l->setBounds (x + 152, 224, 68, 84);
        r->setBounds (x + 24, 318, 180, 60);
    };
    oscSection (12,  "OSC A", aWave.get(), aFine.get(), aLevel.get(), aRatio.get());
    oscSection (248, "OSC B", bWave.get(), bFine.get(), bLevel.get(), bRatio.get());
    oscSection (484, "OSC C  +  NOISE", cWave.get(), cFine.get(), cLevel.get(), cRatio.get());
    noise->setBounds (484 + 152, 318, 68, 68);
    cRatio->setBounds (484 + 16, 318, 130, 60);

    sections.push_back ({ { 720, 200, 268, 190 }, "UNISON" });
    uniCount->setBounds (732, 226, 84, 58);
    uniDetune->setBounds (824, 224, 72, 84);
    uniSpread->setBounds (900, 224, 72, 84);
    glide->setBounds (824, 306, 72, 80);

    // ---- row 3 ----
    sections.push_back ({ { 12, 398, 300, 210 }, juce::String::fromUTF8 ("COMB \xe2\x80\x94 THE SIGNATURE") });
    {
        Knob* ks[] = { comb1Fb.get(), comb2Fb.get(), combDamp.get(), combTrack.get(), combMix.get() };
        for (int i = 0; i < 5; ++i)
            ks[i]->setBounds (16 + i * 58, 424, 56, 78);
        comb1Ratio->setBounds (24, 520, 84, 58);
        comb2Ratio->setBounds (112, 520, 84, 58);
        combRoute->setBounds (200, 520, 92, 58);
    }

    sections.push_back ({ { 320, 398, 160, 210 }, "FILTER" });
    cutoff->setBounds (328, 424, 70, 82);
    reso->setBounds (402, 424, 70, 82);
    fltTrack->setBounds (328, 514, 70, 82);
    fltEnv->setBounds (402, 514, 70, 82);

    sections.push_back ({ { 488, 398, 224, 210 }, "ENVELOPES" });
    {
        Knob* amp[] = { ampA.get(), ampD.get(), ampS.get(), ampR.get() };
        Knob* mod[] = { modA.get(), modD.get(), modS.get(), modR.get() };
        addCaption ("AMP", 494, 444, 24);
        addCaption ("MOD", 494, 508, 24);
        addCaption ("PITCH", 494, 570, 34);
        for (int i = 0; i < 4; ++i)
        {
            amp[i]->setBounds (518 + i * 48, 420, 48, 62);
            mod[i]->setBounds (518 + i * 48, 484, 48, 62);
        }
        penvAmt->setBounds (542, 546, 52, 60);
        penvTime->setBounds (622, 546, 52, 60);
    }

    sections.push_back ({ { 720, 398, 120, 210 }, "MOTION" });
    addCaption ("DRIFT", 728, 414, 60);
    driftRate->setBounds (726, 428, 52, 60);
    driftDepth->setBounds (782, 428, 52, 60);
    addCaption ("VIBRATO", 728, 500, 60);
    vibRate->setBounds (726, 514, 52, 60);
    vibDepth->setBounds (782, 514, 52, 60);

    sections.push_back ({ { 848, 398, 140, 210 }, "FX" });
    {
        // Row 1: bus controls. Row 2: chorus. Row 3: reverb.
        Knob* row1[] = { drive.get(), width.get(), outGain.get() };
        Knob* row2[] = { choRate.get(), choDepth.get(), choMix.get() };
        Knob* row3[] = { revSize.get(), revDamp.get(), revMix.get() };
        for (int i = 0; i < 3; ++i)
        {
            row1[i]->setBounds (852 + i * 44, 414, 44, 56);
            row2[i]->setBounds (852 + i * 44, 486, 44, 56);
            row3[i]->setBounds (852 + i * 44, 552, 44, 56);
        }
        addCaption ("CHORUS", 856, 474, 60);
        addCaption ("REVERB", 856, 540, 60);
    }
}

void FogbankEditor::paint (juce::Graphics&) {}

void FogbankEditor::resized()
{
    const float scale = (float) getWidth() / (float) designW;
    content.setTransform (juce::AffineTransform::scale (scale));
    content.setBounds (0, 0, designW, designH);
}

} // namespace fog
