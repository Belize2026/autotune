#pragma once
#include "fx/Parts.h"
#include "fx/Spectrum.h"
#include "msg/Theme.h"

namespace msg::fx
{
// Finds the frequencies that stick out and hurt, and turns down only those, only when they happen.
class OuchRemover : public Engine
{
public:
    enum { amount, low, high, narrow, speed, most, listen };

    static const Info& info()
    {
        static const Info i {
            "Ouch Remover", "Finds the sharp sounds that hurt your ears and softens only those. Good for harsh vocals, cymbals and screechy synths.",
            {
                { "amount", "Soften", "How much of the pain it takes away.", 0, 100, 50, "%" },
                { "low", "From", "It leaves everything below this alone.", 60, 6000, 1200, "Hz" },
                { "high", "To", "It leaves everything above this alone.", 2000, 20000, 14000, "Hz" },
                { "narrow", "Fussy", "Low smooths wide areas. High only touches thin whistles and rings.", 0, 100, 55 },
                { "speed", "Speed", "Fast catches every S. Slow is gentler.", 0, 100, 60 },
                { "most", "Limit", "It never turns anything down more than this.", 1, 30, 12, "dB" },
                onOff ("listen", "Hear the ouch", "Plays only what it takes away, so you can check. Turn it off after."),
            },
            {
                { "Harsh Vocal", "Softer top, same words.", {} },
                { "Autotune Fizz", "For very hard tuned voices.", { { "amount", 65 }, { "low", 2500 }, { "narrow", 70 } } },
                { "Screechy Synth", "Saws that hurt less.", { { "amount", 70 }, { "low", 1800 }, { "narrow", 35 }, { "speed", 45 } } },
                { "Cymbals And Hats", "Smooth cymbals.", { { "low", 4000 }, { "high", 18000 }, { "narrow", 30 }, { "speed", 80 } } },
                { "Boxy Room", "Takes the ring out of a small room.", { { "low", 150 }, { "high", 1500 }, { "narrow", 80 }, { "amount", 65 }, { "speed", 40 } } },
                { "Whole Song", "Very gentle, for the master.", { { "amount", 30 }, { "low", 800 }, { "most", 5 }, { "speed", 40 } } },
            }, { "Controls" }, false, 0 };
        return i;
    }

    void prepare (double rate) override
    {
        box.prepare (rate, 4); const auto n = (size_t) box.size / 2 + 1;
        gain.assign (n, 1.0f); level.assign (n, 0.0f); sum.assign (n + 1, 0.0f); want.assign (n, 1.0f);
        for (auto& x : dry) x.prepare (box.size + 64);
        shown = 0.0f;
    }
    int latency() const override { return box.latency(); }

    void process (float* l, float* r, int n, const float* v, const Transport&) override
    {
        for (int i = 0; i < n; ++i) { dry[0].push (l[i]); dry[1].push (r[i]); olds[0][i] = dry[0].at (box.size); olds[1][i] = dry[1].at (box.size); }
        const float a = v[amount] / 100.0f, hop = (float) box.hop / (float) sr;
        const float down = 1.0f - std::exp (-hop / (0.002f + 0.03f * (1.0f - v[speed] / 100.0f))), up = 1.0f - std::exp (-hop / (0.02f + 0.25f * (1.0f - v[speed] / 100.0f)));
        const float width = lerp (0.55f, 0.16f, v[narrow] / 100.0f), least = dbToGain (-v[most]), room = dbToGain (lerp (5.0f, 0.8f, a)), power = 1.6f * a;
        box.process (l, r, n, [&] (SpectrumBox::Bins& x, SpectrumBox::Bins& y)
        {
            const int m = (int) x.size(); const float perBin = (float) sr / (float) box.size;
            for (int k = 0; k < m; ++k) { level[(size_t) k] = std::sqrt (std::norm (x[(size_t) k]) + std::norm (y[(size_t) k])) + 1.0e-7f; sum[(size_t) k + 1] = sum[(size_t) k] + std::log (level[(size_t) k]); }
            // Compare each spot with its neighbours. What sticks out gets pushed back in line.
            float worst = 1.0f;
            for (int k = 1; k < m; ++k)
            {
                const float hz = perBin * (float) k;
                float g = 1.0f;
                if (hz > v[low] * 0.8f && hz < v[high] * 1.25f)
                {
                    const int w = std::max (4, (int) ((float) k * width)), p = std::max (1, k - w), q = std::min (m, k + w + 1);
                    const float around = std::exp ((sum[(size_t) q] - sum[(size_t) p]) / (float) (q - p)) * 1.25f, over = level[(size_t) k] / (around * room);
                    const float edge = std::min (clamp01 ((hz / v[low] - 0.8f) * 5.0f), clamp01 ((1.25f - hz / v[high]) * 5.0f));
                    if (over > 1.0f && level[(size_t) k] > 1.0e-4f) g = std::max (least, std::pow (over, -power * edge));
                }
                want[(size_t) k] = g;
            }
            for (int k = 1; k < m - 1; ++k)
            {
                const float g = std::min ({ want[(size_t) k], 0.5f + 0.5f * want[(size_t) k - 1], 0.5f + 0.5f * want[(size_t) k + 1] });
                auto& now = gain[(size_t) k]; now += (g - now) * (g < now ? down : up); worst = std::min (worst, now);
                x[(size_t) k] *= now; y[(size_t) k] *= now;
            }
            shown.store (gainToDb (worst), std::memory_order_relaxed);
        });
        if (v[listen] > 0.5f) for (int i = 0; i < n; ++i) { l[i] = olds[0][i] - l[i]; r[i] = olds[1][i] - r[i]; }
    }

    bool draw (juce::Graphics& g, juce::Rectangle<float> r) override
    {
        g.setColour (colours::ink); g.setFont (font (14.0f, true)); g.drawText ("Taking away now", r.removeFromTop (20.0f), juce::Justification::left);
        const float d = -shown.load();
        g.setFont (font (34.0f, true)); g.drawText (juce::String (d, 1) + " dB", r.removeFromTop (50.0f), juce::Justification::centred);
        auto bar = r.removeFromTop (26.0f).reduced (6.0f, 0.0f);
        g.setColour (colours::paper); g.fillRoundedRectangle (bar, 10.0f); g.setColour (colours::pink); g.fillRoundedRectangle (bar.withWidth (std::max (20.0f, bar.getWidth() * clamp01 (d / 24.0f))), 10.0f);
        g.setColour (colours::ink); g.drawRoundedRectangle (bar, 10.0f, 2.0f);
        return true;
    }

private:
    SpectrumBox box; std::vector<float> gain, level, sum, want; Delay dry[2]; float olds[2][kChunk] {};
    std::atomic<float> shown { 0.0f };
};
} // namespace msg::fx
