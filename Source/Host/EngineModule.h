#pragma once

#include <juce_audio_utils/juce_audio_utils.h>

namespace host
{
// Built once per host block by the shell — engines never touch AudioPlayHead.
struct TransportInfo
{
    double bpm = 120.0;        // fallback when the host provides no tempo
    double ppq = 0.0;
    bool   isPlaying = false;
    bool   hasTempo = false;
    bool   hasPpq = false;
};

struct EngineDescriptor
{
    const char*  engineId;     // "fog", "bass" — stable forever (state & preset scoping)
    const char*  displayName;  // "FOGBANK", "UNDERTOW"
    juce::Colour accent, accentWarm;
};

// One engine behind the host's engine selector.
//
// Threading contract:
//  - bindParameters: message thread, once, after APVTS construction.
//  - prepare: may allocate; nothing else may.
//  - reset: audio thread; noexcept, no locks, no allocation, bounded
//    O(voices + small state). Bulk buffer clears must be logical
//    invalidation (generation counters), never memsets of large rings.
//  - beginBlock/processChunk: audio thread. processChunk receives a cleared
//    stereo buffer of <= maxBlockSize samples and chunk-local MIDI.
class EngineModule
{
public:
    virtual ~EngineModule() = default;

    virtual const EngineDescriptor& descriptor() const = 0;
    virtual void bindParameters (juce::AudioProcessorValueTreeState&) = 0;

    virtual void prepare (double sampleRate, int maxBlockSize) = 0;
    virtual void reset() noexcept = 0;
    virtual void beginBlock (const TransportInfo&) = 0;
    virtual void processChunk (juce::AudioBuffer<float>& stereo, juce::MidiBuffer& midi) = 0;
    virtual double getTailSeconds() const = 0;
    virtual int    getLatencySamples() const = 0;
};

} // namespace host
