#pragma once

#include <array>
#include <atomic>

namespace fog
{
// Lock-free mono scope feed (audio thread writes, message thread reads).
// Every slot is an atomic float so a reader overlapping the writer sees a
// stale-but-valid value rather than undefined behaviour; it's a visualizer,
// exact cross-slot coherence doesn't matter.
class ScopeFifo
{
public:
    void push (const float* l, const float* r, int numSamples)
    {
        int w = writePos.load (std::memory_order_relaxed);
        for (int i = 0; i < numSamples; i += 4)   // decimate 4x — scope, not audio
        {
            buffer[(size_t) w].store (0.5f * (l[i] + r[i]), std::memory_order_relaxed);
            w = (w + 1) & (size - 1);
        }
        writePos.store (w, std::memory_order_release);
    }
    // Copies the most recent `count` samples (newest last).
    void snapshot (float* dest, int count) const
    {
        const int w = writePos.load (std::memory_order_acquire);
        for (int i = 0; i < count; ++i)
            dest[i] = buffer[(size_t) ((w - count + i) & (size - 1))].load (std::memory_order_relaxed);
    }

private:
    static constexpr int size = 4096;
    std::array<std::atomic<float>, size> buffer {};
    std::atomic<int> writePos { 0 };
};

} // namespace fog
