// Offline stress harness: every factory preset x extreme notes x max HOLLOW,
// rendered for several seconds plus release tail. Asserts no NaN/Inf anywhere
// and a sane output ceiling. Exit code 0 = pass.

#include "../Source/PluginProcessor.h"
#include <iostream>

using namespace fog;

static bool runCase (FogbankProcessor& proc, const juce::String& engineId, int presetIndex,
                     int midiNote, bool extreme, juce::String& failure)
{
    constexpr double fs = 48000.0;
    constexpr int block = 64;   // Live-style small buffers

    proc.presets.applyPreset (engineId, presetIndex);

    // Select the engine under test before prepareToPlay (block-quantized
    // selector; prepare latches it directly).
    if (auto* eng = proc.apvts.getParameter ("host_engine"))
        eng->setValueNotifyingHost (engineId == "bass" ? 1.0f : 0.0f);

    if (extreme)
    {
        auto setMax = [&] (const char* macroId)
        {
            if (auto* p = proc.apvts.getParameter (macroId))
                p->setValueNotifyingHost (1.0f);
        };
        if (engineId == "fog")
            setMax (id::macHollow);
        else
        {
            setMax (bass::id::macWeight);    // now also pushes rumble >= 0.55
            setMax (bass::id::macCrunch);
            setMax (bass::id::rumble);       // rumble comb at 100 %
        }
    }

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
    if (midiNote == 36 && peak < 1.0e-4f)   // a silent engine must not pass
    {
        failure = "engine produced silence at C2";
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
        failure = "still audible after switch (Undertow was sent no notes)";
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

// Host-block-size robustness: prepare at 512, then feed blocks of 1 / 17 / 64
// / 480 samples plus an OVERSIZED 2048-sample block (exercising the shell's
// internal chunking). Asserts finite output, the limiter ceiling, and
// audibility for both engines.
static bool runBlockSizeCases (juce::String& failure)
{
    constexpr double fs = 48000.0;
    const int sizes[] = { 1, 17, 64, 480, 2048 };

    for (const char* engineId : { "fog", "bass" })
        for (const int size : sizes)
        {
            FogbankProcessor proc;
            proc.presets.applyPreset (engineId, 0);
            if (auto* eng = proc.apvts.getParameter ("host_engine"))
                eng->setValueNotifyingHost (engineId[0] == 'b' ? 1.0f : 0.0f);
            proc.prepareToPlay (fs, 512);

            juce::AudioBuffer<float> buffer (2, size);
            juce::MidiBuffer midi;
            const int totalBlocks = (int) (fs * 1.5 / size) + 1;
            const int offBlock = (int) (fs * 1.0 / size);
            float peak = 0.0f;

            for (int b = 0; b < totalBlocks; ++b)
            {
                midi.clear();
                if (b == 0)
                    midi.addEvent (juce::MidiMessage::noteOn (1, 36, (juce::uint8) 100),
                                   juce::jmin (size - 1, 3));
                if (b == offBlock)
                    midi.addEvent (juce::MidiMessage::noteOff (1, 36), 0);
                proc.processBlock (buffer, midi);
                for (int ch = 0; ch < 2; ++ch)
                {
                    const float* d = buffer.getReadPointer (ch);
                    for (int i = 0; i < size; ++i)
                    {
                        if (! std::isfinite (d[i]))
                        {
                            failure = juce::String (engineId) + " block size " + juce::String (size)
                                    + ": non-finite at block " + juce::String (b);
                            return false;
                        }
                        peak = juce::jmax (peak, std::abs (d[i]));
                    }
                }
            }
            if (peak > 2.05f)
            {
                failure = juce::String (engineId) + " block size " + juce::String (size)
                        + ": peak " + juce::String (peak, 3) + " over ceiling";
                return false;
            }
            if (peak < 1.0e-4f)
            {
                failure = juce::String (engineId) + " block size " + juce::String (size) + ": silent";
                return false;
            }
        }
    return true;
}

// A note arriving AFTER the fade-out boundary inside the same host block must
// reach the incoming engine (segmented transitions, audit fix 3).
static bool runMidiAcrossFadeCase (juce::String& failure)
{
    constexpr double fs = 48000.0;
    constexpr int block = 512;   // fadeOut = 240 samples < one block

    FogbankProcessor proc;
    proc.presets.applyPreset ("fog", 0);
    proc.prepareToPlay (fs, block);

    auto* engineParam = proc.apvts.getParameter ("host_engine");
    juce::AudioBuffer<float> buffer (2, block);
    juce::MidiBuffer midi;

    // A few blocks of Fogbank holding a note.
    for (int b = 0; b < 8; ++b)
    {
        midi.clear();
        if (b == 0)
            midi.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 0);
        proc.processBlock (buffer, midi);
    }

    // Switch to Undertow; the same block carries a note at sample 400 —
    // past the 240-sample fade-out, i.e. inside the new engine's fade-in.
    engineParam->setValueNotifyingHost (1.0f);
    midi.clear();
    midi.addEvent (juce::MidiMessage::noteOn (1, 36, (juce::uint8) 100), 400);
    proc.processBlock (buffer, midi);

    float mag = 0.0f;
    for (int b = 0; b < 30; ++b)
    {
        midi.clear();
        proc.processBlock (buffer, midi);
        for (int ch = 0; ch < 2; ++ch)
        {
            const float* d = buffer.getReadPointer (ch);
            for (int i = 0; i < block; ++i)
            {
                if (! std::isfinite (d[i])) { failure = "non-finite across fade"; return false; }
                if (b > 10)
                    mag = juce::jmax (mag, std::abs (d[i]));
            }
        }
    }
    if (mag < 1.0e-4f)
    {
        failure = "note sent during the fade never reached the incoming engine";
        return false;
    }
    return true;
}

// Full state save -> load round-trip: parameter values and drawn LFO shapes
// must survive into a fresh processor.
static bool runStateRoundTrip (juce::String& failure)
{
    auto setPlain = [] (FogbankProcessor& p, const char* paramId, float plain)
    {
        auto* param = p.apvts.getParameter (paramId);
        param->setValueNotifyingHost (param->convertTo0to1 (plain));
    };

    FogbankProcessor a;
    setPlain (a, id::fltCutoff, 1234.0f);
    setPlain (a, bass::id::driveDb, 21.0f);
    a.lfoStore.setShape (0, lfo::LfoShape::sawUp());   // fog_lfo1: drawn ramp

    juce::MemoryBlock state;
    a.getStateInformation (state);

    FogbankProcessor b;
    b.setStateInformation (state.getData(), (int) state.getSize());

    auto plain = [] (FogbankProcessor& p, const char* paramId)
    {
        auto* param = p.apvts.getParameter (paramId);
        return param->convertFrom0to1 (param->getValue());
    };
    if (std::abs (plain (b, id::fltCutoff) - 1234.0f) > 2.0f)
    {
        failure = "fog cutoff did not survive the round-trip";
        return false;
    }
    if (std::abs (plain (b, bass::id::driveDb) - 21.0f) > 0.1f)
    {
        failure = "bass drive did not survive the round-trip";
        return false;
    }
    const auto& shape = b.lfoStore.getShape (0);
    if (shape.points.size() != 2
        || std::abs (shape.points.front().value - 0.0f) > 1.0e-3f
        || std::abs (shape.points.back().value - 1.0f) > 1.0e-3f)
    {
        failure = "drawn LFO shape did not survive the round-trip";
        return false;
    }
    return true;
}

int main()
{
    juce::ScopedJuceInitialiser_GUI juceInit;

    FogbankProcessor proc;
    const int notes[] = { 12, 36, 60, 96, 120 };

    int failures = 0;
    for (const char* engineId : { "fog", "bass" })
    {
        const auto names = proc.presets.getNamesForEngine (engineId);
        for (int p = 0; p < names.size(); ++p)
            for (const int note : notes)
                for (const bool extreme : { false, true })
                {
                    juce::String why;
                    if (! runCase (proc, engineId, p, note, extreme, why))
                    {
                        ++failures;
                        std::cout << "FAIL  [" << engineId << "] " << names[p] << "  note " << note
                                  << (extreme ? "  MACROS=1  " : "  ") << why << "\n";
                    }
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
    {
        juce::String why;
        if (! runBlockSizeCases (why))
        {
            ++failures;
            std::cout << "FAIL  block-sizes  " << why << "\n";
        }
    }
    {
        juce::String why;
        if (! runMidiAcrossFadeCase (why))
        {
            ++failures;
            std::cout << "FAIL  midi-across-fade  " << why << "\n";
        }
    }
    {
        juce::String why;
        if (! runStateRoundTrip (why))
        {
            ++failures;
            std::cout << "FAIL  state-round-trip  " << why << "\n";
        }
    }

    std::cout << (failures == 0 ? "ALL STRESS CASES PASSED" : "FAILURES: " + std::to_string (failures)) << "\n";
    return failures == 0 ? 0 : 1;
}
