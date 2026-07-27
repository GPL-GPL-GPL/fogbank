#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace fog
{
namespace colours
{
    const juce::Colour bg        { 0xff0a0e14 };
    const juce::Colour panel     { 0x99101823 };
    const juce::Colour panelLine { 0x33395a7a };
    const juce::Colour text      { 0xffb8cfe0 };
    const juce::Colour textDim   { 0xff5f7890 };
    const juce::Colour accent    { 0xff7fd4ff };
    const juce::Colour accentWarm{ 0xffffb46b };
    const juce::Colour knobFill  { 0xff18222f };
}

class FogLookAndFeel : public juce::LookAndFeel_V4
{
public:
    FogLookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height,
                           float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                           juce::Slider&) override;
    void drawComboBox (juce::Graphics&, int width, int height, bool isButtonDown,
                       int buttonX, int buttonY, int buttonW, int buttonH, juce::ComboBox&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&,
                               bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    juce::Font getLabelFont (juce::Label&) override;
};

} // namespace fog
