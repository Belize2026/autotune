#pragma once
#include "fx/More.h"

namespace msg::fx
{
// The sound looks everywhere except straight at you. It moves somewhere else with every word or beat.
class NoEyeContact : public Engine
{
public:
    enum { amount, move, quick, middle, behind, deep };
    static const Info& info()
    {
        static const Info i {
            "No Eye Contact", "The sound looks to the left, to the right, up at the ceiling. Anywhere but straight at you. It moves with every word.",
            {
                { "amount", "Looks away", "How far to the side it goes.", 0, 100, 70, "%" },
                choice ("move", "Moves", "When it looks somewhere new.", { "On every word or hit", "Every 1/2 beat", "Every beat", "Every bar", "Slowly, all the time" }, 0),
                { "quick", "How quickly", "Left is a slow look. Right is a fast glance.", 0, 100, 65 },
                { "middle", "A quick look at you", "Sometimes it looks at you, but only for a moment.", 0, 100, 20 },
                { "behind", "Looks past you", "Sometimes it sounds like it is behind you.", 0, 100, 30 },
                { "deep", "Bass stays middle", "Low sounds do not move, so your song stays strong.", 0, 100, 80 },
            },
            {
                { "Look At The Floor", "Moves with every word.", {} },
                { "Ping Pong Eyes", "Left, right, left, right.", { { "move", 1 }, { "amount", 95 }, { "quick", 90 }, { "middle", 0 }, { "behind", 0 } } },
                { "Slowly Looks Around", "A slow walk around the room.", { { "move", 4 }, { "amount", 80 }, { "behind", 60 } } },
                { "Shy", "Only a little to the side.", { { "amount", 35 }, { "quick", 40 }, { "middle", 35 } } },
                { "Over Your Shoulder", "Mostly behind you.", { { "behind", 100 }, { "amount", 75 }, { "move", 2 } } },
                { "New Spot Every Bar", "Calm and wide.", { { "move", 3 }, { "quick", 20 }, { "middle", 0 } } },
            } };
        return i;
    }
    void prepare (double rate) override { finder.prepare (rate); for (int c = 0; c < 2; ++c) { lo[c].reset(); lo[c].set (rate, 230.0f); d[c].prepare ((int) (rate * 0.03)); shade[c].reset(); dull[c].reset(); } at = first; to = first; away = toAway = 0; hits = 0; last = -1; turn = 0; }
    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        const float a = v[amount] / 100.0f, dt = 1.0f / (float) sr, go = glideFor (sr, 260.0 * std::pow (0.03, v[quick] / 100.0)), keep = v[deep] / 100.0f; const int m = (int) v[move]; static const double grids[] = { 1, 0.5, 1, 4 }; for (int c = 0; c < 2; ++c) { shade[c].set (sr, 2600.0f, 0.6f); dull[c].set (sr, 3200.0f, 0.6f); }
        if (m >= 1 && m <= 3) { const auto k = floorTo (t.ppq / grids[m]); if (k != last) { last = k; look (v, (juce::uint32) (k & 0xffffff)); } }
        for (int i = 0; i < n; ++i)
        {
            float x[2] = { l[i], r[i] }, low[2], hi[2]; if (m == 0) { if (finder.process (x[0] + x[1], 0.8f, 160.0f)) look (v, (juce::uint32) (++hits)); } else if (m == 4) { turn = wrapF (turn + 0.13f * dt); to = std::sin (kTau * turn); toAway = std::cos (kTau * turn) < 0 ? v[behind] / 100.0f : 0.0f; } at += (to - at) * (m == 4 ? 1.0f : go); away += (toAway - away) * go;
            for (int c = 0; c < 2; ++c) { lo[c].process (x[c], low[c], hi[c]); low[c] *= keep; hi[c] = keep < 0.002f ? x[c] : x[c] - low[c]; } const float p = at * a, near = std::abs (p); d[0].push (hi[0]); d[1].push (hi[1]);
            // Both sides fold together towards the place it looks at. The far ear hears it later, softer and duller.
            for (int c = 0; c < 2; ++c)
            {
                const float mine = c == 0 ? -p : p, far = std::max (0.0f, -mine), wait = (float) sr * 0.00065f * far; const float own = wait < 0.001f ? hi[c] : d[c].read (1.0f + wait), other = d[1 - c].read (1.0f + wait + (float) sr * 0.0004f * std::min (1.0f, near * 4.0f)); float y = lerp (own, 0.62f * (own + other), near) ; if (near < 1.0e-4f) y = hi[c];
                y -= shade[c].highpass (y) * 0.75f * far; y *= mine > 0 ? 1.0f + 0.3f * mine : std::pow (10.0f, -0.75f * far); y -= dull[c].highpass (y) * 0.75f * away * std::min (1.0f, near * 3.0f); x[c] = y + low[c];
            }
            const float turned = 1.0f - 0.25f * away * near; l[i] = softCeiling (x[0] * turned); r[i] = softCeiling (x[1] * turned);
        }
        shown.store (at * a, std::memory_order_relaxed);
    }
    bool draw (juce::Graphics& g, juce::Rectangle<float> r) override
    {
        const float p = shown.load(); g.setColour (colours::ink); g.setFont (font (14, true)); g.drawText (std::abs (p) < 0.15f ? "Oh no, it looked at you" : p < 0 ? "Looking left" : "Looking right", r.removeFromTop (20), juce::Justification::left); const float s = std::min (r.getHeight() - 8, 74.0f); for (int k = -1; k <= 1; k += 2) { const auto e = juce::Rectangle<float> (s, s).withCentre (r.getCentre().translated ((float) k * s * 0.62f, 0)); g.setColour (colours::paper); g.fillEllipse (e); g.setColour (colours::ink); g.drawEllipse (e, 3); const auto iris = juce::Rectangle<float> (s * 0.46f, s * 0.46f).withCentre (e.getCentre().translated (p * s * 0.26f, std::abs (p) * s * 0.06f)); g.setColour (colours::pink); g.fillEllipse (iris); g.setColour (colours::ink); g.fillEllipse (iris.reduced (s * 0.12f)); } return true;
    }
private:
    static constexpr float first = -0.8f;
    void look (const float* v, juce::uint32 k) { const float s = to > 0 ? -1.0f : 1.0f; if (dice (k, 51) < v[middle] / 100.0f * 0.5f) to = 0.02f * s; else to = (dice (k, 52) < 0.75f ? s : -s) * (0.65f + 0.35f * dice (k, 53)); toAway = dice (k, 54) < v[behind] / 100.0f ? 1.0f : 0.0f; }
    HitFinder finder; Split lo[2]; Delay d[2]; Filter shade[2], dull[2]; float at = first, to = first, away = 0, toAway = 0, turn = 0; int hits = 0; juce::int64 last = -1; std::atomic<float> shown { 0.0f };
};
} // namespace msg::fx
