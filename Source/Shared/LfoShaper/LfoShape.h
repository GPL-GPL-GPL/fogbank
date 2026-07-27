#pragma once

#include <juce_data_structures/juce_data_structures.h>
#include <vector>
#include <cmath>

namespace lfo
{
struct LfoPoint { float time = 0.0f, value = 0.5f, curve = 0.0f; };

// Drawable shape: <=32 breakpoints, endpoints time-locked (value movable),
// per-segment exponential bend (Serum-style).
struct LfoShape
{
    static constexpr int maxPoints = 32;
    std::vector<LfoPoint> points { { 0.0f, 0.5f, 0.0f }, { 1.0f, 0.5f, 0.0f } };
    int gridDivisions = 0;   // 0 = off

    static float bend (float u, float curve)
    {
        // (1 - e^(-k u)) / (1 - e^(-k)); expm1 + linear branch near k = 0.
        const float k = curve * 8.0f;
        if (std::abs (k) < 1.0e-3f)
            return u;
        return std::expm1 (-k * u) / std::expm1 (-k);
    }

    float evaluate (float t) const
    {
        t = juce::jlimit (0.0f, 1.0f, t);
        for (size_t i = 1; i < points.size(); ++i)
        {
            if (t <= points[i].time || i == points.size() - 1)
            {
                const auto& a = points[i - 1];
                const auto& b = points[i];
                const float span = juce::jmax (1.0e-6f, b.time - a.time);
                const float u = juce::jlimit (0.0f, 1.0f, (t - a.time) / span);
                return a.value + (b.value - a.value) * bend (u, a.curve);
            }
        }
        return points.back().value;
    }

    // ---- preset generators -------------------------------------------------
    static LfoShape sine()
    {
        LfoShape s; s.points.clear();
        for (int i = 0; i <= 16; ++i)
        {
            const float t = (float) i / 16.0f;
            s.points.push_back ({ t, 0.5f + 0.5f * std::sin (t * 6.2831853f), 0.0f });
        }
        return s;
    }
    static LfoShape triangle()
    {
        LfoShape s; s.points = { { 0.0f, 0.0f, 0.0f }, { 0.5f, 1.0f, 0.0f }, { 1.0f, 0.0f, 0.0f } };
        return s;
    }
    static LfoShape sawUp()
    {
        LfoShape s; s.points = { { 0.0f, 0.0f, 0.0f }, { 1.0f, 1.0f, 0.0f } };
        return s;
    }
    static LfoShape sawDown()
    {
        LfoShape s; s.points = { { 0.0f, 1.0f, 0.0f }, { 1.0f, 0.0f, 0.0f } };
        return s;
    }
    static LfoShape square()
    {
        LfoShape s;
        s.points = { { 0.0f, 1.0f, 0.0f }, { 0.499f, 1.0f, 0.9f }, { 0.501f, 0.0f, 0.0f }, { 1.0f, 0.0f, 0.0f } };
        return s;
    }
    static LfoShape randomSteps (int steps, juce::Random& rng)
    {
        LfoShape s; s.points.clear();
        float v = rng.nextFloat();
        for (int i = 0; i < steps; ++i)
        {
            const float t0 = (float) i / (float) steps;
            const float t1 = (float) (i + 1) / (float) steps;
            s.points.push_back ({ t0, v, 0.95f });
            if ((int) s.points.size() < maxPoints - 1)
                s.points.push_back ({ t1 - 0.002f, v, 0.0f });
            v = rng.nextFloat();
        }
        s.points.push_back ({ 1.0f, s.points.front().value, 0.0f });
        while ((int) s.points.size() > maxPoints) s.points.pop_back();
        s.points.back().time = 1.0f;
        return s;
    }

    // ---- serialization -----------------------------------------------------
    juce::ValueTree toTree (const juce::String& slotName) const
    {
        juce::ValueTree t ("SHAPE");
        t.setProperty ("slot", slotName, nullptr);
        t.setProperty ("grid", gridDivisions, nullptr);
        for (auto& p : points)
        {
            juce::ValueTree pt ("PT");
            pt.setProperty ("t", p.time, nullptr);
            pt.setProperty ("v", p.value, nullptr);
            pt.setProperty ("c", p.curve, nullptr);
            t.appendChild (pt, nullptr);
        }
        return t;
    }

    static LfoShape fromTree (const juce::ValueTree& t)
    {
        LfoShape s;
        s.points.clear();
        s.gridDivisions = (int) t.getProperty ("grid", 0);
        for (auto pt : t)
            if (pt.hasType ("PT"))
                s.points.push_back ({ (float) pt.getProperty ("t"), (float) pt.getProperty ("v"),
                                      (float) pt.getProperty ("c") });
        if (s.points.size() < 2)
            s = LfoShape();
        // Canonicalize: sorted, endpoints locked, capped.
        std::sort (s.points.begin(), s.points.end(),
                   [] (const LfoPoint& a, const LfoPoint& b) { return a.time < b.time; });
        while ((int) s.points.size() > maxPoints) s.points.pop_back();
        s.points.front().time = 0.0f;
        s.points.back().time = 1.0f;
        return s;
    }
};

} // namespace lfo
