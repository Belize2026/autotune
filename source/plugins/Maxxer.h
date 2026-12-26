#pragma once
#include "fx/Tools.h"
#include "msg/Theme.h"

namespace msg::fx
{
// Pushes quiet parts up and loud parts down in three bands. The loud, shiny hyperpop sound.
class Maxxer : public Engine
{
public:
    enum { amount, up, down, speed, low, mid, high, drive, loud };

    float louder (const float* v) const override { return 6.0f * v[amount] * v[amount] / 10000.0f; }
    static const Info& info()
    {
        static const Info i {
            "Maxxer", "Makes everything loud all the time, even the quiet details. The shiny, maxed out hyperpop sound.",
            {
                { "amount", "Maxx", "How maxed out it is. Small amounts already do a lot.", 0, 100, 40, "%" },
                { "up", "Lift quiet", "Brings up quiet details, breaths and tails.", 0, 100, 70 },
                { "down", "Hold loud", "Keeps loud parts under control.", 0, 100, 70 },
                { "speed", "Speed", "Low is slow and smooth, high is fast and gritty.", 0, 100, 55 },
                { "low", "Low", "Volume of the low part.", -12, 12, 0, "dB" },
                { "mid", "Mid", "Volume of the middle part.", -12, 12, 0, "dB" },
                { "high", "High", "Volume of the top part.", -12, 12, 0, "dB" },
                { "drive", "Drive", "Adds some dirt at the end.", 0, 100, 10 },
                { "loud", "Loud", "Pushes it into a limiter, so it gets louder without clipping.", 0, 18, 3, "dB" },
            },
            {
                { "Shiny", "Bright and loud, still clean.", {} },
                { "Full Hyperpop", "Everything at the front.", { { "amount", 80 }, { "high", 3 }, { "speed", 70 }, { "loud", 5 }, { "drive", 25 }, { "output", -1 } } },
                { "Vocal Maxx", "Every breath is loud.", { { "amount", 50 }, { "low", -3 }, { "high", 1 }, { "up", 85 }, { "speed", 60 }, { "output", 1.5f } } },
                { "Synth Glue", "Slow and smooth.", { { "amount", 45 }, { "speed", 20 }, { "drive", 0 }, { "output", 1 } } },
                { "Angry Bass", "For growly basses.", { { "amount", 90 }, { "low", 2 }, { "mid", 3 }, { "high", 2 }, { "drive", 55 }, { "speed", 85 } } },
                { "Just a Touch", "Light enough for a whole song.", { { "amount", 18 }, { "loud", 1 }, { "drive", 0 }, { "speed", 35 } } },
            } };
        return i;
    }

    void prepare (double rate) override
    {
        for (int c = 0; c < 2; ++c) { a1[c].set (rate, 120.0f); a2[c].set (rate, 2500.0f); fix[c].set (rate, 2500.0f); a1[c].reset(); a2[c].reset(); fix[c].reset(); }
        for (auto& e : env) e.reset();
        lastSpeed = -1.0f; os.prepare(); lim.prepare (rate, -0.5f);
    }
    int latency() const override { return os.latency() + lim.latencySamples(); }

    void process (float* l, float* r, int n, const float* v, const Transport&) override
    {
        if (std::abs (v[speed] - lastSpeed) > 0.5f)
        {
            lastSpeed = v[speed];
            const float s = std::pow (0.06f, v[speed] / 100.0f);
            env[0].setup (sr, 45.0f * s + 2.0f, 380.0f * s + 30.0f); env[1].setup (sr, 25.0f * s + 1.0f, 300.0f * s + 15.0f); env[2].setup (sr, 14.0f * s + 0.5f, 200.0f * s + 8.0f);
        }
        static const float downAt[3] = { -22, -24, -28 }, upAt[3] = { -30, -32, -36 }, make[3] = { 7, 6, 8 };
        const float a = v[amount] / 100.0f, u = v[up] / 100.0f, dn = v[down] / 100.0f;
        float trim[3] = { dbToGain (v[low]), dbToGain (v[mid]), dbToGain (v[high]) };
        for (int i = 0; i < n; ++i)
        {
            float b[2][3];
            float* io[2] = { l + i, r + i };
            for (int c = 0; c < 2; ++c)
            {
                float lo, rest, junkL, junkH;
                a1[c].process (*io[c], lo, rest);
                a2[c].process (rest, b[c][1], b[c][2]);
                fix[c].process (lo, junkL, junkH);
                b[c][0] = junkL + junkH;      // the low part takes the same turn as the others, so they add up flat
            }
            for (int k = 0; k < 3; ++k)
            {
                const float db = gainToDb (env[k].process (std::max (std::abs (b[0][k]), std::abs (b[1][k]))));
                float g = 0.0f;
                if (db > downAt[k]) g -= (db - downAt[k]) * 0.92f * dn;
                if (db < upAt[k]) g += std::min (30.0f, (upAt[k] - db) * 0.85f) * u * juce::jlimit (0.0f, 1.0f, (db + 78.0f) / 18.0f);   // leave silence alone
                g += make[k] * dn;
                g *= a;
                if (i == 0) moves[(size_t) k].store (g, std::memory_order_relaxed);
                const float lin = dbToGain (g) * trim[k];
                b[0][k] *= lin; b[1][k] *= lin;
            }
            l[i] = b[0][0] + b[0][1] + b[0][2]; r[i] = b[1][0] + b[1][1] + b[1][2];
        }
        const float d = 1.0f + std::pow (v[drive] / 100.0f, 1.5f) * 8.0f, t = 1.0f / std::pow (d, 0.6f);
        os.process (l, r, n, [=] (float x, int) { return d > 1.001f ? std::tanh (x * d) * t : x; });
        const float push = dbToGain (v[loud]);
        for (int i = 0; i < n; ++i) { l[i] *= push; r[i] *= push; lim.process (l[i], r[i]); }
    }

    bool draw (juce::Graphics& g, juce::Rectangle<float> r) override
    {
        g.setColour (colours::ink);
        g.setFont (font (14.0f, true));
        g.drawText ("Turning up or down", r.removeFromTop (20.0f), juce::Justification::left);
        static const char* names[] = { "Low", "Mid", "High" };
        auto labels = r.removeFromBottom (18.0f);
        for (int k = 0; k < 3; ++k)
        {
            auto b = r.withWidth (r.getWidth() / 3.0f).translated (r.getWidth() / 3.0f * (float) k, 0.0f).reduced (10.0f, 3.0f);
            g.setColour (colours::paper); g.fillRoundedRectangle (b, 8.0f);
            const float m = juce::jlimit (-1.0f, 1.0f, moves[(size_t) k].load() / 20.0f), h = std::abs (m) * b.getHeight() * 0.5f;
            g.setColour (m > 0.0f ? colours::teal : colours::pink);
            g.fillRect (b.getX() + 2.0f, m > 0.0f ? b.getCentreY() - h : b.getCentreY(), b.getWidth() - 4.0f, h);
            g.setColour (colours::ink); g.drawRoundedRectangle (b, 8.0f, 2.0f);
            g.fillRect (b.getX(), b.getCentreY() - 1.0f, b.getWidth(), 2.0f);
            g.setFont (font (13.0f, true));
            g.drawText (names[k], labels.withWidth (labels.getWidth() / 3.0f).translated (labels.getWidth() / 3.0f * (float) k, 0.0f), juce::Justification::centred);
        }
        return true;
    }

private:
    Split a1[2], a2[2], fix[2];
    Envelope env[3];
    Oversampled os;
    LookaheadLimiter lim;
    float lastSpeed = -1.0f;
    std::array<std::atomic<float>, 3> moves {};
};
} // namespace msg::fx
