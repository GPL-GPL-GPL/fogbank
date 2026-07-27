#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include "MorphOsc.h"
#include "ExpADSR.h"
#include "CombSection.h"
#include "../Params.h"

namespace fog
{
struct FogSound : public juce::SynthesiserSound
{
    bool appliesToNote (int) override { return true; }
    bool appliesToChannel (int) override { return true; }
};

class SynthEngine;

// One voice: 3 oscillator banks (A/B with unison, C single) + noise
//   -> amp env (pre-comb, so comb tails ring after release)
//   -> fixed tanh drive -> comb section -> DC blocker (inside comb)
//   -> SVF lowpass -> output.
class Voice : public juce::SynthesiserVoice
{
public:
    explicit Voice (SynthEngine& engineRef) : engine (engineRef) {}

    void prepare (double sampleRate, int maxBlockSize, uint32_t seed);

    bool canPlaySound (juce::SynthesiserSound* s) override { return dynamic_cast<FogSound*> (s) != nullptr; }
    void startNote (int midiNote, float velocity, juce::SynthesiserSound*, int pitchWheelPos) override;
    void stopNote (float velocity, bool allowTailOff) override;
    void pitchWheelMoved (int newValue) override;
    void controllerMoved (int controllerNumber, int newValue) override;
    void renderNextBlock (juce::AudioBuffer<float>& output, int startSample, int numSamples) override;

    bool  isReleasing() const { return ampEnv.isReleasing(); }
    float currentLevel() const { return ampEnv.getLevel(); }
    juce::int64 noteOnTimestamp() const { return noteOnTime; }

    // Audio-thread hard silence: no locks, no allocation, bounded work.
    void hardStop() noexcept;

private:
    static constexpr int subBlock = 32;
    static constexpr int maxUnison = 7;

    void updateControlRate (int subLen);
    CombSection::Params makeCombParams (const ParamSnapshot& p) const;

    SynthEngine& engine;

    struct BankState
    {
        MorphOsc osc[maxUnison];
        float inc[maxUnison] {};        // per-copy phase increments (control rate)
        float panL[maxUnison] {}, panR[maxUnison] {};
        float gain = 0.0f;              // level * 1/sqrt(N)
        float wave = 2.0f;
        int   copies = 1;
        bool  active = false;
    };
    BankState banks[3];

    // Latched at note-on (design amendment: stepped params don't jump mid-note)
    struct Latched
    {
        float ratioA = 1.0f, ratioB = 1.0f, ratioC = 0.5f;
        float combRatio1 = 1.0f, combRatio2 = 1.5f;
        bool  combSeries = false;
        int   uniCount = 5;
    } latched;

    ExpADSR  ampEnv, modEnv;
    ExpDecay pitchEnv;
    DriftLFO drift;
    CombSection combs;
    juce::dsp::StateVariableTPTFilter<float> svf;

    // Pitch pipeline
    float targetNote = 60.0f, currentNote = 60.0f;
    float bendSemis = 0.0f, bendTarget = 0.0f;
    float modWheel = 0.0f;
    float smoothedFreq = 261.6f;        // single source of truth for oscs + combs
    float cutoffSmoothed = 2800.0f;
    float driftVal = 0.0f;

    float velGain = 1.0f, velCutOct = 0.0f;
    juce::int64 noteOnTime = 0;
    juce::int64 samplesSinceOn = 0;

    // Noise: white -> 80 Hz one-pole HP
    uint32_t noiseRng = 22222;
    float noiseLp = 0.0f, noiseHpCoef = 0.01f;

    float scratchL[subBlock] {}, scratchR[subBlock] {};
    double fs = 48000.0;
};

} // namespace fog
