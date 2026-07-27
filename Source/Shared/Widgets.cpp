#include "Widgets.h"

namespace fog
{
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

} // namespace fog
