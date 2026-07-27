#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "GUI/FogLookAndFeel.h"
#include "GUI/FogVisualizer.h"
#include "Shared/Widgets.h"

namespace fog
{
// The Fogbank engine's control surface. Spans the full 1000x620 design
// surface; the host header occupies y < 52 and the panel places nothing there
// except its own top-right Voices selector.
class FogbankPanel : public juce::Component
{
public:
    explicit FogbankPanel (FogbankProcessor&);

private:
    void addKnob (std::unique_ptr<Knob>& slot, const char* paramId, const juce::String& name,
                  const juce::String& tooltip, bool macro = false);
    void addChoice (std::unique_ptr<Choice>& slot, const char* paramId, const juce::String& name,
                    const juce::String& tooltip);
    void addCaption (const juce::String& text, int x, int y, int w);
    void layout();
    void openLfoOverlay (int localSlot);

    FogbankProcessor& proc;
    juce::TextButton lfo1Btn { "LFO 1" }, lfo2Btn { "LFO 2" };
    std::unique_ptr<juce::Component> lfoOverlay;
    PanelCanvas panels;
    std::vector<Section> sections;
    std::vector<std::unique_ptr<juce::Label>> captions;

    std::unique_ptr<Choice> poly;
    std::unique_ptr<Knob> macHollow, macBloom, macSpread, macDrift, macAir, macSag;
    std::unique_ptr<Knob> aWave, aFine, aLevel, bWave, bFine, bLevel, cWave, cFine, cLevel, noise;
    std::unique_ptr<Choice> aRatio, bRatio, cRatio;
    std::unique_ptr<Choice> uniCount;
    std::unique_ptr<Knob> uniDetune, uniSpread, glide;
    std::unique_ptr<Knob> comb1Fb, comb2Fb, combDamp, combTrack, combMix;
    std::unique_ptr<Choice> comb1Ratio, comb2Ratio, combRoute;
    std::unique_ptr<Knob> cutoff, reso, fltTrack, fltEnv;
    std::unique_ptr<Knob> ampA, ampD, ampS, ampR, modA, modD, modS, modR, penvAmt, penvTime;
    std::unique_ptr<Knob> driftRate, driftDepth, vibRate, vibDepth;
    std::unique_ptr<Knob> drive, choRate, choDepth, choMix, width, revSize, revDamp, revMix, outGain;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FogbankPanel)
};

// Host shell: wordmark, engine tabs, preset browser; swaps engine panels.
class HostEditor : public juce::AudioProcessorEditor,
                   private juce::AudioProcessorValueTreeState::Listener,
                   private juce::AsyncUpdater
{
public:
    explicit HostEditor (FogbankProcessor&);
    ~HostEditor() override;

    void paint (juce::Graphics&) override {}
    void resized() override;

private:
    void parameterChanged (const juce::String&, float) override { triggerAsyncUpdate(); }
    void handleAsyncUpdate() override { rebuildPanel(); }
    void rebuildPanel();
    void selectPreset (int index);
    void styleTabs();
    int  currentEngineIndex() const;
    juce::String activeEngineId() const { return currentEngineIndex() == 0 ? "fog" : "bass"; }

    FogbankProcessor& proc;
    FogLookAndFeel lnf;

    juce::Component content;            // fixed 1000x620, transform-scaled
    FogVisualizer visualizer;
    juce::Label wordmark;
    juce::TextButton fogTab { "FOGBANK" }, bassTab { "UNDERTOW" };
    juce::ComboBox presetBox;
    juce::TextButton prevBtn { "<" }, nextBtn { ">" }, saveBtn { "Save" }, loadBtn { "Load" };
    std::unique_ptr<juce::FileChooser> chooser;
    std::unique_ptr<juce::Component> enginePanel;
    juce::TooltipWindow tooltipWindow { this, 400 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HostEditor)
};

} // namespace fog
