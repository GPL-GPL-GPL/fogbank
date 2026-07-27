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
            const juce::String& name, bool isMacro)
{
    if (isMacro)
    {
        slider.getProperties().set ("macro", true);
        label.getProperties().set ("macroLabel", true);
    }
    slider.setPopupDisplayEnabled (true, true, nullptr);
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

Choice::Choice (juce::AudioProcessorValueTreeState& apvts, const char* paramId, const juce::String& name)
{
    // ComboBoxAttachment maps parameter indices onto existing items — it does
    // NOT populate the box. Fill it from the parameter's choice list first.
    if (auto* choiceParam = dynamic_cast<juce::AudioParameterChoice*> (apvts.getParameter (paramId)))
        box.addItemList (choiceParam->choices, 1);
    else
        jassertfalse;   // Choice widgets are only for AudioParameterChoice params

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

    auto& s = proc.apvts;
    addChoice (poly, id::poly, "Voices");

    addKnob (macHollow, id::macHollow, "HOLLOW", true);
    addKnob (macBloom,  id::macBloom,  "BLOOM",  true);
    addKnob (macSpread, id::macSpread, "SPREAD", true);
    addKnob (macDrift,  id::macDrift,  "DRIFT",  true);
    addKnob (macAir,    id::macAir,    "AIR",    true);
    addKnob (macSag,    id::macSag,    "SAG",    true);

    addKnob (aWave, id::oscAWave, "Wave");   addKnob (aFine, id::oscAFine, "Fine");
    addKnob (aLevel, id::oscALevel, "Level"); addChoice (aRatio, id::oscARatio, "Ratio");
    addKnob (bWave, id::oscBWave, "Wave");   addKnob (bFine, id::oscBFine, "Fine");
    addKnob (bLevel, id::oscBLevel, "Level"); addChoice (bRatio, id::oscBRatio, "Ratio");
    addKnob (cWave, id::oscCWave, "Wave");   addKnob (cFine, id::oscCFine, "Fine");
    addKnob (cLevel, id::oscCLevel, "Level"); addChoice (cRatio, id::oscCRatio, "Ratio");
    addKnob (noise, id::noiseLevel, "Noise");

    addChoice (uniCount, id::uniCount, "Voices");
    addKnob (uniDetune, id::uniDetune, "Detune");
    addKnob (uniSpread, id::uniSpread, "Spread");
    addKnob (glide, id::glideTime, "Glide");

    addKnob (comb1Fb, id::comb1Fb, "Fb 1");   addKnob (comb2Fb, id::comb2Fb, "Fb 2");
    addKnob (combDamp, id::combDamp, "Damp"); addKnob (combTrack, id::combTrack, "Track");
    addKnob (combMix, id::combMix, "Mix");
    addChoice (comb1Ratio, id::comb1Ratio, "Ratio 1");
    addChoice (comb2Ratio, id::comb2Ratio, "Ratio 2");
    addChoice (combRoute, id::combRoute, "Route");

    addKnob (cutoff, id::fltCutoff, "Cutoff"); addKnob (reso, id::fltReso, "Reso");
    addKnob (fltTrack, id::fltTrack, "Track"); addKnob (fltEnv, id::fltEnv, "Env");

    addKnob (ampA, id::ampA, "A"); addKnob (ampD, id::ampD, "D");
    addKnob (ampS, id::ampS, "S"); addKnob (ampR, id::ampR, "R");
    addKnob (modA, id::modA, "A"); addKnob (modD, id::modD, "D");
    addKnob (modS, id::modS, "S"); addKnob (modR, id::modR, "R");
    addKnob (penvAmt, id::penvAmt, "Sag"); addKnob (penvTime, id::penvTime, "Time");

    addKnob (driftRate, id::driftRate, "Rate"); addKnob (driftDepth, id::driftDepth, "Depth");
    addKnob (vibRate, id::vibRate, "Rate");     addKnob (vibDepth, id::vibDepth, "Depth");

    addKnob (drive, id::fxDrive, "Drive");
    addKnob (choRate, id::choRate, "Rate"); addKnob (choDepth, id::choDepth, "Depth");
    addKnob (choMix, id::choMix, "Mix");    addKnob (width, id::fxWidth, "Width");
    addKnob (revSize, id::revSize, "Size"); addKnob (revDamp, id::revDamp, "Damp");
    addKnob (revMix, id::revMix, "Verb");   addKnob (outGain, id::outGain, "Out");

    juce::ignoreUnused (s);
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
                             const juce::String& name, bool macro)
{
    slot = std::make_unique<Knob> (proc.apvts, paramId, name, macro);
    content.addAndMakeVisible (*slot);
}

void FogbankEditor::addChoice (std::unique_ptr<Choice>& slot, const char* paramId, const juce::String& name)
{
    slot = std::make_unique<Choice> (proc.apvts, paramId, name);
    content.addAndMakeVisible (*slot);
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
    sections.push_back ({ { 12, 398, 300, 210 }, "COMB  \xe2\x80\x94  THE SIGNATURE" });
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
        for (int i = 0; i < 4; ++i)
        {
            amp[i]->setBounds (494 + i * 54, 420, 52, 62);
            mod[i]->setBounds (494 + i * 54, 484, 52, 62);
        }
        penvAmt->setBounds (521, 546, 52, 60);
        penvTime->setBounds (629, 546, 52, 60);
    }

    sections.push_back ({ { 720, 398, 120, 210 }, "MOTION" });
    driftRate->setBounds (726, 424, 52, 62);
    driftDepth->setBounds (782, 424, 52, 62);
    vibRate->setBounds (726, 502, 52, 62);
    vibDepth->setBounds (782, 502, 52, 62);

    sections.push_back ({ { 848, 398, 140, 210 }, "FX" });
    {
        Knob* ks[] = { drive.get(), choRate.get(), choDepth.get(),
                       choMix.get(), width.get(), revSize.get(),
                       revDamp.get(), revMix.get(), outGain.get() };
        for (int i = 0; i < 9; ++i)
            ks[i]->setBounds (852 + (i % 3) * 44, 420 + (i / 3) * 62, 44, 62);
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
