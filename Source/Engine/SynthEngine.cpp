#include "SynthEngine.h"

namespace fog
{
SynthEngine::SynthEngine()
{
    addSound (new FogSound());
    cachedVoices.reserve (maxVoices);
    for (int i = 0; i < maxVoices; ++i)
    {
        auto* v = new Voice (*this);
        addVoice (v);
        cachedVoices.push_back (v);
    }
}

void SynthEngine::prepare (double newSampleRate, int maxBlockSize)
{
    fs = newSampleRate;
    setCurrentPlaybackSampleRate (newSampleRate);
    for (int i = 0; i < getNumVoices(); ++i)
        if (auto* v = dynamic_cast<Voice*> (getVoice (i)))
            v->prepare (newSampleRate, maxBlockSize, 0x9E3779B9u * (uint32_t) (i + 1));
    vibPhase = 0.0f;
}

void SynthEngine::advanceVibrato (int numSamples)
{
    vibPhase += snapshot.vibRateHz * (float) numSamples / (float) fs;
    vibPhase -= std::floor (vibPhase);
}

juce::SynthesiserVoice* SynthEngine::findFreeVoice (juce::SynthesiserSound* sound, int midiChannel,
                                                    int midiNoteNumber, bool stealIfNoneAvailable) const
{
    const int limit = juce::jmin (snapshot.polyLimit, getNumVoices());
    for (int i = 0; i < limit; ++i)
    {
        auto* v = getVoice (i);
        if (! v->isVoiceActive() && v->canPlaySound (sound))
            return v;
    }
    if (stealIfNoneAvailable)
        return findVoiceToSteal (sound, midiChannel, midiNoteNumber);
    return nullptr;
}

juce::SynthesiserVoice* SynthEngine::findVoiceToSteal (juce::SynthesiserSound*, int, int) const
{
    const int limit = juce::jmin (snapshot.polyLimit, getNumVoices());

    // Never steal the two most recently started notes.
    juce::int64 newest = -1, secondNewest = -1;
    for (int i = 0; i < limit; ++i)
        if (auto* v = dynamic_cast<Voice*> (getVoice (i)); v != nullptr && v->isVoiceActive())
        {
            const auto t = v->noteOnTimestamp();
            if (t > newest) { secondNewest = newest; newest = t; }
            else if (t > secondNewest) secondNewest = t;
        }

    Voice* quietestReleased = nullptr;
    Voice* oldest = nullptr;
    for (int i = 0; i < limit; ++i)
    {
        auto* v = dynamic_cast<Voice*> (getVoice (i));
        if (v == nullptr || ! v->isVoiceActive())
            continue;
        const auto t = v->noteOnTimestamp();
        if (t == newest || t == secondNewest)
            continue;
        if (v->isReleasing())
        {
            if (quietestReleased == nullptr || v->currentLevel() < quietestReleased->currentLevel())
                quietestReleased = v;
        }
        if (oldest == nullptr || t < oldest->noteOnTimestamp())
            oldest = v;
    }

    if (quietestReleased != nullptr) return quietestReleased;
    if (oldest != nullptr) return oldest;
    // Everything is protected (<= 2 sounding notes): steal the oldest overall.
    Voice* fallback = nullptr;
    for (int i = 0; i < limit; ++i)
        if (auto* v = dynamic_cast<Voice*> (getVoice (i)); v != nullptr && v->isVoiceActive())
            if (fallback == nullptr || v->noteOnTimestamp() < fallback->noteOnTimestamp())
                fallback = v;
    return fallback;
}

} // namespace fog
