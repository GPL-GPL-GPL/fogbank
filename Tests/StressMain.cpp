// Offline stress harness: every factory preset x extreme notes x max HOLLOW,
// rendered for several seconds plus release tail. Asserts no NaN/Inf anywhere
// and a sane output ceiling. Exit code 0 = pass.

#include "../Source/PluginProcessor.h"
#include <iostream>

using namespace fog;

static bool runCase (FogbankProcessor& proc, int presetIndex, int midiNote,
                     bool maxHollow, juce::String& failure)
{
    constexpr double fs = 48000.0;
    constexpr int block = 64;   // Live-style small buffers

    proc.presets.applyPreset ("fog", presetIndex);
    if (maxHollow)
        if (auto* p = proc.apvts.getParameter (id::macHollow))
            p->setValueNotifyingHost (1.0f);

    proc.prepareToPlay (fs, block);

    juce::AudioBuffer<float> buffer (2, block);
    juce::MidiBuffer midi;

    const int holdBlocks = (int) (fs * 4.0 / block);
    const int tailBlocks = (int) (fs * 6.0 / block);
    float peak = 0.0f;

    for (int b = 0; b < holdBlocks + tailBlocks; ++b)
    {
        midi.clear();
        if (b == 0)
        {
            midi.addEvent (juce::MidiMessage::noteOn (1, midiNote, (juce::uint8) 100), 0);
            midi.addEvent (juce::MidiMessage::noteOn (1, midiNote + 7, (juce::uint8) 100), 1);
        }
        if (b == holdBlocks)
        {
            midi.addEvent (juce::MidiMessage::noteOff (1, midiNote), 0);
            midi.addEvent (juce::MidiMessage::noteOff (1, midiNote + 7), 0);
        }

        proc.processBlock (buffer, midi);

        for (int ch = 0; ch < 2; ++ch)
        {
            const float* d = buffer.getReadPointer (ch);
            for (int i = 0; i < block; ++i)
            {
                if (! std::isfinite (d[i]))
                {
                    failure = "non-finite sample at block " + juce::String (b);
                    return false;
                }
                peak = juce::jmax (peak, std::abs (d[i]));
            }
        }
    }

    if (peak > 2.05f)   // soft limiter ceiling is 2.0 (+6 dBFS)
    {
        failure = "peak " + juce::String (peak, 3) + " exceeds limiter ceiling";
        return false;
    }
    return true;
}

// Engine-switch robustness: switch mid-note, then flap the selector every
// block. Asserts finite output throughout and silence shortly after switching
// to the (stub) Undertow engine.
static bool runSwitchCases (juce::String& failure)
{
    constexpr double fs = 48000.0;
    constexpr int block = 64;

    FogbankProcessor proc;
    proc.presets.applyPreset ("fog", 0);
    proc.prepareToPlay (fs, block);

    auto* engineParam = proc.apvts.getParameter ("host_engine");
    juce::AudioBuffer<float> buffer (2, block);
    juce::MidiBuffer midi;

    auto processOne = [&] (int blockIndex) -> bool
    {
        midi.clear();
        if (blockIndex == 0)
            midi.addEvent (juce::MidiMessage::noteOn (1, 48, (juce::uint8) 100), 0);
        proc.processBlock (buffer, midi);
        for (int ch = 0; ch < 2; ++ch)
        {
            const float* d = buffer.getReadPointer (ch);
            for (int i = 0; i < block; ++i)
                if (! std::isfinite (d[i]))
                    return false;
        }
        return true;
    };

    // Switch to Undertow mid-note; expect finite output and eventual silence.
    for (int b = 0; b < 400; ++b)
    {
        if (b == 20)
            engineParam->setValueNotifyingHost (1.0f);
        if (! processOne (b)) { failure = "non-finite during switch"; return false; }
    }
    if (buffer.getMagnitude (0, block) > 1.0e-6f)
    {
        failure = "old engine still audible after switch to silent stub";
        return false;
    }

    // Flap the selector every block while playing.
    engineParam->setValueNotifyingHost (0.0f);
    for (int b = 0; b < 300; ++b)
    {
        engineParam->setValueNotifyingHost ((b & 1) ? 1.0f : 0.0f);
        midi.clear();
        if (b % 16 == 0)
            midi.addEvent (juce::MidiMessage::noteOn (1, 40 + (b % 24), (juce::uint8) 100), 0);
        proc.processBlock (buffer, midi);
        for (int ch = 0; ch < 2; ++ch)
        {
            const float* d = buffer.getReadPointer (ch);
            for (int i = 0; i < block; ++i)
                if (! std::isfinite (d[i])) { failure = "non-finite during selector flap"; return false; }
        }
    }
    return true;
}

int main()
{
    juce::ScopedJuceInitialiser_GUI juceInit;

    FogbankProcessor proc;
    const auto names = proc.presets.getNamesForEngine ("fog");
    const int notes[] = { 12, 36, 60, 96, 120 };

    int failures = 0;
    for (int p = 0; p < names.size(); ++p)
        for (const int note : notes)
            for (const bool hollow : { false, true })
            {
                juce::String why;
                if (! runCase (proc, p, note, hollow, why))
                {
                    ++failures;
                    std::cout << "FAIL  " << names[p] << "  note " << note
                              << (hollow ? "  HOLLOW=1  " : "  ") << why << "\n";
                }
            }

    {
        juce::String why;
        if (! runSwitchCases (why))
        {
            ++failures;
            std::cout << "FAIL  engine-switch  " << why << "\n";
        }
    }

    std::cout << (failures == 0 ? "ALL STRESS CASES PASSED" : "FAILURES: " + std::to_string (failures)) << "\n";
    return failures == 0 ? 0 : 1;
}
