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

    // Hardened parse (audit fix 7): serialized trees are untrusted. Bounded
    // point count, finite-value requirement, clamped ranges, whitelisted grid
    // sizes and strictly increasing point times.
    static LfoShape fromTree (const juce::ValueTree& t)
    {
        LfoShape s;
        s.points.clear();

        const int grid = (int) t.getProperty ("grid", 0);
        s.gridDivisions = (grid == 4 || grid == 8 || grid == 16 || grid == 32) ? grid : 0;

        int taken = 0;
        for (auto pt : t)
        {
            if (! pt.hasType ("PT"))
                continue;
            if (taken >= maxPoints)
                break;                                    // bounded parse
            const float tt = (float) (double) pt.getProperty ("t");
            const float vv = (float) (double) pt.getProperty ("v");
            const float cc = (float) (double) pt.getProperty ("c");
            if (! (std::isfinite (tt) && std::isfinite (vv) && std::isfinite (cc)))
                continue;                                 // reject NaN/Inf points
            s.points.push_back ({ juce::jlimit (0.0f, 1.0f, tt),
                                  juce::jlimit (0.0f, 1.0f, vv),
                                  juce::jlimit (-1.0f, 1.0f, cc) });
            ++taken;
        }

        if ((int) s.points.size() < 2)
            return LfoShape();                            // default flat shape

        // Canonicalize: sorted (all-finite -> valid ordering), STRICTLY
        // increasing times (duplicates dropped), locked endpoints.
        std::sort (s.points.begin(), s.points.end(),
                   [] (const LfoPoint& a, const LfoPoint& b) { return a.time < b.time; });
        std::vector<LfoPoint> clean;
        clean.reserve (s.points.size());
        for (auto& p : s.points)
            if (clean.empty() || p.time > clean.back().time + 1.0e-5f)
                clean.push_back (p);
        if ((int) clean.size() < 2)
            return LfoShape();
        clean.front().time = 0.0f;
        clean.back().time = 1.0f;
        const int keptGrid = s.gridDivisions;
        s.points = std::move (clean);
        s.gridDivisions = keptGrid;
        return s;
    }
};

} // namespace lfo
