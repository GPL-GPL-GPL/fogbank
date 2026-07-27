#pragma once

#include <array>
#include <cstdint>

namespace bass
{
// Allocation-free mono note memory (design amendment 10). Fixed 16 entries of
// (channel, note, velocity, serial); last-note priority = highest serial.
// Duplicate note-on replaces the entry (fresh serial); overflow drops the
// oldest; note-off under a held sustain pedal keeps the entry until the pedal
// lifts; All-Notes-Off / All-Sound-Off clear everything. Held-note return uses
// the returned note's ORIGINAL velocity — the caller decides whether that
// return retriggers (Retrig mode) or is a pure legato transition.
class NoteStack
{
public:
    struct Entry
    {
        int      channel = 0;
        int      note = -1;
        float    velocity = 0.0f;
        uint64_t serial = 0;        // 64-bit: never wraps in practice
        bool     held = false;      // physically held (false = pedal-sustained)
    };

    void noteOn (int channel, int note, float velocity) noexcept
    {
        // Duplicate replaces in place (fresh serial => becomes the top note).
        for (auto& e : entries)
            if (e.note == note && e.channel == channel)
            {
                e.velocity = velocity;
                e.serial = ++serialCounter;
                e.held = true;
                return;
            }

        Entry* slot = nullptr;
        for (auto& e : entries)
            if (e.note < 0) { slot = &e; break; }

        if (slot == nullptr)
        {
            // Overflow: drop the oldest entry.
            slot = &entries[0];
            for (auto& e : entries)
                if (e.serial < slot->serial)
                    slot = &e;
        }
        *slot = { channel, note, velocity, ++serialCounter, true };
    }

    void noteOff (int channel, int note) noexcept
    {
        for (auto& e : entries)
            if (e.note == note && e.channel == channel)
            {
                if (sustainDown)
                    e.held = false;   // parked until the pedal lifts
                else
                    e.note = -1;
                return;
            }
    }

    void setSustain (bool down) noexcept
    {
        sustainDown = down;
        if (! down)
            for (auto& e : entries)
                if (e.note >= 0 && ! e.held)
                    e.note = -1;
    }

    void clear() noexcept
    {
        for (auto& e : entries)
            e.note = -1;
        sustainDown = false;
    }

    // Highest-serial (most recent) live entry, or nullptr when empty.
    const Entry* top() const noexcept
    {
        const Entry* best = nullptr;
        for (auto& e : entries)
            if (e.note >= 0 && (best == nullptr || e.serial > best->serial))
                best = &e;
        return best;
    }

private:
    std::array<Entry, 16> entries;
    uint64_t serialCounter = 0;
    bool sustainDown = false;
};

} // namespace bass
