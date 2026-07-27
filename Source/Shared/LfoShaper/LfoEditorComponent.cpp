#include "LfoEditorComponent.h"

namespace lfo
{
static constexpr float pad = 8.0f;

juce::Point<float> LfoEditorComponent::toScreen (float t, float v) const
{
    const auto b = getLocalBounds().toFloat().reduced (pad);
    return { b.getX() + t * b.getWidth(), b.getBottom() - v * b.getHeight() };
}
float LfoEditorComponent::toTime (float x) const
{
    const auto b = getLocalBounds().toFloat().reduced (pad);
    return juce::jlimit (0.0f, 1.0f, (x - b.getX()) / b.getWidth());
}
float LfoEditorComponent::toValue (float y) const
{
    const auto b = getLocalBounds().toFloat().reduced (pad);
    return juce::jlimit (0.0f, 1.0f, (b.getBottom() - y) / b.getHeight());
}
float LfoEditorComponent::snap (float t) const
{
    const int g = store.getShape (slot).gridDivisions;
    return g > 0 ? std::round (t * (float) g) / (float) g : t;
}

int LfoEditorComponent::hitPoint (juce::Point<float> pos) const
{
    const auto& shape = store.getShape (slot);
    for (int i = 0; i < (int) shape.points.size(); ++i)
        if (toScreen (shape.points[(size_t) i].time, shape.points[(size_t) i].value)
                .getDistanceFrom (pos) < 9.0f)
            return i;
    return -1;
}

void LfoEditorComponent::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    g.setColour (juce::Colour (0xcc0c141f));
    g.fillRoundedRectangle (b, 6.0f);
    g.setColour (juce::Colour (0x33395a7a));
    g.drawRoundedRectangle (b.reduced (0.5f), 6.0f, 1.0f);

    const auto& shape = store.getShape (slot);

    if (shape.gridDivisions > 0)
    {
        g.setColour (juce::Colours::white.withAlpha (0.05f));
        for (int i = 1; i < shape.gridDivisions; ++i)
        {
            const float x = toScreen ((float) i / (float) shape.gridDivisions, 0.0f).x;
            g.drawVerticalLine ((int) x, pad, b.getHeight() - pad);
        }
    }
    g.setColour (juce::Colours::white.withAlpha (0.07f));
    g.drawHorizontalLine ((int) toScreen (0.0f, 0.5f).y, pad, b.getWidth() - pad);

    // Curve
    juce::Path path;
    for (int i = 0; i <= 256; ++i)
    {
        const float t = (float) i / 256.0f;
        const auto p = toScreen (t, shape.evaluate (t));
        i == 0 ? path.startNewSubPath (p) : path.lineTo (p);
    }
    g.setColour (accent.withAlpha (0.25f));
    g.strokePath (path, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved));
    g.setColour (accent);
    g.strokePath (path, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved));

    // Points
    for (auto& p : shape.points)
    {
        const auto s = toScreen (p.time, p.value);
        g.setColour (juce::Colour (0xff101823));
        g.fillEllipse (s.x - 5.0f, s.y - 5.0f, 10.0f, 10.0f);
        g.setColour (accent);
        g.drawEllipse (s.x - 5.0f, s.y - 5.0f, 10.0f, 10.0f, 1.6f);
    }

    // Playhead at the audio thread's actual phase
    const float ph = juce::jlimit (0.0f, 1.0f, player.displayPhase());
    const float x = toScreen (ph, 0.0f).x;
    g.setColour (accent.withAlpha (0.6f));
    g.drawVerticalLine ((int) x, pad, b.getHeight() - pad);
    const auto dot = toScreen (ph, shape.evaluate (ph));
    g.fillEllipse (dot.x - 3.5f, dot.y - 3.5f, 7.0f, 7.0f);
}

void LfoEditorComponent::mouseDown (const juce::MouseEvent& e)
{
    dragPoint = -1;
    curveSegment = -1;

    if (e.mods.isPopupMenu())
    {
        showMenu();
        return;
    }

    auto shape = store.getShape (slot);
    const int hit = hitPoint (e.position);
    if (hit >= 0)
    {
        dragPoint = hit;
        return;
    }

    // Near the curve but not a point -> curvature drag for that segment.
    const float t = toTime (e.position.x);
    const float curveY = toScreen (t, shape.evaluate (t)).y;
    if (std::abs (curveY - e.position.y) < 10.0f)
    {
        for (size_t i = 1; i < shape.points.size(); ++i)
            if (t <= shape.points[i].time)
            {
                curveSegment = (int) i - 1;
                dragStartCurve = shape.points[i - 1].curve;
                dragStartY = e.y;
                return;
            }
        return;
    }

    // Empty space -> add a point (respecting the cap).
    if ((int) shape.points.size() >= LfoShape::maxPoints)
        return;
    LfoPoint np { snap (t), toValue (e.position.y), 0.0f };
    auto it = std::upper_bound (shape.points.begin(), shape.points.end(), np,
                                [] (const LfoPoint& a, const LfoPoint& b) { return a.time < b.time; });
    dragPoint = (int) std::distance (shape.points.begin(), it);
    shape.points.insert (it, np);
    store.setShape (slot, std::move (shape));
}

void LfoEditorComponent::mouseDrag (const juce::MouseEvent& e)
{
    auto shape = store.getShape (slot);

    if (curveSegment >= 0 && curveSegment < (int) shape.points.size() - 1)
    {
        shape.points[(size_t) curveSegment].curve =
            juce::jlimit (-1.0f, 1.0f, dragStartCurve + (float) (e.y - dragStartY) * 0.01f);
        store.setShape (slot, std::move (shape));
        return;
    }

    if (dragPoint < 0 || dragPoint >= (int) shape.points.size())
        return;

    auto& p = shape.points[(size_t) dragPoint];
    p.value = toValue (e.position.y);
    const bool endpoint = dragPoint == 0 || dragPoint == (int) shape.points.size() - 1;
    if (! endpoint)
    {
        const float lo = shape.points[(size_t) dragPoint - 1].time + 0.005f;
        const float hi = shape.points[(size_t) dragPoint + 1].time - 0.005f;
        p.time = juce::jlimit (lo, hi, snap (toTime (e.position.x)));
    }
    store.setShape (slot, std::move (shape));
}

void LfoEditorComponent::mouseDoubleClick (const juce::MouseEvent& e)
{
    auto shape = store.getShape (slot);
    const int hit = hitPoint (e.position);
    if (hit > 0 && hit < (int) shape.points.size() - 1)   // endpoints undeletable
    {
        shape.points.erase (shape.points.begin() + hit);
        store.setShape (slot, std::move (shape));
    }
}

void LfoEditorComponent::showMenu()
{
    juce::PopupMenu shapes;
    shapes.addItem (1, "Sine");
    shapes.addItem (2, "Triangle");
    shapes.addItem (3, "Saw Up");
    shapes.addItem (4, "Saw Down");
    shapes.addItem (5, "Square");
    shapes.addItem (6, "Random Steps x8");
    shapes.addItem (7, "Random Steps x16");

    juce::PopupMenu grid;
    const int current = store.getShape (slot).gridDivisions;
    for (auto [gid, div] : { std::pair { 10, 0 }, { 11, 4 }, { 12, 8 }, { 13, 16 }, { 14, 32 } })
        grid.addItem (gid, div == 0 ? juce::String ("Off") : juce::String (div), true, current == div);

    juce::PopupMenu m;
    m.addSubMenu ("Shape", shapes);
    m.addSubMenu ("Grid snap", grid);

    // SafePointer: the menu callback is asynchronous and an engine switch can
    // destroy this editor (with its overlay) before selection (audit fix 2).
    juce::Component::SafePointer<LfoEditorComponent> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe] (int r)
    {
        if (safe == nullptr || r == 0) return;
        auto& self = *safe;
        auto shape = self.store.getShape (self.slot);
        juce::Random rng ((juce::int64) juce::Time::getMillisecondCounter());
        switch (r)
        {
            case 1: shape = lfo::LfoShape::sine(); break;
            case 2: shape = lfo::LfoShape::triangle(); break;
            case 3: shape = lfo::LfoShape::sawUp(); break;
            case 4: shape = lfo::LfoShape::sawDown(); break;
            case 5: shape = lfo::LfoShape::square(); break;
            case 6: shape = lfo::LfoShape::randomSteps (8, rng); break;
            case 7: shape = lfo::LfoShape::randomSteps (16, rng); break;
            case 10: shape.gridDivisions = 0; break;
            case 11: shape.gridDivisions = 4; break;
            case 12: shape.gridDivisions = 8; break;
            case 13: shape.gridDivisions = 16; break;
            case 14: shape.gridDivisions = 32; break;
            default: return;
        }
        self.store.setShape (self.slot, std::move (shape));
    });
}

} // namespace lfo
