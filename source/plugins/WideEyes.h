#pragma once
#include "fx/Tools.h"
#include "msg/Theme.h"

namespace msg::fx
{
// Makes things wide without breaking them on a phone.
class WideEyes : public Engine
{
public:
    enum { amount, make, lows, spin, spinRate, tilt, topOnly, mono };

    static const Info& info()
    {
        static const Info i {
            "Wide Eyes", "Makes sounds wider, and shows if they will still work on a phone or in a club.",
            {
                { "amount", "Width", "Left is mono, the middle is normal, right is very wide.", -100, 100, 40 },
                { "make", "Make stereo", "Creates width when the sound is mono. It cancels out in mono, so nothing breaks.", 0, 100, 40 },
                { "lows", "Bass in middle", "Everything below this stays in the centre.", 20, 500, 140, "Hz" },
                { "spin", "Spin", "The sound circles around your head.", 0, 100, 0 },
                choice ("spinrate", "Spin speed", "How long one circle takes.", { "4 bars", "2 bars", "1 bar", "1/2", "1/4", "1/8" }, 2),
                { "tilt", "Lean", "Moves the whole sound left or right.", -100, 100, 0 },
                { "topOnly", "Top wider", "Makes the top wider than the middle.", 0, 100, 30 },
                onOff ("mono", "Check in mono", "Hear it like a phone or club does. Turn it off after."),
            },
            {
                { "Wide", "A safe wide sound.", {} },
                { "Mono to Stereo", "For a flat synth or vocal chop.", { { "amount", 60 }, { "make", 90 }, { "output", -1.5f } } },
                { "Hyperpop Wide", "Very wide top, solid bass.", { { "amount", 85 }, { "make", 65 }, { "topOnly", 80 }, { "lows", 200 }, { "output", -1.5f } } },
                { "8D Circles", "Spins around the listener. Use headphones.", { { "spin", 85 }, { "spinrate", 1 }, { "amount", 20 }, { "lows", 60 } } },
                { "Narrow It", "Makes room for wide things around it.", { { "amount", -60 }, { "make", 0 } } },
                { "Bass Fix", "Only puts the low end in the middle.", { { "amount", 0 }, { "make", 0 }, { "topOnly", 0 }, { "lows", 150 } } },
            }, { "Controls" }, false, 0 };
        return i;
    }

    void prepare (double rate) override
    {
        static const double ms[] = { 1.7, 3.1, 5.3, 7.9 };
        for (int k = 0; k < 4; ++k) blur[k].prepare ((int) (rate * ms[k] * 0.001));
        side.reset(); midTurn.reset(); topS.reset(); hp.reset(); ll = rr = lr = 0.0f;
    }

    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        static const double beats[] = { 16, 8, 4, 2, 1, 0.5 };
        const float w = v[amount] < 0.0f ? 1.0f + v[amount] / 100.0f : 1.0f + v[amount] / 100.0f * 1.4f;
        side.set (sr, v[lows]); midTurn.set (sr, v[lows]); topS.set (sr, 4000.0f); hp.set (sr, std::max (150.0f, v[lows]));
        const float made = v[make] / 100.0f * 0.75f * std::min (1.0f, w), top = v[topOnly] / 100.0f;
        for (int i = 0; i < n; ++i)
        {
            const float mid = 0.5f * (l[i] + r[i]), s = 0.5f * (l[i] - r[i]);
            // A smeared copy of the middle, added to one side and taken from the other.
            float d = hp.highpass (mid);
            for (auto& b : blur) d = b.process (d, 0.6f);
            float lo, hi, mlo, mhi, a, b;
            side.process (s + d * made, lo, hi);
            midTurn.process (mid, mlo, mhi);
            topS.process (hi, a, b);
            float m = mlo + mhi, sd = (a + b * (1.0f + top)) * w;
            float L = m + sd, R = m - sd;
            const float spinAmt = v[spin] / 100.0f;
            if (spinAmt > 0.001f || std::abs (v[tilt]) > 0.1f)
            {
                const float angle = kTau * (float) wrap1 ((t.ppq + t.beatsPerSample * i) / beats[(int) v[spinRate]]);
                const float p = juce::jlimit (-1.0f, 1.0f, std::sin (angle) * spinAmt + v[tilt] / 100.0f);
                const float behind = 1.0f - 0.25f * spinAmt * (0.5f - 0.5f * std::cos (angle));
                L *= std::min (1.0f, 1.0f - p) * behind; R *= std::min (1.0f, 1.0f + p) * behind;
            }
            ll += (L * L - ll) * 0.0002f; rr += (R * R - rr) * 0.0002f; lr += (L * R - lr) * 0.0002f;
            if (v[mono] > 0.5f) L = R = 0.5f * (L + R);
            l[i] = L; r[i] = R;
        }
        same.store (ll + rr > 1.0e-7f ? 2.0f * lr / (ll + rr) : 1.0f, std::memory_order_relaxed);
        for (int k = 0; k < kDots; ++k) if (k < n) { dots[(size_t) dot][0].store (l[k]); dots[(size_t) dot][1].store (r[k]); dot = (dot + 1) % (int) dots.size(); }
    }

    bool draw (juce::Graphics& g, juce::Rectangle<float> r) override
    {
        const float s = same.load();
        g.setColour (colours::ink);
        g.setFont (font (14.0f, true));
        g.drawText (s > 0.35f ? "Good in mono" : s > 0.0f ? "Very wide. Check it in mono" : "Too wide. Parts will vanish on a phone", r.removeFromTop (20.0f), juce::Justification::left);
        auto bar = r.removeFromBottom (16.0f);
        g.setColour (colours::paper); g.fillRoundedRectangle (bar, 8.0f);
        g.setColour (s > 0.35f ? colours::teal : colours::pink);
        g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * juce::jlimit (0.05f, 1.0f, 0.5f + 0.5f * s)), 8.0f);
        g.setColour (colours::ink); g.drawRoundedRectangle (bar, 8.0f, 2.0f);
        const auto c = r.getCentre();
        const float h = r.getHeight() * 0.48f;
        g.setColour (colours::pink);
        for (auto& d : dots)
        {
            const float a = juce::jlimit (-1.0f, 1.0f, d[0].load()), b = juce::jlimit (-1.0f, 1.0f, d[1].load());
            g.fillEllipse (c.x + (b - a) * h * 1.4f - 1.5f, c.y - (a + b) * 0.5f * h - 1.5f, 3.0f, 3.0f);
        }
        return true;
    }

private:
    static constexpr int kDots = 2;
    AllPass blur[4];
    Split side, midTurn, topS;
    Filter hp;
    float ll = 0, rr = 0, lr = 0;
    std::atomic<float> same { 1.0f };
    std::array<std::array<std::atomic<float>, 2>, 400> dots {};
    int dot = 0;
};
} // namespace msg::fx
