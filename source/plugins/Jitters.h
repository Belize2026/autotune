#pragma once
#include "fx/More.h"

namespace msg::fx
{
// Shakes the volume, the note and the brightness.
class Jitters : public Engine
{
public:
    enum { amount, vol, note, bright, sync, speed, uneven, late, apart };
    static const Info& info()
    {
        static const Info i {
            "Jitters", "Your sound is nervous and it shakes. It can shake the volume, the note and the brightness, all together.",
            {
                { "amount", "Nerves", "How nervous it is.", 0, 100, 60, "%" },
                { "vol", "Shaky volume", "Louder, quieter, louder, quieter.", 0, 100, 60 },
                { "note", "Shaky note", "Higher, lower, higher, lower.", 0, 100, 25 },
                { "bright", "Shaky light", "Brighter, darker, brighter, darker.", 0, 100, 0 },
                choice ("sync", "Shakes", "In time with your song, or as fast as you like.", { "At my speed", "1/4", "1/8", "1/8 triplet", "1/16", "1/16 triplet", "1/32" }, 0),
                { "speed", "My speed", "Used when Shakes is set to At my speed.", 1, 40, 6, "Hz" },
                { "uneven", "Uneven", "No two shakes are the same.", 0, 100, 25 },
                { "late", "Nerves come later", "The start of a note is steady. Then the shaking begins.", 0, 2000, 0, "ms" },
                { "apart", "Left and right apart", "The two sides shake at different times.", 0, 100, 0 },
            },
            {
                { "A Bit Nervous", "A soft shake.", {} },
                { "First Day Of School", "Shaky hands and a shaky voice.", { { "amount", 90 }, { "note", 60 }, { "uneven", 70 }, { "speed", 8 } } },
                { "End Of The Line", "Long notes start to shake.", { { "vol", 25 }, { "note", 70 }, { "late", 450 }, { "uneven", 10 }, { "amount", 80 } } },
                { "Strobe", "On and off, in time.", { { "sync", 4 }, { "vol", 100 }, { "note", 0 }, { "uneven", 0 }, { "amount", 100 } } },
                { "Old Guitar Amp", "Like a sixties amp.", { { "vol", 70 }, { "note", 0 }, { "speed", 5 }, { "uneven", 0 }, { "bright", 35 } } },
                { "Too Much Coffee", "Fast and all over the place.", { { "amount", 100 }, { "speed", 22 }, { "note", 45 }, { "bright", 60 }, { "uneven", 90 }, { "apart", 70 } } },
            }, { "Controls" }, false, 0 };
        return i;
    }
    void prepare (double rate) override { for (int c = 0; c < 2; ++c) { d[c].prepare ((int) (rate * 0.03)); lp[c].reset(); } env.setup (rate, 2.0f, 60.0f); env.reset(); hits.prepare (rate); free = 0; age = 0; }
    int latency() const override { return (int) (sr * kBase); }
    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        static const double beats[] = { 1, 1, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125 }; const int sy = (int) v[sync]; const double hz = sy > 0 ? t.bpm / 60.0 / beats[sy] : (double) v[speed]; const float a = v[amount] / 100.0f, vo = v[vol] / 100.0f * a, no = v[note] / 100.0f * a, br = v[bright] / 100.0f * a, un = v[uneven] / 100.0f;
        const float base = (float) latency(), depth = std::min (base * 0.8f, no * (float) (sr * 0.0062 / std::max (1.0, hz))), wait = v[late] * 0.001f * (float) sr, ramp = 0.25f * (float) sr;
        for (int i = 0; i < n; ++i)
        {
            const float m = 0.5f * (l[i] + r[i]); if (env.process (std::abs (m)) < 0.002f || hits.process (m, 0.45f)) age = 0; else age += 1; const float in = wait < 1 ? 1.0f : clamp01 ((age - wait) / ramp);
            free = sy > 0 ? (t.ppq + t.beatsPerSample * i) / beats[sy] : free + hz / sr; float* io[2] = { l + i, r + i };
            for (int c = 0; c < 2; ++c)
            {
                const double p = free + (c == 1 ? 0.5 * v[apart] / 100.0 : 0.0); const auto k = (juce::int64) std::floor (p); const float f = (float) (p - (double) k), s = soft (f), size = in * lerp (1.0f, lerp (0.15f, 1.3f, lerp (rnd (k), rnd (k + 1), f)), un), w = std::cos (kTau * f + un * 1.4f * (lerp (rnd (k + 7), rnd (k + 8), s) - 0.5f)) * size;
                d[c].push (*io[c]); float x = depth > 0.001f ? d[c].read (base + depth * w * 0.75f) : d[c].at ((int) base); x *= std::max (0.0f, 1.0f - vo * (0.5f - 0.5f * w)) * (1.0f + 0.25f * vo);
                if (br > 0.001f) { if ((i & 7) == 0) lp[c].set (sr, 17000.0f * std::exp2 (-5.0f * br * (0.5f - 0.5f * w)), 0.8f); x = lp[c].lowpass (x); } *io[c] = x; if (i == n - 1) shown[(size_t) c] = w * std::max ({ vo, no, br });
            }
        }
    }
    bool draw (juce::Graphics& g, juce::Rectangle<float> r) override
    {
        g.setColour (colours::ink); g.setFont (font (14.0f, true)); g.drawText ("How it feels", r.removeFromTop (20.0f), juce::Justification::left); const float s = std::min (r.getHeight() - 6.0f, 110.0f), w = calm::on() ? 0.0f : shown[0].load();
        const auto b = juce::Rectangle<float> (s, s).withCentre ({ r.getCentreX() + 12.0f * w, r.getCentreY() }); g.setColour (colours::pink); g.fillEllipse (b); g.setColour (colours::ink); g.drawEllipse (b, 3.0f); for (float q : { 0.32f, 0.68f }) { const auto e = juce::Rectangle<float> (s * 0.2f, s * 0.24f).withCentre ({ b.getX() + s * q, b.getY() + s * 0.4f }); g.setColour (juce::Colours::white); g.fillEllipse (e); g.setColour (colours::ink); g.drawEllipse (e, 2.0f); g.fillEllipse (e.withSizeKeepingCentre (s * 0.08f, s * 0.08f)); }
        juce::Path p; for (int k = 0; k <= 12; ++k) { const float x = b.getX() + s * (0.27f + 0.46f * (float) k / 12.0f), y = b.getY() + s * 0.72f + (k % 2 ? 1.0f : -1.0f) * s * 0.05f * (0.3f + std::abs (shown[1].load())); if (k == 0) p.startNewSubPath (x, y); else p.lineTo (x, y); } g.strokePath (p, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded)); return true;
    }
private:
    static constexpr double kBase = 0.006; static float soft (float x) { return x * x * (3.0f - 2.0f * x); } static float rnd (juce::int64 k) { auto x = (juce::uint32) k * 2654435761u + 12345u; x ^= x >> 15; x *= 2246822519u; x ^= x >> 13; return (float) (x >> 8) / 16777216.0f; }
    Delay d[2]; Filter lp[2]; Envelope env; HitFinder hits; double free = 0; float age = 0; std::array<std::atomic<float>, 2> shown {};
};
} // namespace msg::fx
