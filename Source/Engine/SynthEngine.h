#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "Voice.h"
#include "../Params.h"

namespace fog
{
// juce::Synthesiser with all 16 voices constructed at prepare time; the poly
// parameter is a note-refusal limit (never addVoice/removeVoice — the JUCE
// voice array is immutable after prepare, per the audit's lock-discipline rule).
class SynthEngine : public juce::Synthesiser
{
public:
    static constexpr int maxVoices = 16;

    SynthEngine();
    void prepare (double sampleRate, int maxBlockSize);

    // Audio-thread hard silence for every voice. Never takes the Synthesiser
    // CriticalSection (allNotesOff does) — uses voice pointers cached at
    // construction. noexcept, alloc-free, bounded.
    void hardStopAll() noexcept
    {
        for (auto* v : cachedVoices)
            v->hardStop();
    }

    // Called once per processBlock on the audio thread before rendering.
    void setSnapshot (const ParamSnapshot& s) { snapshot = s; }
    const ParamSnapshot& params() const { return snapshot; }

    // Global vibrato phase, advanced once per block.
    void advanceVibrato (int numSamples);
    float vibratoPhase() const { return vibPhase; }

    juce::int64 nextNoteStamp() { return ++noteStampCounter; }

protected:
    juce::SynthesiserVoice* findFreeVoice (juce::SynthesiserSound*, int midiChannel,
                                           int midiNoteNumber, bool stealIfNoneAvailable) const override;
    juce::SynthesiserVoice* findVoiceToSteal (juce::SynthesiserSound*, int midiChannel,
                                              int midiNoteNumber) const override;

private:
    ParamSnapshot snapshot;
    std::vector<Voice*> cachedVoices;   // filled in ctor, immutable afterwards
    float vibPhase = 0.0f;
    juce::int64 noteStampCounter = 0;
    double fs = 48000.0;
};

} // namespace fog
