#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <vector>

namespace fog
{
struct FactoryPreset
{
    const char* name;
    // Parameter values in plain (denormalized) units; choice params use the
    // index. Only values differing from the parameter defaults are listed.
    std::vector<std::pair<const char*, float>> values;
};

const std::vector<FactoryPreset>& factoryPresets();

// Message-thread-only preset switching (the audio thread only ever sees the
// resulting parameter atomics).
class PresetManager
{
public:
    explicit PresetManager (juce::AudioProcessorValueTreeState& state) : apvts (state) {}

    juce::StringArray getNames() const;
    int  getCurrentIndex() const { return currentIndex; }
    void applyPreset (int index);
    void saveToFile (const juce::File& file) const;
    bool loadFromFile (const juce::File& file);

private:
    void resetAllToDefaults();
    void setPlain (const char* paramId, float plainValue);

    juce::AudioProcessorValueTreeState& apvts;
    int currentIndex = 0;
};

} // namespace fog
