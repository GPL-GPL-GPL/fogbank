#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <vector>
#include <map>

namespace lfo { class LfoShapeStore; }

namespace fog
{
struct FactoryPreset
{
    const char* engineId;   // "fog" | "bass"
    const char* name;
    // Parameter values in plain (denormalized) units; choice params use the
    // index. Only values differing from the parameter defaults are listed.
    std::vector<std::pair<const char*, float>> values;
};

const std::vector<FactoryPreset>& factoryPresets();

// Engine-scoped preset switching, message thread only. Applying a preset
// touches ONLY the target engine's parameters (prefix match) — the other
// engine's dialed-in state and host_engine are never disturbed.
class PresetManager
{
public:
    explicit PresetManager (juce::AudioProcessorValueTreeState& state) : apvts (state) {}

    void setLfoStore (lfo::LfoShapeStore* store) { lfoStore = store; }

    juce::StringArray getNamesForEngine (const juce::String& engineId) const;
    int  getCurrentIndex (const juce::String& engineId) const;
    void applyPreset (const juce::String& engineId, int indexInEngineList);

    // v3 scoped preset files: <FogPreset engine="..." schemaVersion="3">.
    // Legacy full-state .fogbank files load as Fogbank presets forever.
    void saveToFile (const juce::String& engineId, const juce::File& file) const;
    bool loadFromFile (const juce::File& file);

private:
    static juce::String prefixFor (const juce::String& engineId) { return engineId + "_"; }
    void resetEngineParams (const juce::String& engineId);

    void resetEngineShapes (const juce::String& engineId);

    juce::AudioProcessorValueTreeState& apvts;
    lfo::LfoShapeStore* lfoStore = nullptr;
    std::map<juce::String, int> currentIdx;
};

} // namespace fog
