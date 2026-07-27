#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

// Value-text formatters shared by all engines' parameter layouts. Shown in
// knob popups and host automation lanes.
namespace pf
{
inline juce::NormalisableRange<float> logRange (float lo, float hi, float mid)
{
    juce::NormalisableRange<float> r (lo, hi);
    r.setSkewForCentre (mid);
    return r;
}

inline juce::AudioParameterFloatAttributes fmt (juce::String (*f) (float))
{
    return juce::AudioParameterFloatAttributes().withStringFromValueFunction (
        [f] (float v, int) { return f (v); });
}

inline juce::String msText (float v)
{
    return v < 1000.0f ? juce::String ((int) std::round (v)) + " ms"
                       : juce::String (v / 1000.0f, 2) + " s";
}
inline juce::String hzText (float v)
{
    return v < 1000.0f ? juce::String (v, v < 10.0f ? 2 : 0) + " Hz"
                       : juce::String (v / 1000.0f, 2) + " kHz";
}
inline juce::String pctText (float v)   { return juce::String ((int) std::round (v)) + " %"; }
inline juce::String pct01Text (float v) { return juce::String ((int) std::round (v * 100.0f)) + " %"; }
inline juce::String dbText (float v)    { return (v > 0 ? "+" : "") + juce::String (v, 1) + " dB"; }
// For -60..+12 output gains: the range bottom reads as true silence.
inline juce::String dbInfText (float v) { return v <= -59.95f ? juce::String ("-inf dB") : dbText (v); }
inline juce::String centsText (float v) { return (v > 0 ? "+" : "") + juce::String (v, 1) + " ct"; }
inline juce::String semisText (float v) { return (v > 0 ? "+" : "") + juce::String (v, 1) + " st"; }

} // namespace pf
