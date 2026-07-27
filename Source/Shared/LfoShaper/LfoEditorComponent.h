#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "LfoEngine.h"

namespace lfo
{
// Drawable shape editor: click = add point, drag = move, double-click =
// delete, vertical drag on a segment = curvature, right-click = shape presets
// and grid. A playhead animates at the audio thread's actual phase.
class LfoEditorComponent : public juce::Component, private juce::Timer
{
public:
    LfoEditorComponent (LfoShapeStore& storeRef, int slotIndex, LfoPlayer& playerRef,
                        juce::Colour accentColour)
        : store (storeRef), slot (slotIndex), player (playerRef), accent (accentColour)
    {
        setOpaque (false);
        startTimerHz (30);
    }

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

private:
    void timerCallback() override { repaint(); }

    juce::Point<float> toScreen (float t, float v) const;
    float toTime (float x) const;
    float toValue (float y) const;
    float snap (float t) const;
    int   hitPoint (juce::Point<float> pos) const;
    void  showMenu();

    LfoShapeStore& store;
    const int slot;
    LfoPlayer& player;
    juce::Colour accent;

    int dragPoint = -1;       // index being dragged, or -1
    int curveSegment = -1;    // segment whose curvature is being dragged
    float dragStartCurve = 0.0f;
    int dragStartY = 0;
};

} // namespace lfo
