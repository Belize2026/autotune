#pragma once
#include "fx/More.h"

namespace msg::fx
{
// A chorus. Copies of your sound stand close around it.
class GroupHug : public Engine
{
public:
    enum { amount, people, wander, speed, wide, warm, feet };
    static const Info& info()
    {
        static const Info i {
            "Group Hug", "Copies of your sound stand close around it, each a tiny bit different. It gets warm, wide and soft.",
            {
                { "amount", "Hug", "How tight the hug is.", 0, 100, 55, "%" },
                { "people", "People", "How many join in.", 1, 8, 4 },
                { "wander", "Out of tune", "How far each one drifts from the note.", 0, 100, 35 },
                { "speed", "Swaying", "How fast they sway.", 0, 100, 30 },
                { "wide", "Arms out", "How far left and right they stand.", 0, 100, 80 },
                { "warm", "Jumpers", "Makes the copies soft and woolly.", 0, 100, 30 },
                { "feet", "Feet on the floor", "Keeps the bass out of the hug, so it stays strong.", 0, 100, 60 },
            },
            {
                { "Warm Hug", "Soft and wide.", {} },
                { "Eighties Hug", "Two people, very shiny.", { { "people", 2 }, { "warm", 0 }, { "wander", 25 }, { "speed", 45 }, { "amount", 70 } } },
                { "Whole Class", "Eight people at once.", { { "people", 8 }, { "amount", 80 }, { "wander", 45 } } },
                { "Tiny Squeeze", "You feel it more than you hear it.", { { "amount", 25 }, { "people", 2 }, { "wander", 15 } } },
                { "Wobbly Friends", "Nobody can hold the note.", { { "wander", 100 }, { "speed", 60 }, { "people", 3 }, { "amount", 75 } } },
                { "Supersaw Hug", "Makes one synth sound like ten.", { { "people", 8 }, { "wander", 65 }, { "wide", 100 }, { "warm", 5 }, { "amount", 90 }, { "feet", 80 } } },
            }, { "Controls" }, false, 0 };
        return i;
    }
    void prepare (double rate) override { for (int c = 0; c < 2; ++c) { d[c].prepare ((int) (rate * 0.06)); lp[c].reset(); hp[c].reset(); } for (int k = 0; k < kPeople; ++k) phase[k] = 0.137 * k; }
    void process (float* l, float* r, int n, const float* v, const Transport&) override
    {
        const float a = v[amount] / 100.0f, crowd = v[people], swing = std::pow (v[wander] / 100.0f, 1.5f), hz = 0.08f * std::pow (60.0f, v[speed] / 100.0f), side = v[wide] / 100.0f; float w[kPeople], total = 0; for (int k = 0; k < kPeople; ++k) { w[k] = clamp01 (crowd - (float) k); total += w[k] * w[k]; }
        const float norm = 1.0f / std::sqrt (std::max (1.0f, total)), dry = 1.0f - 0.3f * a * a; for (int c = 0; c < 2; ++c) { lp[c].set (sr, 16000.0f * std::exp2 (-3.2f * v[warm] / 100.0f), 0.6f); hp[c].set (sr, 20.0f + 260.0f * v[feet] / 100.0f, 0.6f); }
        for (int i = 0; i < n; ++i)
        {
            d[0].push (l[i]); d[1].push (r[i]); float o[2] {};
            for (int k = 0; k < kPeople; ++k)
            {
                // The faster it sways the smaller the step, so the notes drift by the same amount.
                const double f = hz * (0.71 + 0.113 * k); phase[k] = wrap1 (phase[k] + f / sr); if (w[k] <= 0.0f) continue;
                const float s = std::sin (kTau * (float) phase[k]), base = (8.0f + 2.9f * (float) k) * 0.001f, depth = std::min (0.6f * base, 0.0028f * swing / (float) std::max (0.12, f)), ago = (float) sr * (base + depth * s), place = (k & 1 ? 1.0f : -1.0f) * side * (k < 2 ? 1.0f : 0.55f + 0.06f * (float) k);
                const float x = d[0].read (ago), y = d[1].read (ago), m = 0.5f * (x + y); o[0] += w[k] * lerp (x, m, std::abs (place)) * std::min (1.0f, 1.0f - place); o[1] += w[k] * lerp (y, m, std::abs (place)) * std::min (1.0f, 1.0f + place);
            }
            l[i] = l[i] * dry + a * 1.1f * norm * hp[0].highpass (lp[0].lowpass (o[0])); r[i] = r[i] * dry + a * 1.1f * norm * hp[1].highpass (lp[1].lowpass (o[1]));
        }
        for (int k = 0; k < kPeople; ++k) seen[(size_t) k] = w[k] > 0 ? (float) phase[k] : -1.0f;
        shownWide = side;
    }
    bool draw (juce::Graphics& g, juce::Rectangle<float> r) override
    {
        g.setColour (colours::ink); g.setFont (font (14.0f, true)); g.drawText ("Everybody in the hug", r.removeFromTop (20.0f), juce::Justification::left);
        const juce::Colour skin[] = { colours::pink, colours::teal, colours::paper, colours::soft }; const float s = std::min (30.0f, r.getHeight() * 0.3f), mid = r.getCentreX();
        auto person = [&] (float x, float y, float size, juce::Colour c) { juce::Path p; p.addRoundedRectangle (x - size * 0.62f, y + size * 0.35f, size * 1.24f, size * 1.3f, size * 0.5f); p.addEllipse (x - size * 0.5f, y - size * 0.6f, size, size); g.setColour (c); g.fillPath (p); g.setColour (colours::ink); g.strokePath (p, juce::PathStrokeType (2.0f)); };
        for (int k = kPeople - 1; k >= 0; --k) if (const float q = seen[(size_t) k].load(); q >= 0) person (mid + (k & 1 ? 1.0f : -1.0f) * (18.0f + (float) (k / 2) * 27.0f) * (0.35f + 0.65f * shownWide.load()) + (calm::on() ? 0.0f : 5.0f * std::sin (kTau * q)), r.getY() + s * 0.8f + 7.0f * (float) (k / 2 % 2), s, skin[k % 4]);
        person (mid, r.getY() + s * 1.35f, s * 1.1f, colours::yellow); return true;
    }
private:
    static constexpr int kPeople = 8; Delay d[2]; Filter lp[2], hp[2]; double phase[kPeople] {}; std::array<std::atomic<float>, kPeople> seen {}; std::atomic<float> shownWide { 1 };
};
} // namespace msg::fx
