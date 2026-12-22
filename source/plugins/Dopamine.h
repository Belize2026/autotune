#pragma once
#include "fx/More.h"

namespace msg::fx
{
// Little rewards. When your sound does something good, it gets a sparkle, a rush and a tiny happy note.
class Dopamine : public Engine
{
public:
    enum { amount, sparkle, notes, chase, key, scale, rush, chance };
    static const Info& info()
    {
        static const Info i {
            "Dopamine", "Every hit gets a little reward: sparkle, a small rush, and a happy note in your key. It makes a song feel good straight away.",
            {
                { "amount", "Reward", "How good it feels.", 0, 100, 60, "%" },
                { "sparkle", "Sparkle", "New shine on top that was not there before.", 0, 100, 50 },
                { "notes", "Happy notes", "Tiny notes when something hits.", 0, 100, 35 },
                { "chase", "Chase", "The notes climb higher each time, until you stop. Then it starts again.", 0, 100, 60 },
                choice ("key", "Key", "The key of your song.", keyNames(), 0),
                choice ("scale", "Scale", "Major is happy, minor is sad.", scaleNames(), 1),
                { "rush", "Rush", "A small push of volume and width with every hit.", 0, 100, 40 },
                { "chance", "How often", "Low is a rare treat. High is every time.", 0, 100, 60 },
            },
            {
                { "Tiny Treat", "Good on nearly everything.", {} },
                { "Notification", "Bright notes on every hit.", { { "notes", 80 }, { "chance", 95 }, { "sparkle", 30 }, { "chase", 20 } } },
                { "New Hyperfixation", "Climbs and climbs.", { { "chase", 100 }, { "notes", 60 }, { "chance", 80 }, { "amount", 80 } } },
                { "Only The Shine", "No notes, just sparkle.", { { "notes", 0 }, { "sparkle", 85 }, { "rush", 20 } } },
                { "Rush", "Drums that jump at you.", { { "rush", 100 }, { "notes", 0 }, { "sparkle", 40 }, { "chance", 100 } } },
                { "Rare Treat", "Now and then, a surprise.", { { "chance", 20 }, { "notes", 70 }, { "chase", 50 } } },
            } };
        return i;
    }
    void prepare (double rate) override { finder.prepare (rate); for (auto& n : note) n = {}; for (int c = 0; c < 2; ++c) { air[c].reset(); pick[c].reset(); dc[c].reset(); d[c].prepare ((int) (rate * 0.6)); } hits = step = 0; since = 9; push = 0; shown.store (0); level.setup (rate, 5.0f, 250.0f); level.reset(); }
    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        const float a = v[amount] / 100.0f, dt = 1.0f / (float) sr, sp = a * v[sparkle] / 100.0f, ru = a * v[rush] / 100.0f, vol = a * v[notes] / 100.0f, back = std::min ((float) sr * 0.55f, (float) (0.75 / t.beatsPerSample) * (t.bpm > 100 ? 0.5f : 0.33f)); const float die = std::exp (-dt / 0.13f); for (int c = 0; c < 2; ++c) { pick[c].set (sr, 3200.0f, 0.7f); air[c].set (sr, 6500.0f, 0.6f); }
        for (int i = 0; i < n; ++i)
        {
            const float x[2] = { l[i], r[i] }, loud = level.process (std::max (std::abs (x[0]), std::abs (x[1]))); since += dt; if (since > 1.3f) step = 0;
            if (finder.process (x[0] + x[1], 0.75f, 110.0f)) { ++hits; push = 1; since = 0; if (dice ((juce::uint32) hits, 91) < v[chance] / 100.0f + 0.02f) treat (v, vol); }
            push *= die; float y[2]; for (int c = 0; c < 2; ++c) { const float h = pick[c].highpass (x[c]), s = air[c].highpass (dc[c].process (std::abs (h) * 1.6f + h * h * h * 2.0f)); y[c] = x[c] + s * sp * (1.6f + 2.4f * push); }
            const float k = 1.0f + ru * 0.45f * push, mid = 0.5f * (y[0] + y[1]) * k, side = 0.5f * (y[0] - y[1]) * k * (1.0f + ru * 1.4f * push); y[0] = mid + side; y[1] = mid - side;
            float z[2] {}; for (auto& q : note) if (q.g > 0.0002f) { q.p = wrapF (q.p + q.hz * dt); q.on = std::min (1.0f, q.on + dt * 700.0f); const float s = q.g * q.on * (std::sin (kTau * q.p) + 0.35f * std::sin (kTau * 2.0f * q.p) * q.g * 4.0f + 0.22f * std::sin (kTau * 3.0f * q.p)); z[0] += s * std::min (1.0f, 1.0f - q.pan); z[1] += s * std::min (1.0f, 1.0f + q.pan); q.g *= q.fall; }
            const float e0 = d[0].read (back), e1 = d[1].read (back); d[0].push (z[0] + e1 * 0.32f); d[1].push (z[1] + e0 * 0.32f); const float hush = std::min (1.0f, 0.25f + loud * 3.0f); l[i] = softCeiling (y[0] + (z[0] + 0.45f * e0) * hush); r[i] = softCeiling (y[1] + (z[1] + 0.45f * e1) * hush);
        }
        shown.store (push * a, std::memory_order_relaxed);
    }
    int climbed() const { return step; }
private:
    struct Ding { float p = 0, hz = 440, g = 0, fall = 0.999f, pan = 0, on = 0; };
    void treat (const float* v, float vol)
    {
        if (vol < 0.002f) return;
        static const int penta[] = { 0, 1, 2, 4, 5 }; const float c = v[chase] / 100.0f; const int random = (int) (dice ((juce::uint32) hits, 92) * 4.99f), at = dice ((juce::uint32) hits, 93) < c ? step : random;
        if (++step > 11) step = 5;
        const bool minor = v[scale] > 0.5f; const int deg = minor ? (at % 5 == 1 ? 2 : at % 5 == 2 ? 3 : at % 5 == 3 ? 4 : at % 5 == 4 ? 6 : 0) : penta[at % 5];
        Ding* q = &note[0]; for (auto& w : note) if (w.g < q->g) q = &w; const float hz = noteToHz ((float) (72 + (int) v[key] + scaleStep (minor, deg) + 12 * (at / 5))); *q = { 0, std::min (hz, 7000.0f), 0.16f * vol, std::exp (-1.0f / ((float) sr * 0.16f)), dice ((juce::uint32) hits, 94) * 1.2f - 0.6f, 0 };
    }
    HitFinder finder; std::array<Ding, 6> note; Filter air[2], pick[2]; DcBlock dc[2]; Delay d[2]; Envelope level; int hits = 0, step = 0; float since = 9, push = 0; std::atomic<float> shown { 0.0f };
};
} // namespace msg::fx
