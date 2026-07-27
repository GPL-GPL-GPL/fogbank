#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "../GUI/FogLookAndFeel.h"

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

} // namespace fog
