#pragma once
#include <cmath>
#include <algorithm>

// Envelope shapes. A value of 1 means full level, 0 means fully ducked.
// Every shape is a table of N points over one cycle (0..1).
namespace shapes
{
    constexpr int N = 512;
    constexpr int numPresets = 16;
    constexpr int numCustom = 4;
    constexpr int total = numPresets + numCustom;
    constexpr float minZone = 0.02f;

    inline const char* presetName (int i)
    {
        static const char* names[numPresets] = {
            "Classic S", "Tight S", "Fast Release", "Late Release",
            "Linear", "Short Pump", "Long Pump", "Hold & Snap",
            "Soft Duck", "Quick Bounce", "Smooth Step", "Long Tail",
            "Late Steep", "Gate", "Pluck", "Half Duck" };
        return names[std::clamp (i, 0, numPresets - 1)];
    }

    namespace curve
    {
        inline float smooth (float x)   { return x * x * (3.0f - 2.0f * x); }
        inline float smoother (float x) { return x * x * x * (x * (6.0f * x - 15.0f) + 10.0f); }
        inline float sig (float x, float k)
        {
            auto l = [k] (float v) { return 1.0f / (1.0f + std::exp (-k * (v - 0.5f))); };
            return (l (x) - l (0.0f)) / (l (1.0f) - l (0.0f));
        }
        inline float expo (float x, float k) { return (1.0f - std::exp (-k * x)) / (1.0f - std::exp (-k)); }
        inline float cosine (float x) { return 0.5f - 0.5f * std::cos (x * 3.14159265f); }
    }

    inline float presetFormula (int id, float u)
    {
        auto seg = [u] (float v0, float a, float b, auto fn)
        {
            if (u <= a) return v0;
            if (u >= b) return 1.0f;
            return v0 + (1.0f - v0) * fn ((u - a) / (b - a));
        };
        using namespace curve;
        switch (id)
        {
            case 0:  return seg (0.0f, 0.12f, 0.55f, smooth);
            case 1:  return seg (0.0f, 0.25f, 0.50f, [] (float x) { return sig (x, 10.0f); });
            case 2:  return seg (0.0f, 0.02f, 0.55f, [] (float x) { return expo (x, 5.0f); });
            case 3:  return seg (0.0f, 0.10f, 0.60f, [] (float x) { return std::pow (x, 2.5f); });
            case 4:  return seg (0.0f, 0.00f, 0.50f, [] (float x) { return x; });
            case 5:  return seg (0.0f, 0.04f, 0.28f, smooth);
            case 6:  return seg (0.0f, 0.15f, 0.90f, smooth);
            case 7:  return seg (0.0f, 0.45f, 0.55f, smoother);
            case 8:  return seg (0.4f, 0.05f, 0.55f, smooth);
            case 9:  return seg (0.0f, 0.00f, 0.35f, [] (float x) { return std::sqrt (x); });
            case 10: return seg (0.0f, 0.08f, 0.75f, smoother);
            case 11: return seg (0.0f, 0.00f, 0.85f, [] (float x) { return 1.0f - std::pow (1.0f - x, 3.0f); });
            case 12: return seg (0.0f, 0.55f, 0.72f, [] (float x) { return sig (x, 12.0f); });
            case 13: return seg (0.0f, 0.30f, 0.32f, [] (float x) { return x; });
            case 14: return seg (0.0f, 0.00f, 0.14f, cosine);
            case 15: return seg (0.5f, 0.10f, 0.50f, smooth);
            default: return 1.0f;
        }
    }

    struct PresetTables
    {
        float t[numPresets][N];
        PresetTables()
        {
            for (int s = 0; s < numPresets; ++s)
                for (int i = 0; i < N; ++i)
                    t[s][i] = presetFormula (s, (float) i / (float) (N - 1));
        }
    };

    inline const PresetTables& presets() { static const PresetTables p; return p; }

    template <typename Table>
    inline float lookup (const Table& tbl, float u)
    {
        const float pos = std::clamp (u, 0.0f, 1.0f) * (float) (N - 1);
        const int i = std::min ((int) pos, N - 2);
        const float f = pos - (float) i;
        const float a = (float) tbl[i], b = (float) tbl[i + 1];
        return a + (b - a) * f;
    }

    // Maps a cycle position t to a position u in the shape, so that the shape's
    // moving part [a, b] lands on the zone [zs, ze]; the parts before and after stretch to fit.
    inline float warp (float t, float zs, float ze, float a, float b)
    {
        if (t < zs) return zs > 0.0f ? a * (t / zs) : a;
        if (t <= ze) return a + (b - a) * ((t - zs) / std::max (1.0e-6f, ze - zs));
        return ze < 1.0f ? b + (1.0f - b) * ((t - ze) / (1.0f - ze)) : b;
    }

    // Finds where the shape actually moves: from the first point that leaves its start level
    // to the last point before it settles at its end level.
    template <typename Table>
    inline void findZone (const Table& tbl, float& a, float& b)
    {
        float lo = 1.0f, hi = 0.0f;
        for (int i = 0; i < N; ++i) { lo = std::min (lo, (float) tbl[i]); hi = std::max (hi, (float) tbl[i]); }
        const float tol = std::max (0.002f, (hi - lo) * 0.02f);
        const float v0 = (float) tbl[0], v1 = (float) tbl[N - 1];
        int ia = 0, ib = N - 1;
        while (ia < N - 1 && std::abs ((float) tbl[ia] - v0) <= tol) ++ia;
        while (ib > 0 && std::abs ((float) tbl[ib] - v1) <= tol) --ib;
        if (ia >= N - 1 || ib <= 0 || ib <= ia) { a = 0.0f; b = 1.0f; return; }
        a = (float) std::max (0, ia - 1) / (float) (N - 1);
        b = (float) std::min (N - 1, ib + 1) / (float) (N - 1);
        if (b - a < minZone)
        {
            const float c = 0.5f * (a + b);
            a = std::clamp (c - minZone * 0.5f, 0.0f, 1.0f - minZone);
            b = a + minZone;
        }
    }
}
