#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace host
{
namespace id
{
    inline constexpr auto engine = "host_engine";
}

inline constexpr int currentSchemaVersion = 3;

// Union of every engine's parameters + host controls. The manifest is FROZEN
// from schema v3: parameters may never be removed or renamed once shipped.
juce::AudioProcessorValueTreeState::ParameterLayout createHostParameterLayout();

// Canonical state application (design amendment 1). Never uses a bare
// replaceState on foreign XML: every known parameter is set explicitly —
// present values applied, absent ones reset to default — so stale current
// values can never leak through a load. Message thread only.
//
//  - acceptParam: filter for which params this load may touch (nullptr = all).
//  - Returns false if the XML is unusable (wrong tag or future schema).
bool applyStateXml (juce::AudioProcessorValueTreeState& apvts,
                    const juce::XmlElement& xml,
                    const std::function<bool (const juce::String& paramId)>& acceptParam = nullptr);

// Reset every parameter whose ID matches the filter to its default.
void resetParamsToDefault (juce::AudioProcessorValueTreeState& apvts,
                           const std::function<bool (const juce::String& paramId)>& match);

} // namespace host
