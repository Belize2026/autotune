#pragma once
#include "fx/Stretch.h"

namespace msg::fx
{
// It remembers the last minute. In the quiet, old bits come back: slow, dark and far away. Some get stuck and go round and round.
class ThreeAmThoughts : public Engine
{
public:
    enum { amount, how, often, slow, dark, worry, far_ };
    static const Info& info()
    {
        static const Info i {
            "3AM Thoughts", "It remembers everything you played in the last minute. When it gets quiet, old moments come back, slow and far away, like at 3 in the morning.",
            {
                { "amount", "How loud", "How loud the old thoughts are.", 0, 100, 65, "%" },
                choice ("how", "They come", "Only in the quiet, or all the time.", { "When it is quiet", "All the time" }, 0),
                { "often", "How many", "How many thoughts at once.", 0, 100, 50 },
                { "slow", "Slow", "Right is slower and deeper, like a slow tape.", 0, 100, 45 },
                { "dark", "Dark", "The light is off.", 0, 100, 50 },
                { "worry", "Stuck on it", "The same small moment, again and again.", 0, 100, 30 },
                { "far", "Far away", "How far off in the dark it is.", 0, 100, 60 },
            },
            {
                { "Can Not Sleep", "Old bits in the quiet.", {} },
                { "Why Did I Say That", "One small moment, over and over.", { { "worry", 95 }, { "often", 30 }, { "slow", 15 }, { "far", 40 } } },
                { "Half A Dream", "Very slow and deep.", { { "slow", 100 }, { "far", 90 }, { "dark", 70 }, { "often", 70 } } },
                { "Always Thinking", "A cloud behind the song.", { { "how", 1 }, { "amount", 50 }, { "often", 80 } } },
                { "Clear Memory", "Bright, close and at normal speed.", { { "slow", 0 }, { "dark", 5 }, { "far", 15 }, { "worry", 0 } } },
                { "Ambient Maker", "Turns anything into a soft pad.", { { "how", 1 }, { "slow", 80 }, { "far", 100 }, { "often", 100 }, { "worry", 0 }, { "amount", 80 }, { "output", -7 } } },
            } };
        return i;
    }
    void prepare (double rate) override { for (auto& d : mem) d.prepare ((int) (rate * 62.0)); rm.prepare (rate); for (auto& t : thought) t = {}; for (auto& f : lid) f.reset(); level.setup (rate, 4.0f, 250.0f); level.reset(); time = 0; loudAt.fill (0); count = 0; at = -1; seed = 0; next = 0; hush = 0; hold = 0; peak = 0; }
    void process (float* l, float* r, int n, const float* v, const Transport&) override
    {
        const float a = v[amount] / 100.0f, dt = 1.0f / (float) sr, far__ = v[far_] / 100.0f, open = glideFor (sr, 400.0), shut = glideFor (sr, 120.0); const bool always = v[how] > 0.5f; for (auto& f : lid) f.set (sr, 16000.0f * std::pow (0.045f, v[dark] / 100.0f), 0.6f); const int most = 1 + (int) (v[often] / 100.0f * 3.99f); const float gap = 1.9f - 1.55f * v[often] / 100.0f;
        for (int i = 0; i < n; ++i)
        {
            mem[0].push (l[i]); mem[1].push (r[i]); ++time; const float big = level.process (std::max (std::abs (l[i]), std::abs (r[i])));
            // One note for each half second: was there something worth remembering?
            const int slot = (int) ((double) time / (sr * 0.5)); if (slot != at) { at = slot; loudAt[(size_t) (at % kSlots)] = 0; count = std::min (count + 1, kSlots); } loudAt[(size_t) (at % kSlots)] = std::max (loudAt[(size_t) (at % kSlots)], big); peak = std::max (big, peak * (1.0f - 0.35f * dt));
            const bool quiet = always || big < 0.18f * peak || big < 0.006f; hush += ((quiet ? 1.0f : 0.0f) - hush) * (quiet ? open : shut); next -= dt; if (next <= 0) { next = gap * (0.6f + 0.8f * dice (++seed, 1)); if (hush > 0.15f && ! exportingEmpty()) think (v, most); }
            float y[2] {}; for (auto& q : thought) if (q.left > 0)
            {
                const double ago = (double) time - q.at; if (ago < 8 || ago > (double) mem[0].size - 8.0) { q.left = 0; continue; } const float e = clamp01 (std::min ((float) q.left, (float) (q.length - q.left)) / q.edge), w = 0.5f - 0.5f * std::cos (kPi * e), g = q.gain * w; y[0] += g * mem[0].read ((float) ago) * std::min (1.0f, 1.0f - q.pan); y[1] += g * mem[1].read ((float) ago) * std::min (1.0f, 1.0f + q.pan); q.at += q.rate;
                if (--q.left == 0 && q.rounds > 0) { --q.rounds; q.at = q.start; q.left = q.length; q.gain *= 0.8f; }
            }
            for (int c = 0; c < 2; ++c) y[c] = lid[c].lowpass (y[c]) * (always ? 1.0f : hush);
            float p, q; rm.process (y[0], y[1], 2.0f + 4.5f * far__, 0.85f, 0.3f, p, q); const float dry = 1.25f * (1.0f - 0.8f * far__), wet = 2.4f * far__; l[i] = softCeiling (l[i] + a * (y[0] * dry + p * wet)); r[i] = softCeiling (r[i] + a * (y[1] * dry + q * wet));
        }
    }
    int thinking() const { int k = 0; for (auto& t : thought) k += t.left > 0; return k; }
private:
    static constexpr int kSlots = 110; struct Thought { double at = 0, start = 0, rate = 1; int left = 0, length = 0, rounds = 0; float gain = 0, pan = 0, edge = 1; };
    bool exportingEmpty() const { return peak < 0.003f && count < 2; }
    void think (const float* v, int most)
    {
        int busy = 0; Thought* t = nullptr; for (auto& q : thought) { if (q.left > 0) ++busy; else t = &q; } if (t == nullptr || busy >= most) return;
        // It picks an older moment where something was happening.
        int pick = -1; float best = 0.01f; for (int k = 0; k < 6; ++k) { const int back = 1 + (int) (dice (seed, 10u + (juce::uint32) k) * (float) (count - 1)); if (back >= count || back >= at + 1) continue; const float q = loudAt[(size_t) (((at - back) % kSlots + kSlots) % kSlots)] * (0.7f + 0.6f * dice (seed, 20u + (juce::uint32) k)); if (q > best) { best = q; pick = back; } } if (pick < 0) return;
        const bool stuck = dice (seed, 3) < v[worry] / 100.0f; t->rate = std::exp2 (-(double) v[slow] / 100.0) * (dice (seed, 4) < 0.25f * v[slow] / 100.0f ? 0.75 : 1.0); const double sec = stuck ? 0.28 + 0.4 * dice (seed, 5) : 1.4 + 2.2 * dice (seed, 5); t->length = t->left = (int) (sec * sr); t->rounds = stuck ? 3 + (int) (dice (seed, 6) * 5.0f) : 0;
        t->start = t->at = std::max (0.0, ((double) (at - pick)) * sr * 0.5 - sr * 0.05); if ((double) time - t->start < 16.0) t->start = t->at = (double) time - 16; if ((double) time - t->start > sr * 58) { t->left = 0; return; } t->edge = (float) (sr * (stuck ? 0.03 : 0.35)); t->gain = juce::jlimit (0.5f, 3.0f, 0.3f / std::max (0.05f, best)) * 0.6f; t->pan = dice (seed, 7) * 1.3f - 0.65f;
    }
    Delay mem[2]; Room rm; Filter lid[2]; Envelope level; std::array<Thought, 4> thought; std::array<float, kSlots> loudAt {}; juce::int64 time = 0; juce::uint32 seed = 0; int at = -1, count = 0; float next = 0, hush = 0, hold = 0, peak = 0;
};
} // namespace msg::fx
