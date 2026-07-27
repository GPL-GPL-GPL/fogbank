#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "GUI/FogLookAndFeel.h"
#include "GUI/FogVisualizer.h"

namespace fog
{
// A labelled rotary bound to one APVTS parameter.
struct Knob : public juce::Component
{
    Knob (juce::AudioProcessorValueTreeState& apvts, const char* paramId,
          const juce::String& name, const juce::String& tooltip, bool isMacro);
    void resized() override;

    juce::Slider slider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox };
    juce::Label label;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

// A labelled combo bound to one APVTS choice parameter.
struct Choice : public juce::Component
{
    Choice (juce::AudioProcessorValueTreeState& apvts, const char* paramId,
            const juce::String& name, const juce::String& tooltip);
    void resized() override;

    juce::ComboBox box;
    juce::Label label;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> attachment;
};

struct Section { juce::Rectangle<int> bounds; juce::String title; };

// Translucent rounded panels + titles, painted over the visualizer and under
// the controls.
struct PanelCanvas : public juce::Component
{
    const std::vector<Section>* sections = nullptr;
    void paint (juce::Graphics& g) override;
};

class FogbankEditor : public juce::AudioProcessorEditor
{
public:
    explicit FogbankEditor (FogbankProcessor&);
    ~FogbankEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:

    void addKnob (std::unique_ptr<Knob>& slot, const char* paramId, const juce::String& name,
                  const juce::String& tooltip, bool macro = false);
    void addChoice (std::unique_ptr<Choice>& slot, const char* paramId, const juce::String& name,
                    const juce::String& tooltip);
    void addCaption (const juce::String& text, int x, int y, int w);
    void layout();

    FogbankProcessor& proc;
    FogLookAndFeel lnf;

    juce::Component content;            // fixed 1000x620 design surface, scaled on resize
    FogVisualizer visualizer;
    PanelCanvas panels;
    std::vector<Section> sections;
    std::vector<std::unique_ptr<juce::Label>> captions;
    juce::TooltipWindow tooltipWindow { this, 400 };

    // Header
    juce::Label title;
    juce::ComboBox presetBox;
    juce::TextButton prevBtn { "<" }, nextBtn { ">" }, saveBtn { "Save" }, loadBtn { "Load" };
    std::unique_ptr<Choice> poly;
    std::unique_ptr<juce::FileChooser> chooser;

    // Macros
    std::unique_ptr<Knob> macHollow, macBloom, macSpread, macDrift, macAir, macSag;
    // Oscillators
    std::unique_ptr<Knob> aWave, aFine, aLevel, bWave, bFine, bLevel, cWave, cFine, cLevel, noise;
    std::unique_ptr<Choice> aRatio, bRatio, cRatio;
    // Unison
    std::unique_ptr<Choice> uniCount;
    std::unique_ptr<Knob> uniDetune, uniSpread, glide;
    // Comb
    std::unique_ptr<Knob> comb1Fb, comb2Fb, combDamp, combTrack, combMix;
    std::unique_ptr<Choice> comb1Ratio, comb2Ratio, combRoute;
    // Filter
    std::unique_ptr<Knob> cutoff, reso, fltTrack, fltEnv;
    // Envelopes
    std::unique_ptr<Knob> ampA, ampD, ampS, ampR, modA, modD, modS, modR, penvAmt, penvTime;
    // LFOs
    std::unique_ptr<Knob> driftRate, driftDepth, vibRate, vibDepth;
    // FX
    std::unique_ptr<Knob> drive, choRate, choDepth, choMix, width, revSize, revDamp, revMix, outGain;

    void selectPreset (int index);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FogbankEditor)
};

} // namespace fog
