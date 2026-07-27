#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "FogLookAndFeel.h"

namespace fog
{
class FogbankProcessor;

// Full-window background: the output waveform rendered as layered translucent
// "fog" curves that bloom and linger (slow exponential decay of past frames),
// over a deep vertical gradient. Painted behind all panels at ~30 fps.
class FogVisualizer : public juce::Component, private juce::Timer
{
public:
    explicit FogVisualizer (FogbankProcessor& p);
    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;

    FogbankProcessor& processor;
    static constexpr int numPoints = 256;
    std::array<float, numPoints> current {};
    std::array<float, numPoints> trail {};
    float energy = 0.0f;
};

} // namespace fog
