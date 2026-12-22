#pragma once
#include "fx/Tools.h"
#include "msg/Theme.h"

namespace msg::fx
{
// The bouncing "sidechain" sound with no routing at all.
class PumpIt : public Engine
{
public:
    enum { amount, rate, length, curve, late, where, filter, triplet };

    static const Info& info()
    {
        static const Info i {
            "Pump It", "Makes anything breathe with the beat, like it is ducking under a kick. No sidechain setup needed.",
            {
                { "amount", "Pump", "How far it drops on each beat.", 0, 100, 75, "%" },
                choice ("rate", "Speed", "How often it pumps. 1/4 is once every beat.", { "1 bar", "1/2", "1/4", "1/8", "1/16" }, 2),
                { "length", "Length", "How long it takes to come back up.", 5, 100, 70, "%" },
                { "curve", "Curve", "Left comes back fast then slows. Right stays down then snaps back.", -100, 100, 20 },
                { "late", "Timing", "Moves the dip earlier or later to fit your kick.", -50, 50, 0, "ms" },
                choice ("where", "Where", "Pump everything, only the bass, or only the top.", { "Everything", "Only the low end", "Only the top" }, 0),
                { "filter", "Muffle", "Also closes a filter on each beat, so it sounds underwater.", 0, 100, 0 },
                choice ("triplet", "Feel", "Pump on every beat, or in a galloping rhythm.", { "Straight", "Every other beat", "Gallop" }, 0),
            },
            {
                { "House Pump", "The normal pump on every beat.", {} },
                { "Hyperpop Slam", "Very deep and quick.", { { "amount", 100 }, { "length", 55 }, { "curve", 45 } } },
                { "Gentle Breathing", "Just a little movement.", { { "amount", 35 }, { "length", 90 }, { "curve", 0 } } },
                { "Bass Ducker", "Clears space for the kick only in the low end.", { { "amount", 95 }, { "where", 1 }, { "length", 40 } } },
                { "Underwater Rave", "Muffled dips.", { { "filter", 85 }, { "amount", 50 }, { "length", 80 } } },
                { "Fast Flutter", "Quick 1/16 pumping.", { { "rate", 4 }, { "length", 75 }, { "amount", 85 } } },
                { "Gallop", "Horse style rhythm for hardcore.", { { "triplet", 2 }, { "amount", 90 }, { "length", 75 } } },
            }, { "Controls" }, false, false };
        return i;
    }

    // Level over one pump: starts at 0 (fully down) and rises to 1.
    static float shape (float p, float len, float c)
    {
        const float x = juce::jlimit (0.0f, 1.0f, p / std::max (0.02f, len));
        const float bent = std::pow (x, std::exp2 (c * 2.0f));
        return bent * bent * (3.0f - 2.0f * bent);
    }

    void prepare (double) override { gain = 1.0f; for (auto& s : split) { s.set (sr, 180.0f); s.reset(); } for (auto& f : lp) f.reset(); }

    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        static const double beats[] = { 4, 2, 1, 0.5, 0.25 };
        const double len = beats[(int) v[rate]];
        const int w = (int) v[where], feel = (int) v[triplet];
        const float a = v[amount] / 100.0f, muffle = v[filter] / 100.0f;
        for (int i = 0; i < n; ++i)
        {
            const double pos = (t.ppq + t.beatsPerSample * (i - v[late] * 0.001 * sr)) / len;
            double p = wrap1 (pos);
            if (feel == 1) p = wrap1 (pos * 0.5) * 2.0;                                    // skips every other beat
            if (feel == 2) { const double q = wrap1 (pos) * 4.0; p = q < 2.0 ? q * 0.5 : wrap1 (q) ; }   // long, short, short
            const float s = shape ((float) std::min (1.0, p), v[length] / 100.0f, v[curve] / 100.0f);
            // About 2 ms of glide keeps the drop from clicking.
            gain += (s - gain) * (float) (1.0 / (sr * 0.0015));
            const float g = 1.0f - a * (1.0f - gain);
            if ((i & 7) == 0) for (auto& f : lp) f.set (sr, 20000.0f * std::pow (0.012f, muffle * (1.0f - gain)), 0.8f);
            float* io[2] = { l + i, r + i };
            for (int c = 0; c < 2; ++c)
            {
                float x = *io[c];
                if (w == 0) x *= g;
                else { float lo, hi; split[c].process (x, lo, hi); x = w == 1 ? lo * g + hi : lo + hi * g; }
                *io[c] = muffle > 0.001f ? lp[c].lowpass (x) : x;
            }
        }
        phase.store ((float) wrap1 (t.ppq / len), std::memory_order_relaxed);
        for (int i = 0; i < 4; ++i) seen[(size_t) i].store (v[i == 0 ? amount : i == 1 ? length : curve], std::memory_order_relaxed);
    }

    bool draw (juce::Graphics& g, juce::Rectangle<float> r) override
    {
        g.setColour (colours::ink);
        g.setFont (font (14.0f, true));
        g.drawText ("Volume over each beat", r.removeFromTop (20.0f), juce::Justification::left);
        const float a = seen[0].load() / 100.0f;
        juce::Path p;
        p.startNewSubPath (r.getBottomLeft());
        for (int i = 0; i <= 100; ++i)
        {
            const float x = (float) i / 100.0f;
            p.lineTo (r.getX() + r.getWidth() * x, r.getBottom() - r.getHeight() * 0.95f * (1.0f - a * (1.0f - shape (x, seen[1].load() / 100.0f, seen[2].load() / 100.0f))));
        }
        p.lineTo (r.getBottomRight());
        p.closeSubPath();
        g.setColour (colours::pink);
        g.fillPath (p);
        g.setColour (colours::ink);
        g.strokePath (p, juce::PathStrokeType (2.0f));
        g.fillRect (r.getX() + r.getWidth() * phase.load(), r.getY(), 3.0f, r.getHeight());
        return true;
    }

private:
    Split split[2];
    Filter lp[2];
    float gain = 1.0f;
    std::atomic<float> phase { 0.0f };
    std::array<std::atomic<float>, 4> seen {};
};
} // namespace msg::fx
