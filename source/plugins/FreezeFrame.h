#pragma once
#include "fx/Parts.h"
#include "fx/Spectrum.h"

namespace msg::fx
{
// Holds one moment of sound forever.
class FreezeFrame : public Engine
{
public:
    enum { amount, freeze, blur, move, shift, bright, sparkle, keep, wide };

    static const Info& info()
    {
        static const Info i {
            "Freeze Frame", "Stops time. It grabs one moment of your sound and holds it forever as a smooth pad. Lovely on vocals.",
            {
                { "amount", "Frozen", "How loud the frozen sound is.", 0, 100, 70, "%" },
                choice ("freeze", "Grab", "When it grabs a new moment.", { "Every new note", "Every beat", "Every bar", "Never stop melting", "Hold this one" }, 0),
                { "blur", "Melt", "How slowly one moment melts into the next.", 0, 100, 45 },
                { "move", "Alive", "Makes the frozen sound move a little, so it is not dead still.", 0, 100, 50 },
                { "shift", "Pitch", "Moves only the frozen sound.", -24, 24, 0, "st" },
                { "bright", "Bright", "Darker or brighter pad.", -100, 100, -15 },
                { "sparkle", "Sparkle", "Adds a frozen copy one octave up.", 0, 100, 15 },
                { "keep", "Your sound", "How loud your normal sound is.", 0, 100, 100, "%" },
                { "wide", "Wide", "Spreads the pad left and right.", 0, 100, 70 },
            },
            {
                { "Vocal Pad", "Every word leaves a cloud behind.", {} },
                { "Only The Pad", "Turns anything into ambient.", { { "keep", 0 }, { "amount", 100 }, { "blur", 80 }, { "freeze", 3 }, { "move", 80 } } },
                { "Beat Glass", "A new frozen chord on every beat.", { { "freeze", 1 }, { "blur", 10 }, { "sparkle", 40 } } },
                { "Deep Sea", "An octave down and dark.", { { "shift", -12 }, { "bright", -60 }, { "blur", 70 }, { "freeze", 2 } } },
                { "Angel Ice", "High and shiny.", { { "shift", 12 }, { "bright", 30 }, { "sparkle", 80 }, { "blur", 60 } } },
                { "Stuck Forever", "Holds one moment until you change this.", { { "freeze", 4 }, { "amount", 85 } } },
            }, { "Controls" }, false, 0 };
        return i;
    }

    void prepare (double rate) override
    {
        box.prepare (rate, 4); const auto n = (size_t) box.size / 2 + 1; for (int c = 0; c < 2; ++c) { held[c].assign (n, 0.0f); goal[c].assign (n, 0.0f); dry[c].prepare (box.size + 64); }
        phase.assign (n, 0.0f); hz.assign (n, 0.0f); last.assign (n, 0.0f); hits.prepare (rate); grab = 0; since = -1; has = false; noise = {}; take = false;
        for (size_t k = 0; k < n; ++k) hz[k] = (float) k;
    }
    int latency() const override { return box.latency(); }

    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        const int mode = (int) v[freeze]; float mine[2][kChunk];
        for (int i = 0; i < n; ++i)
        {
            dry[0].push (l[i]); dry[1].push (r[i]); mine[0][i] = dry[0].at (box.size); mine[1][i] = dry[1].at (box.size);
            const float x = 0.5f * (l[i] + r[i]); const bool hit = hits.process (x, 0.7f, 120.0f);
            // Wait until the new sound fills the window before grabbing it.
            if (mode == 0 && hit) grab = box.size + box.hop;
            if (grab > 0 && --grab == 0) take = true;
        }
        const auto k = (juce::int64) std::floor (t.ppq / (mode == 2 ? 4.0 : 1.0)); if ((mode == 1 || mode == 2) && k != since) { since = k; grab = box.size + box.hop; } if (mode == 3) take = true; if (mode == 4 && ! has) { if (hits.fast.process (0.0f) > 0.02f && grab == 0) grab = box.size; }
        const float ratio = std::exp2 (v[shift] / 12.0f), perBin = kTau * (float) box.hop / (float) box.size, melt = 1.0f - std::exp (-(float) box.hop / (float) sr / (0.012f + 1.6f * std::pow (v[blur] / 100.0f, 2.0f))), alive = v[move] / 100.0f, tilt = v[bright] / 100.0f * 0.8f, up = v[sparkle] / 100.0f, w = v[wide] / 100.0f;
        box.process (l, r, n, [&] (SpectrumBox::Bins& a, SpectrumBox::Bins& b)
        {
            const int m = (int) a.size(); float loud = 0.0f; for (int q = 1; q < m; ++q) loud += std::norm (a[(size_t) q]) + std::norm (b[(size_t) q]); loud = std::sqrt (loud) / (float) box.size;
            // The true pitch of every spot, so the frozen sound stays in tune.
            for (int q = 1; q < m; ++q) { const auto both = a[(size_t) q] + b[(size_t) q]; const float p = std::arg (both); float d = p - last[(size_t) q] - perBin * (float) q; last[(size_t) q] = p; d -= kTau * std::round (d / kTau); if (take && loud > 0.0015f) hz[(size_t) q] = (float) q + juce::jlimit (-1.5f, 1.5f, d / perBin); }
            if (take && loud > 0.0015f) { for (int q = 1; q < m; ++q) { goal[0][(size_t) q] = std::abs (a[(size_t) q]); goal[1][(size_t) q] = std::abs (b[(size_t) q]); } has = true; }
            take = false; for (int c = 0; c < 2; ++c) for (int q = 1; q < m; ++q) held[c][(size_t) q] += (goal[c][(size_t) q] - held[c][(size_t) q]) * melt;
            std::fill (a.begin(), a.end(), std::complex<float>{}); std::fill (b.begin(), b.end(), std::complex<float>{});
            for (int q = 2; q < m - 2; ++q)
            {
                const auto z = (size_t) q; const float e = held[0][z] + held[1][z]; if (e < 1.0e-6f) continue; if (e < held[0][z - 1] + held[1][z - 1] || e < held[0][z + 1] + held[1][z + 1]) continue;       // build it from the peaks
                phase[z] += perBin * hz[z] * ratio + alive * 0.9f * noise.next(); phase[z] -= kTau * std::floor (phase[z] / kTau);
                const float tone = std::pow (std::max (1.0f, (float) q * (float) sr / (float) box.size) / 1000.0f, tilt), away = w * kPi * 0.8f * std::sin ((float) q * 12.9898f);
                for (int o = 0; o < 2; ++o)
                {
                    const float mul = o == 0 ? 1.0f : 2.0f, g = o == 0 ? 1.0f : up * 0.7f; if (g < 0.01f) continue; const float at = hz[z] * ratio * mul; const int to = (int) std::round (at); if (to < 2 || to > m - 4) continue;
                    // One peak, painted with the shape the window gives a steady tone.
                    for (int s = -2; s <= 2; ++s) { const float x = (float) (to + s) - at, shape = std::abs (x) < 1.98f ? 0.5f + 0.5f * std::cos (kPi * x / 2.0f) : 0.0f, sign = (to + s) & 1 ? -1.0f : 1.0f; const float ph = phase[z] * mul; a[(size_t) (to + s)] += std::polar (held[0][z] * shape * tone * g, ph) * sign; b[(size_t) (to + s)] += std::polar (held[1][z] * shape * tone * g, ph + away) * sign; }
                }
            }
        });
        const float g = v[amount] / 100.0f, me = v[keep] / 100.0f; for (int i = 0; i < n; ++i) { l[i] = softCeilingLate (mine[0][i] * me + l[i] * g); r[i] = softCeilingLate (mine[1][i] * me + r[i] * g); }
    }
private:
    static float softCeilingLate (float x) { return std::abs (x) < 0.98f ? x : (x > 0 ? 1.0f : -1.0f) * (0.98f + 0.5f * std::tanh ((std::abs (x) - 0.98f) * 2.0f)); }
    SpectrumBox box; std::vector<float> held[2], goal[2], phase, hz, last; Delay dry[2]; HitFinder hits; Noise noise; int grab = 0; juce::int64 since = -1; bool has = false, take = false;
};
} // namespace msg::fx
