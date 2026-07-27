#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "LfoShape.h"
#include "LfoParams.h"
#include "../../Host/EngineModule.h"

namespace lfo
{
// 1024 intervals + explicit endpoint at index 1024 (design amendment 9).
constexpr int lutSize = 1025;

// Wait-free SPSC table hand-off (design amendment 7). Three preallocated
// slots; one packed atomic {index, fresh bit}. Writer always exchanges; the
// reader exchanges ONLY when the fresh bit is set, so it can never hand its
// in-use slot back to the writer.
class LfoTablePublisher
{
public:
    static_assert (std::atomic<uint32_t>::is_always_lock_free);

    LfoTablePublisher()
    {
        for (auto& s : slots)
            for (auto& v : s)
                v = 0.5f;
    }

    // Message thread.
    void publish (const float* table)
    {
        std::copy (table, table + lutSize, slots[backIdx].begin());
        const uint32_t old = pending.exchange (backIdx | freshBit, std::memory_order_acq_rel);
        backIdx = old & indexMask;
    }

    // Audio thread. Returned pointer is valid until the next acquire() call.
    const float* acquire()
    {
        if ((pending.load (std::memory_order_acquire) & freshBit) != 0)
        {
            const uint32_t old = pending.exchange (frontIdx, std::memory_order_acq_rel);
            frontIdx = old & indexMask;
        }
        return slots[frontIdx].data();
    }

private:
    static constexpr uint32_t indexMask = 0x3, freshBit = 0x100;
    std::array<std::array<float, lutSize>, 3> slots;
    uint32_t backIdx = 0, frontIdx = 1;
    std::atomic<uint32_t> pending { 2 };
};

// Audio-thread phase + lookup for one slot. Modes: Free / Retrig / One-Shot;
// synced free mode is ppq-locked while playing (amendment 6).
class LfoPlayer
{
public:
    void bind (juce::AudioProcessorValueTreeState& apvts, const juce::String& slotPrefix,
               LfoTablePublisher& pub)
    {
        publisher = &pub;
        rateParam = apvts.getRawParameterValue (slotPrefix + "_rate");
        syncParam = apvts.getRawParameterValue (slotPrefix + "_sync");
        divParam  = apvts.getRawParameterValue (slotPrefix + "_div");
        modeParam = apvts.getRawParameterValue (slotPrefix + "_mode");
    }

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        smoothCoef = 1.0f - std::exp (-1.0f / (0.005f * (float) sampleRate));
        phase = 0.0;
        readPhase = 0.0;
        smoothed = 0.5f;
    }

    void noteOn()
    {
        const int mode = modeParam != nullptr ? (int) std::lround (modeParam->load()) : 0;
        if (mode != 0)
            phase = 0.0;   // Retrig / One-Shot restart at note-on
    }

    // Once per chunk, before value() reads.
    void update (const host::TransportInfo& t, int numSamples)
    {
        if (publisher == nullptr)
            return;
        table = publisher->acquire();

        // value() advances the output smoother once per chunk: compound the
        // per-sample 5 ms coefficient over this chunk's length so the time
        // constant is honored regardless of host block size.
        blockCoef = 1.0f - std::pow (1.0f - smoothCoef, (float) juce::jmax (1, numSamples));

        const bool sync = syncParam != nullptr && syncParam->load() >= 0.5f;
        const int  mode = modeParam != nullptr ? (int) std::lround (modeParam->load()) : 0;

        double hz;
        if (sync)
        {
            const int div = juce::jlimit (0, (int) std::size (divBeats) - 1,
                                          divParam != nullptr ? (int) std::lround (divParam->load()) : 9);
            const double beats = divBeats[div];
            const double bpm = (t.hasTempo && std::isfinite (t.bpm) && t.bpm > 0.0) ? t.bpm : 120.0;
            hz = (bpm / 60.0) / beats;

            if (mode == 0 && t.isPlaying && t.hasPpq)
            {
                // ppq is the CHUNK-START position (the shell advances it per
                // segment in oversized blocks), so this already reads before
                // advancing.
                const double x = t.ppq / beats;
                phase = x - std::floor (x);   // never negative (fmod would be, in preroll)
                readPhase = phase;
                publishPhase();
                return;
            }
        }
        else
        {
            hz = rateParam != nullptr ? (double) rateParam->load() : 1.0;
        }

        // Output-before-advance (audit fix 6): value() reads the phase at the
        // START of this chunk — a retriggered note renders phase 0 in its own
        // chunk — and the accumulator then advances for the next chunk.
        readPhase = mode == 2 ? juce::jmin (phase, 1.0) : phase;
        phase += hz * (double) numSamples / fs;
        if (mode == 2)
            phase = juce::jmin (phase, 1.0);              // one-shot holds the endpoint
        else
            phase -= std::floor (phase);
        publishPhase();
    }

    // Smoothed 0..1 value at the current phase (call after update()).
    float value()
    {
        if (table == nullptr)
            return 0.5f;
        const float pos = (float) readPhase * 1024.0f;
        const int i0 = juce::jlimit (0, lutSize - 2, (int) pos);
        const float fr = pos - (float) i0;
        const float raw = table[i0] + fr * (table[i0 + 1] - table[i0]);
        smoothed += blockCoef * (raw - smoothed);
        return smoothed;
    }
    float valueBipolar() { return 2.0f * value() - 1.0f; }

    float displayPhase() const { return phaseForGui.load (std::memory_order_relaxed); }

private:
    void publishPhase() { phaseForGui.store ((float) readPhase, std::memory_order_relaxed); }

    LfoTablePublisher* publisher = nullptr;
    const float* table = nullptr;
    std::atomic<float>* rateParam = nullptr;
    std::atomic<float>* syncParam = nullptr;
    std::atomic<float>* divParam = nullptr;
    std::atomic<float>* modeParam = nullptr;
    double phase = 0.0, readPhase = 0.0, fs = 48000.0;
    float smoothed = 0.5f, smoothCoef = 0.01f, blockCoef = 0.01f;
    std::atomic<float> phaseForGui { 0.0f };
};

// Message-thread owner of the drawable shapes. Serializes into the APVTS
// state tree under LFO_SHAPES. HARD RULE: rebind() must be called after every
// state replacement/load — sub-tree references are never cached across loads.
class LfoShapeStore
{
public:
    static constexpr int numSlots = 4;
    static inline const char* slotNames[numSlots] = { "fog_lfo1", "fog_lfo2", "bass_lfo1", "bass_lfo2" };

    LfoTablePublisher& publisherFor (int slot) { return publishers[(size_t) slot]; }

    static int slotIndex (const juce::String& name)
    {
        for (int i = 0; i < numSlots; ++i)
            if (name == slotNames[i])
                return i;
        return -1;
    }

    void rebind (juce::ValueTree state)
    {
        auto shapesTree = state.getOrCreateChildWithName ("LFO_SHAPES", nullptr);
        for (int i = 0; i < numSlots; ++i)
        {
            juce::ValueTree found;
            for (auto child : shapesTree)
                if (child.hasType ("SHAPE") && child.getProperty ("slot").toString() == slotNames[i])
                    found = child;
            shapes[(size_t) i] = found.isValid() ? LfoShape::fromTree (found) : LfoShape::sine();
            renderAndPublish (i);
        }
        shapesRoot = shapesTree;
    }

    const LfoShape& getShape (int slot) const { return shapes[(size_t) slot]; }

    void setShape (int slot, LfoShape newShape)
    {
        shapes[(size_t) slot] = std::move (newShape);
        renderAndPublish (slot);
        writeBack (slot);
    }

private:
    void renderAndPublish (int slot)
    {
        std::array<float, lutSize> lut;
        for (int i = 0; i < lutSize; ++i)
            lut[(size_t) i] = shapes[(size_t) slot].evaluate ((float) i / 1024.0f);
        publishers[(size_t) slot].publish (lut.data());
    }

    void writeBack (int slot)
    {
        if (! shapesRoot.isValid())
            return;
        for (int i = shapesRoot.getNumChildren() - 1; i >= 0; --i)
            if (shapesRoot.getChild (i).getProperty ("slot").toString() == slotNames[slot])
                shapesRoot.removeChild (i, nullptr);
        shapesRoot.appendChild (shapes[(size_t) slot].toTree (slotNames[slot]), nullptr);
    }

    std::array<LfoShape, numSlots> shapes;
    std::array<LfoTablePublisher, numSlots> publishers;
    juce::ValueTree shapesRoot;
};

} // namespace lfo
