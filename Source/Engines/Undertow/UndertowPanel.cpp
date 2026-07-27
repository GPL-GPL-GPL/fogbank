#include "UndertowPanel.h"
#include "UndertowParams.h"
#include "../../GUI/FogLookAndFeel.h"
#include "../../Shared/LfoShaper/LfoEditorComponent.h"

namespace bass
{
static constexpr int designW = 1000, designH = 620;
static const juce::Colour tealAccent { 0xff6fe3c0 };

// Modal-style overlay hosting the large drawable editor + its slot controls
// and the three depth knobs. Click outside the card to dismiss. Undertow's
// LFO slots live in shape-store slots 2 and 3.
class UndertowLfoOverlay : public juce::Component
{
public:
    UndertowLfoOverlay (fog::FogbankProcessor& p, int localSlot, std::function<void()> onCloseFn)
        : proc (p), onClose (std::move (onCloseFn))
    {
        const int globalSlot = 2 + localSlot;
        const juce::String prefix = localSlot == 0 ? "bass_lfo1" : "bass_lfo2";

        title.setText ((localSlot == 0 ? "LFO 1  \xc2\xb7  motion" : "LFO 2  \xc2\xb7  space & dynamics"),
                       juce::dontSendNotification);
        title.setColour (juce::Label::textColourId, tealAccent);
        title.setFont (juce::Font (juce::FontOptions (15.0f, juce::Font::bold)));
        addAndMakeVisible (title);

        editor = std::make_unique<lfo::LfoEditorComponent> (
            proc.lfoStore, globalSlot, proc.undertow().player (localSlot), tealAccent);
        addAndMakeVisible (*editor);

        rate = std::make_unique<fog::Knob> (proc.apvts, (prefix + "_rate").toRawUTF8(), "Rate",
            "LFO speed in Hz (Free mode). In Sync mode the Division applies instead.", false);
        addAndMakeVisible (*rate);
        sync = std::make_unique<fog::Choice> (proc.apvts, (prefix + "_sync").toRawUTF8(), "Sync",
            "Free = Hz rate. Sync = locked to the host tempo via the Division.");
        addAndMakeVisible (*sync);
        div = std::make_unique<fog::Choice> (proc.apvts, (prefix + "_div").toRawUTF8(), "Division",
            "Tempo division per LFO cycle (dotted = ., triplet = T).");
        addAndMakeVisible (*div);
        mode = std::make_unique<fog::Choice> (proc.apvts, (prefix + "_mode").toRawUTF8(), "Mode",
            "Free = runs continuously. Retrig = restarts on fresh notes. One-Shot = plays once per "
            "fresh note and holds its end value — a drawable envelope.");
        addAndMakeVisible (*mode);

        struct D { const char* paramId; const char* name; const char* tip; };
        const D dests1[] = {
            { id::lfo1Morph, "Morph", "Sweeps the wavetable morph position (up to \xc2\xb1half the table) — draw your own growl." },
            { id::lfo1Cutoff, "Cutoff", "Sweeps the TOP filter cutoff (up to \xc2\xb1""3 octaves) — wobble territory." },
            { id::lfo1Pitch, "Pitch", "Bends the whole voice (sub + top together, up to \xc2\xb1""50 cents) — tape-like sway." } };
        const D dests2[] = {
            { id::lfo2Drive, "Drive", "Modulates the crunch drive (up to \xc2\xb1""12 dB) — breathing distortion intensity." },
            { id::lfo2Width, "Width", "Modulates the stereo width of the TOP lane (up to \xc2\xb1""60 %). The sub stays mono." },
            { id::lfo2Sub, "Sub Duck", "Ducks the sub level up to \xe2\x88\x92""18 dB — sidechain-style pumping from a drawn shape." },
            { id::lfo2Air, "Air", "Modulates the AIR shimmer amount over its full range — draw breathing, gusting texture "
                                  "instead of constant noise." } };
        const D* dests = localSlot == 0 ? dests1 : dests2;
        const int numDests = localSlot == 0 ? (int) std::size (dests1) : (int) std::size (dests2);
        for (int i = 0; i < numDests; ++i)
        {
            auto k = std::make_unique<fog::Knob> (proc.apvts, dests[i].paramId, dests[i].name,
                                                  dests[i].tip, false);
            addAndMakeVisible (*k);
            depths.push_back (std::move (k));
        }
        setSize (designW, designH);
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (juce::Colour (0xaa060a10));
        g.setColour (juce::Colour (0xf20f1824));
        g.fillRoundedRectangle (card().toFloat(), 10.0f);
        g.setColour (tealAccent.withAlpha (0.35f));
        g.drawRoundedRectangle (card().toFloat().reduced (0.5f), 10.0f, 1.2f);
    }

    void resized() override
    {
        const auto c = card();
        title.setBounds (c.getX() + 18, c.getY() + 10, 400, 22);
        editor->setBounds (c.getX() + 18, c.getY() + 38, c.getWidth() - 36, 168);
        const int rowY = c.getY() + 214;
        rate->setBounds (c.getX() + 18, rowY, 64, 78);
        sync->setBounds (c.getX() + 90, rowY + 6, 92, 58);
        div->setBounds (c.getX() + 186, rowY + 6, 92, 58);
        mode->setBounds (c.getX() + 282, rowY + 6, 110, 58);
        for (int i = 0; i < (int) depths.size(); ++i)
            depths[(size_t) i]->setBounds (c.getX() + 452 + i * 72, rowY, 64, 78);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (! card().contains (e.getPosition()))
            juce::MessageManager::callAsync (onClose);
    }

private:
    juce::Rectangle<int> card() const { return { 108, 148, 784, 316 }; }

    fog::FogbankProcessor& proc;
    std::function<void()> onClose;
    juce::Label title;
    std::unique_ptr<lfo::LfoEditorComponent> editor;
    std::unique_ptr<fog::Knob> rate;
    std::unique_ptr<fog::Choice> sync, div, mode;
    std::vector<std::unique_ptr<fog::Knob>> depths;
};

//==============================================================================
UndertowPanel::UndertowPanel (fog::FogbankProcessor& p) : proc (p)
{
    panels.sections = &sections;
    panels.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (panels);
    panels.setBounds (0, 0, designW, designH);

    // ---- macros ------------------------------------------------------------
    addKnob (macWeight, id::macWeight, "WEIGHT",
        "The mass knob. Pushes the sub level toward full, thickens its harmonics, guarantees at "
        "least a 2-semitone 808 pitch drop and adds click. Left = polite, right = chest pressure.", true);
    addKnob (macMorph, id::macMorph, "MORPH",
        "Drives the wavetable morph position toward the far frame — the TOP layer's whole character "
        "sweeps (bell shimmer, vowels, Reese comb, fold grit depending on the Table).", true);
    addKnob (macCrunch, id::macCrunch, "CRUNCH",
        "Distortion macro: raises the crunch drive to at least 18 dB and opens the filter with it "
        "(offsets are summed in log space with AIR). Grit without losing the sub.", true);
    addKnob (macAir, id::macAir, "AIR",
        "Light in the top octaves: raises the 6 kHz shelf to at least 9 dB, blends in the "
        "envelope-gated shimmer noise and opens the filter. The sub below the split is untouched.", true);
    addKnob (macSpace, id::macSpace, "SPACE",
        "Depth of field: brings up the ping-pong delay and reverb, widens the stereo image to 135 % "
        "and adds ensemble. Only the TOP lane — the low end stays dry and mono.", true);
    addKnob (macSlide, id::macSlide, "SLIDE",
        "Lazy pitch: glide moves toward 150 ms (log-scaled, 5 ms floor) and the 808 drop stretches "
        "up to 3x longer. The playable 'rubber bass' knob.", true);

    // ---- SUB ---------------------------------------------------------------
    addKnob (subLevel, id::subLevel, "Level",
        "Sub oscillator volume — the mono foundation below the split. A pure sine at the played "
        "pitch; it never passes through the filter, FX or stereo stages.");
    addKnob (subHarm, id::subHarm, "Harmonics",
        "Blends 2nd + 3rd harmonics into the sine (normalized so level stays constant). "
        "0 % = pure sine for big systems, more = audible on small speakers.");
    addKnob (subDrive, id::subDrive, "Drive",
        "Asymmetric soft saturation on the sub (2x oversampled, DC-compensated). Adds even-harmonic "
        "warmth and density; loudness is auto-compensated.");
    addKnob (rumble, id::rumble, "Rumble",
        "Key-tracked resonator tuned an octave below the note (negative feedback = hollow). "
        "Deep rolling rumble that moves with what you play. WEIGHT pushes this too.");
    addKnob (subA, id::subA, "A", "Sub envelope attack. Keep short (a few ms) for punch.");
    addKnob (subD, id::subD, "D", "Sub envelope decay toward its sustain level.");
    addKnob (subS, id::subS, "S", "Sub envelope sustain level while the key is held.");
    addKnob (subR, id::subR, "R", "Sub envelope release. Short = tight low end that never mudds up.");

    // ---- SPLIT / CLICK -----------------------------------------------------
    addKnob (split, id::split, "Split",
        "The crossover frequency (80-250 Hz): a matched LR4 pair keeps the SUB lane below it and "
        "the TOP lane above it — even after distortion. Below the split the mix is strictly mono.");
    addKnob (clickLevel, id::clickLevel, "Click",
        "Attack transient level: a filtered noise burst plus a one-cycle blip at 4x the note pitch. "
        "The 'knock' of an 808. Fires on fresh notes only.");
    addKnob (clickTone, id::clickTone, "Tone",
        "Center frequency of the click's resonant band-pass (gently keytracked). "
        "Low = knuckle thud, high = tick.");
    addKnob (clickDecay, id::clickDecay, "Decay",
        "Click length, 2-40 ms. Short = pinpoint transient, long = splashier attack chuff.");

    // ---- TOP ---------------------------------------------------------------
    addChoice (topTable, id::topTable, "Table",
        "Wavetable family for the TOP layer. GLASS = evolving bell partials, TALK = vowel formants "
        "(A-O-E), REESE = saw-to-comb-notched pair (the DnB classic), FOLD = folded-sine grit.");
    addKnob (topMorph, id::topMorph, "Morph",
        "Position inside the 64-frame wavetable — the main sound-design control. Sweep it (or let "
        "the MOD envelope / LFO 1 do it) for talking, growling motion.");
    addKnob (topLevel, id::topLevel, "Level",
        "TOP layer volume. 0 % disables the layer entirely (the AIR shimmer gates off with it).");
    addChoice (topCoarse, id::topCoarse, "Coarse",
        "TOP pitch offset above the played note, in semitones. +12 keeps mids an octave clear of "
        "the sub; +7/+19 add fifths for width without low-end clash.");
    addKnob (topFine, id::topFine, "Fine",
        "Fine detune of the TOP layer vs the sub, in cents. A few cents = slow beating movement.");
    addChoice (uniCount, id::uniCount, "Unison",
        "Detuned copies of the TOP oscillator. More = denser and wider; the sub stays a single "
        "mono voice regardless.");
    addKnob (uniDetune, id::uniDetune, "Detune",
        "Maximum detune across the unison copies, in cents — the heart of the Reese swirl.");
    addKnob (uniSpread, id::uniSpread, "Spread",
        "Stereo placement of the unison copies. 0 % = mono-safe center, 100 % = hard left-to-right. "
        "Everything below the split remains mono.");

    // ---- FILTER ------------------------------------------------------------
    addKnob (cutoff, id::fltCutoff, "Cutoff",
        "TOP lane low-pass cutoff — master brightness of the mids/highs. The sub never passes "
        "through it, so darkening the top never thins the low end.");
    addKnob (reso, id::fltReso, "Reso",
        "Resonant peak at the cutoff. High values + envelope = squelchy neuro sweeps.");
    addKnob (fltEnv, id::fltEnv, "Env",
        "How much the MOD envelope sweeps the cutoff, up to \xc2\xb1""4 octaves. "
        "Positive = classic open-then-settle bass pluck.");
    addKnob (fltTrack, id::fltTrack, "Track",
        "Keyboard tracking of the cutoff so high notes stay open and low notes stay controlled.");

    // ---- ENVELOPES ---------------------------------------------------------
    addKnob (ampA, id::ampA, "A", "TOP amp attack. A slow attack over a tight sub = the 'Cathedral Sub' bloom.");
    addKnob (ampD, id::ampD, "D", "TOP amp decay to its sustain level.");
    addKnob (ampS, id::ampS, "S", "TOP amp sustain level. 0 = plucky, 100 % = held pad-bass.");
    addKnob (ampR, id::ampR, "R", "TOP amp release after the key lifts.");
    addKnob (modA, id::modA, "A",
        "MOD envelope attack (attack-decay shape). This envelope drives FILTER > Env and Mod>Morph.");
    addKnob (modD, id::modD, "D", "MOD envelope decay back to zero.");
    addKnob (modMorph, id::modMorph, "Mod>Morph",
        "How much the MOD envelope pushes the wavetable morph (up to \xc2\xb1half the table) — "
        "per-note 'yoi' movement without touching the LFOs.");

    // ---- PITCH -------------------------------------------------------------
    addKnob (dropAmt, id::dropAmt, "Drop",
        "808 pitch drop: fresh notes start up to 48 semitones sharp and fall to pitch. "
        "The whole voice drops together — sub, top and blip.");
    addKnob (dropTime, id::dropTime, "Time",
        "How long the pitch drop takes (5-800 ms). Short = knock, long = dive-bomb.");
    addKnob (glide, id::glide, "Glide",
        "Portamento between overlapped notes (1-pole in note space). The core of slide bass — "
        "play legato and every interval becomes a slide.");
    addChoice (trigMode, id::trigMode, "Trigger",
        "Legato = overlapped notes only glide; envelopes, phase, drop and click never restart. "
        "Retrig = every note re-fires the envelopes from their current level (still click-free).");

    // ---- FX ----------------------------------------------------------------
    addKnob (crunch, id::driveDb, "Crunch",
        "TOP lane distortion drive (always 4x oversampled). The lane is re-high-passed at the split "
        "afterwards, so crunch never bleeds distortion products into the sub.");
    addChoice (driveMode, id::driveMode, "Character",
        "Distortion curve: Soft = tanh warmth, Clip = hard edge, Fold = wavefolder scream. "
        "Mode changes crossfade — safe to automate.");
    addKnob (choAmt, id::choAmt, "Ensemble",
        "3-tap Solina-style ensemble on the TOP lane (one knob = depth + mix, slow fixed rate). "
        "Turns a static top into a moving cloud.");
    addKnob (width, id::width, "Width",
        "Mid/side width of the TOP lane. 0 % = mono, 150 % = extra wide. The final limiter is "
        "stereo-linked so the mono sub stays rock solid underneath.");
    addKnob (outGain, id::outGain, "Out",
        "Engine output level. A DC blocker and a stereo-linked soft limiter (+6 dBFS ceiling) sit "
        "at the very end as a safety net.");
    addChoice (dlyTime, id::dlyTime, "Time",
        "Ping-pong delay time, synced to the host tempo (dotted = .). Changes crossfade instead of "
        "pitch-bending.");
    addKnob (dlyFb, id::dlyFb, "Fb",
        "Delay feedback — the exact per-echo gain (capped at 90 %). The loop is band-limited "
        "(250 Hz - 6 kHz) so repeats never stack up low-end mud.");
    addKnob (dlyMix, id::dlyMix, "Mix", "Ping-pong delay wet amount on the TOP lane.");
    addKnob (revMix, id::revMix, "Mix",
        "Reverb wet amount. The reverb input is high-passed at 300 Hz — space around the mids "
        "without ever washing out the sub.");
    addKnob (revSize, id::revSize, "Size", "Reverb room size. Small = tight box, large = cathedral behind the bass.");
    addKnob (airShelf, id::airShelf, "Shelf",
        "First-order 6 kHz high shelf on the TOP lane, up to +12 dB — sheen and presence.");
    addKnob (airNoise, id::airNoise, "Noise",
        "Shimmer: white noise high-passed at 4 kHz, gated by the TOP envelope and velocity so it "
        "breathes with your playing. Exactly silent when the TOP layer is off.");

    for (auto* b : { &lfo1Btn, &lfo2Btn })
    {
        b->setTooltip ("Open the drawable LFO editor: draw any shape, sync it to the host tempo, "
                       "and set its depths. LFO 1 targets morph/cutoff/pitch, LFO 2 targets "
                       "drive/width/sub-duck.");
        addAndMakeVisible (*b);
    }
    lfo1Btn.onClick = [this] { openLfoOverlay (0); };
    lfo2Btn.onClick = [this] { openLfoOverlay (1); };

    layout();
    setSize (designW, designH);
}

void UndertowPanel::openLfoOverlay (int localSlot)
{
    // SafePointer: the close callback is queued asynchronously and engine
    // switching can destroy this panel before it runs (audit fix 2).
    juce::Component::SafePointer<UndertowPanel> safe (this);
    lfoOverlay = std::make_unique<UndertowLfoOverlay> (proc, localSlot,
                                                       [safe]
                                                       {
                                                           if (safe != nullptr)
                                                               safe->lfoOverlay.reset();
                                                       });
    addAndMakeVisible (*lfoOverlay);
    lfoOverlay->setBounds (0, 0, designW, designH);
    lfoOverlay->toFront (false);
}

void UndertowPanel::addKnob (std::unique_ptr<fog::Knob>& slot, const char* paramId,
                             const juce::String& name, const juce::String& tooltip, bool macro)
{
    slot = std::make_unique<fog::Knob> (proc.apvts, paramId, name, tooltip, macro);
    addAndMakeVisible (*slot);
}

void UndertowPanel::addChoice (std::unique_ptr<fog::Choice>& slot, const char* paramId,
                               const juce::String& name, const juce::String& tooltip)
{
    slot = std::make_unique<fog::Choice> (proc.apvts, paramId, name, tooltip);
    addAndMakeVisible (*slot);
}

void UndertowPanel::addCaption (const juce::String& text, int x, int y, int w)
{
    auto label = std::make_unique<juce::Label>();
    label->setText (text, juce::dontSendNotification);
    label->setJustificationType (juce::Justification::centredLeft);
    label->setColour (juce::Label::textColourId, fog::colours::textDim);
    label->setFont (juce::Font (juce::FontOptions (10.0f, juce::Font::bold)));
    label->setInterceptsMouseClicks (false, false);
    label->setBounds (x, y, w, 12);
    addAndMakeVisible (*label);
    captions.push_back (std::move (label));
}

void UndertowPanel::layout()
{
    sections.clear();

    // ---- macro hero row ----------------------------------------------------
    sections.push_back ({ { 12, 52, 976, 140 }, "" });
    {
        const int cell = 976 / 6;
        fog::Knob* macros[] = { macWeight.get(), macMorph.get(), macCrunch.get(),
                                macAir.get(), macSpace.get(), macSlide.get() };
        for (int i = 0; i < 6; ++i)
            macros[i]->setBounds (12 + i * cell + (cell - 118) / 2, 58, 118, 128);
    }

    // ---- row 2: SUB / SPLIT+CLICK / TOP -----------------------------------
    sections.push_back ({ { 12, 200, 316, 190 }, "SUB" });
    subLevel->setBounds (24, 224, 68, 84);
    subHarm->setBounds (96, 224, 68, 84);
    subDrive->setBounds (168, 224, 68, 84);
    rumble->setBounds (240, 224, 68, 84);
    addCaption ("ENVELOPE", 24, 316, 80);
    {
        fog::Knob* env[] = { subA.get(), subD.get(), subS.get(), subR.get() };
        for (int i = 0; i < 4; ++i)
            env[i]->setBounds (24 + i * 50, 326, 48, 60);
    }

    sections.push_back ({ { 336, 200, 220, 190 }, "SPLIT + CLICK" });
    split->setBounds (352, 224, 68, 84);
    clickLevel->setBounds (446, 224, 68, 84);
    clickTone->setBounds (352, 310, 62, 76);
    clickDecay->setBounds (446, 310, 62, 76);

    sections.push_back ({ { 564, 200, 424, 190 }, "TOP  \xc2\xb7  WAVETABLE" });
    topTable->setBounds (576, 230, 96, 58);
    topMorph->setBounds (680, 224, 68, 84);
    topLevel->setBounds (752, 224, 68, 84);
    topFine->setBounds (824, 224, 68, 84);
    uniSpread->setBounds (896, 224, 68, 84);
    topCoarse->setBounds (576, 320, 96, 58);
    uniCount->setBounds (680, 320, 88, 58);
    uniDetune->setBounds (784, 312, 64, 76);

    // ---- row 3: FILTER / ENVELOPES / PITCH / FX ----------------------------
    sections.push_back ({ { 12, 398, 164, 210 }, "FILTER" });
    cutoff->setBounds (20, 424, 70, 82);
    reso->setBounds (94, 424, 70, 82);
    fltEnv->setBounds (20, 514, 70, 82);
    fltTrack->setBounds (94, 514, 70, 82);

    sections.push_back ({ { 184, 398, 260, 210 }, "ENVELOPES" });
    addCaption ("AMP (TOP)", 194, 424, 70);
    {
        fog::Knob* amp[] = { ampA.get(), ampD.get(), ampS.get(), ampR.get() };
        for (int i = 0; i < 4; ++i)
            amp[i]->setBounds (194 + i * 50, 438, 48, 62);
    }
    addCaption ("MOD (A/D)", 194, 512, 70);
    modA->setBounds (194, 526, 48, 62);
    modD->setBounds (244, 526, 48, 62);
    modMorph->setBounds (312, 520, 72, 78);

    sections.push_back ({ { 452, 398, 180, 210 }, "PITCH" });
    dropAmt->setBounds (460, 424, 54, 78);
    dropTime->setBounds (518, 424, 54, 78);
    glide->setBounds (576, 424, 54, 78);
    trigMode->setBounds (468, 512, 130, 56);
    lfo1Btn.setBounds (468, 576, 62, 24);
    lfo2Btn.setBounds (538, 576, 62, 24);

    sections.push_back ({ { 640, 398, 348, 210 }, "FX  \xc2\xb7  TOP LANE" });
    crunch->setBounds (648, 414, 52, 66);
    driveMode->setBounds (704, 418, 80, 58);
    choAmt->setBounds (792, 414, 52, 66);
    width->setBounds (848, 414, 52, 66);
    outGain->setBounds (904, 414, 52, 66);
    addCaption ("DELAY", 648, 486, 50);
    addCaption ("REVERB", 836, 486, 56);
    dlyTime->setBounds (648, 500, 76, 52);
    dlyFb->setBounds (730, 496, 46, 58);
    dlyMix->setBounds (778, 496, 46, 58);
    revMix->setBounds (836, 496, 46, 58);
    revSize->setBounds (884, 496, 46, 58);
    addCaption ("AIR", 648, 542, 40);
    airShelf->setBounds (648, 548, 46, 58);
    airNoise->setBounds (696, 548, 46, 58);
}

} // namespace bass
