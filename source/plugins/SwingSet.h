#pragma once
#include "fx/Tools.h"
#include "fx/Parts.h"

namespace msg::fx
{
// Gives a finished loop a bounce. Every second step comes a little late.
class SwingSet : public Engine
{
public:
    enum { swing, grid, straight, accent, loose, early, soft };

    static const Info& info()
    {
        static const Info i {
            "Swing Set", "Adds bounce to a loop that is already finished. Every second hit comes a little late. Your DAW must be playing at the right speed.",
            {
                { "swing", "Swing", "0 is straight like a robot. 66 is a triplet bounce. 100 is falling over.", 0, 100, 45, "%" },
                choice ("grid", "Swings the", "Which hits move. Try 1/16 first.", { "1/8 notes", "1/16 notes", "1/32 notes" }, 1),
                { "straight", "Leave bass alone", "Everything below this stays where it is. At 20 everything swings.", 20, 400, 20, "Hz" },
                { "accent", "Lean", "Makes the late hits softer, or louder.", -100, 100, 0 },
                { "loose", "Loose", "Every hit is late by a different amount, like a real drummer.", 0, 100, 0 },
                { "early", "Catch early hits", "Turn it up if you hear a double hit.", 0, 30, 4, "ms" },
                { "soft", "Smooth joins", "How softly it moves from one place to the next.", 1, 20, 5, "ms" },
            },
            {
                { "Bounce", "A nice amount.", {} },
                { "Garage", "UK garage shuffle.", { { "swing", 58 }, { "accent", -20 } } },
                { "Triplets", "Turns straight hats into triplets.", { { "swing", 66 } } },
                { "Drunk Drummer", "Never the same twice.", { { "swing", 35 }, { "loose", 80 } } },
                { "Lazy Eighths", "Slow and heavy.", { { "grid", 0 }, { "swing", 40 } } },
                { "Tiny Shuffle", "Only the fastest hats move.", { { "grid", 2 }, { "swing", 60 } } },
                { "Tight Kick", "The bass stays, the rest swings.", { { "straight", 150 }, { "swing", 55 } } },
            }, { "Controls" }, false, 0 };
        return i;
    }
    void prepare (double rate) override { for (auto& d : line) d.prepare ((int) (rate * 1.6)); for (auto& c : cut) for (auto& s : c) s.reset(); from = to = 0; mix = 1; seen = -1; level = 1; }
    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        static const double sizes[] = { 0.5, 0.25, 0.125 }; const double g = sizes[(int) v[grid]] / t.beatsPerSample, max = std::min (sr * 0.75, g * 0.5); const float lim = std::max (20.0f, v[straight]), step = 1.0f / (float) std::min (g * 0.2, sr * 0.001 * v[soft]); const bool part = v[straight] > 21.0f; for (auto& c : cut) for (auto& s : c) s.set (sr, lim); const double ahead = std::min (g * 0.3, sr * 0.001 * (v[early] + v[soft]));
        for (int i = 0; i < n; ++i)
        {
            // Every hit gets its place just before it starts.
            const double p = ((t.ppq + t.beatsPerSample * i) / t.beatsPerSample + ahead) / g; const auto k = (juce::int64) std::floor (p); if (k != seen) { seen = k; const bool late = (k & 1) != 0; const float rnd = dice0 (k); double d = late ? max * v[swing] / 100.0 : 0.0; d = juce::jlimit (0.0, max * 1.15, d + max * 0.35 * v[loose] / 100.0 * rnd); from = (float) (mix < 1 ? lerp (from, to, mix) : to); to = (float) d; mix = std::abs (from - to) < 0.5f ? 1.0f : 0.0f; if (mix >= 1.0f) from = to; const float ac = v[accent] / 100.0f; goal = late ? (ac < 0 ? 1.0f + 0.8f * ac : 1.0f) : (ac > 0 ? 1.0f - 0.8f * ac : 1.0f); }
            mix = std::min (1.0f, mix + step); level += (goal - level) * std::min (1.0f, step * 3.0f); float* io[2] = { l + i, r + i };
            for (int c = 0; c < 2; ++c) { float low = 0, x = *io[c]; if (part) { float a, b; cut[c][0].process (x, a, b); low = a; x = b; } line[c].push (x); const float a = to < 1 ? x : line[c].read (to), b = mix >= 1 ? a : from < 1 ? x : line[c].read (from); *io[c] = low + lerp (b, a, mix) * level; }
        }
    }
    int latency() const override { return 0; }
private:
    static float dice0 (juce::int64 k) { auto h = (juce::uint32) k * 2654435761u; h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; return (float) (h >> 8) / 8388608.0f - 1.0f; }
    Delay line[2]; Split cut[2][1]; float from = 0, to = 0, mix = 1, level = 1, goal = 1; juce::int64 seen = -1;
};
} // namespace msg::fx
