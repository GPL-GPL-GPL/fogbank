#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace lfo
{
// Tempo divisions offered in synced mode (index matches this order forever).
inline const juce::StringArray& divNames()
{
    static const juce::StringArray names {
        "8/1", "6/1", "4/1", "3/1", "2/1", "1/1",
        "1/2", "1/2T", "1/2.", "1/4", "1/4T", "1/4.",
        "1/8", "1/8T", "1/8.", "1/16", "1/16T", "1/16.", "1/32" };
    return names;
}

// Beats per LFO cycle for each division index above.
inline constexpr double divBeats[] = {
    32.0, 24.0, 16.0, 12.0, 8.0, 4.0,
    2.0, 4.0 / 3.0, 3.0, 1.0, 2.0 / 3.0, 1.5,
    0.5, 1.0 / 3.0, 0.75, 0.25, 1.0 / 6.0, 0.375, 0.125 };

// Per-slot parameter IDs: <slotPrefix>_rate / _sync / _div / _mode.
// All versionHint 2 (post-1.x params).
inline void addSlotParams (juce::AudioProcessorValueTreeState::ParameterLayout& layout,
                           const juce::String& slotPrefix)
{
    auto pid = [] (const juce::String& s) { return juce::ParameterID (s, 2); };

    juce::NormalisableRange<float> rate (0.02f, 20.0f);
    rate.setSkewForCentre (1.0f);
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        pid (slotPrefix + "_rate"), slotPrefix.toUpperCase() + " Rate", rate, 1.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction (
            [] (float v, int) { return juce::String (v, 2) + " Hz"; })));
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        pid (slotPrefix + "_sync"), slotPrefix.toUpperCase() + " Sync",
        juce::StringArray { "Free", "Sync" }, 0));
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        pid (slotPrefix + "_div"), slotPrefix.toUpperCase() + " Division", divNames(), 9)); // 1/4
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        pid (slotPrefix + "_mode"), slotPrefix.toUpperCase() + " Mode",
        juce::StringArray { "Free", "Retrig", "One-Shot" }, 0));
}

// Bipolar depth param for one (slot x destination) pair.
inline void addDepthParam (juce::AudioProcessorValueTreeState::ParameterLayout& layout,
                           const juce::String& paramId, const juce::String& name)
{
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID (paramId, 2), name,
        juce::NormalisableRange<float> (-100.0f, 100.0f), 0.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction (
            [] (float v, int) { return (v > 0 ? "+" : "") + juce::String ((int) std::round (v)) + " %"; })));
}

} // namespace lfo
