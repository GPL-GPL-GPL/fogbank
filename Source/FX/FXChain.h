#pragma once

#include <juce_dsp/juce_dsp.h>
#include "EnsembleChorus.h"
#include "../Params.h"

namespace fog
{
// Global bus:  saturation (2x oversampled tanh) -> ensemble chorus
//   -> mid/side width -> reverb -> master gain -> soft limiter (+6 dBFS
//   ceiling) -> gentle DC blocker.
class FXChain
{
public:
    void prepare (double sampleRate, int maxBlockSize);
    void reset();
    void setParams (const ParamSnapshot& p);
    void process (juce::AudioBuffer<float>& buffer);
    int  getLatencySamples() const { return (int) std::round (oversampler.getLatencyInSamples()); }

private:
    juce::dsp::Oversampling<float> oversampler { 2, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR };
    EnsembleChorus chorus;
    juce::Reverb reverb;

    float driveLin = 1.0f, makeup = 1.0f;
    float widthSm = 1.0f, widthTarget = 1.0f;
    float gainSm = 0.5f, gainTarget = 0.5f;
    float smooth = 0.001f;
    float dcState[2][2] {};
    float dcR = 0.999f;
    double fs = 48000.0;
};

} // namespace fog
