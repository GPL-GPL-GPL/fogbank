#pragma once

#include <juce_dsp/juce_dsp.h>
#include <vector>

namespace fog
{
// 3-tap Solina-style ensemble chorus. Base delays 12/17/23 ms, one sine LFO
// per tap at phases 0/120/240 degrees, right channel phase-inverted; depth up
// to 8 ms with fractional (linear-interp) reads. juce::dsp::Chorus is a
// single-voice chorus and too thin for "lush" — hence hand-rolled.
class EnsembleChorus
{
public:
    void prepare (double sampleRate, int maxBlockSize);
    void reset();
    void setParams (float rateHz, float depth01, float mix01);
    void process (juce::AudioBuffer<float>& buffer);

private:
    static constexpr float baseDelaysMs[3] = { 12.0f, 17.0f, 23.0f };

    std::vector<float> line[2];
    uint32_t mask = 0, writeIdx = 0;
    uint32_t valid = 0;          // samples written since last reset (logical clear)
    float lfoPhase = 0.0f;
    float rate = 0.4f, depthSm = 0.0f, mixSm = 0.3f;
    float depthTarget = 0.45f, mixTarget = 0.3f;
    float smooth = 0.001f;
    double fs = 48000.0;
};

} // namespace fog
