#include "FogVisualizer.h"
#include "../PluginProcessor.h"

namespace fog
{
FogVisualizer::FogVisualizer (FogbankProcessor& p) : processor (p)
{
    setInterceptsMouseClicks (false, false);
    startTimerHz (30);
}

void FogVisualizer::timerCallback()
{
    std::array<float, 1024> raw {};
    processor.scope.snapshot (raw.data(), (int) raw.size());

    float e = 0.0f;
    for (int i = 0; i < numPoints; ++i)
    {
        // Average 4 scope samples per point, lightly smoothed across frames.
        float v = 0.25f * (raw[(size_t) i * 4] + raw[(size_t) i * 4 + 1]
                         + raw[(size_t) i * 4 + 2] + raw[(size_t) i * 4 + 3]);
        v = juce::jlimit (-1.5f, 1.5f, v);
        current[(size_t) i] += 0.55f * (v - current[(size_t) i]);
        trail[(size_t) i] = juce::jmax (std::abs (current[(size_t) i]), trail[(size_t) i] * 0.94f);
        e += trail[(size_t) i];
    }
    energy += 0.2f * (e / (float) numPoints - energy);
    repaint();
}

void FogVisualizer::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();

    juce::ColourGradient grad (juce::Colour (0xff0c1420), b.getCentreX(), b.getY(),
                               juce::Colour (0xff07090e), b.getCentreX(), b.getBottom(), false);
    grad.addColour (0.45, juce::Colour (0xff0a111c));
    g.setGradientFill (grad);
    g.fillAll();

    const float midY = b.getCentreY();
    const float amp = b.getHeight() * 0.28f;
    auto xAt = [&] (int i) { return b.getX() + b.getWidth() * (float) i / (float) (numPoints - 1); };

    // Fog bloom: the |signal| trail as a soft filled band around the midline.
    {
        juce::Path band;
        band.startNewSubPath (xAt (0), midY);
        for (int i = 0; i < numPoints; ++i)
            band.lineTo (xAt (i), midY - trail[(size_t) i] * amp);
        for (int i = numPoints - 1; i >= 0; --i)
            band.lineTo (xAt (i), midY + trail[(size_t) i] * amp);
        band.closeSubPath();

        const float glow = juce::jlimit (0.0f, 1.0f, energy * 2.5f);
        g.setColour (colours::accent.withAlpha (0.08f + 0.16f * glow));
        g.fillPath (band);
    }

    // Live waveform, layered strokes wide->narrow for a glow effect.
    juce::Path wave;
    wave.startNewSubPath (xAt (0), midY - current[0] * amp);
    for (int i = 1; i < numPoints; ++i)
        wave.lineTo (xAt (i), midY - current[(size_t) i] * amp);

    for (auto [w, a] : { std::pair { 8.0f, 0.08f }, { 4.0f, 0.16f }, { 1.6f, 0.55f } })
    {
        g.setColour (colours::accent.withAlpha (a));
        g.strokePath (wave, juce::PathStrokeType (w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
}

} // namespace fog
