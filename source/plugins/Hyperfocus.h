#pragma once
#include "fx/More.h"

namespace msg::fx
{
// Shines a light on one part of the sound. That part gets close and huge. Everything else fades away.
class Hyperfocus : public Engine
{
public:
    enum { focus, place, width, lock, rest, far_, glow };
    static constexpr int kBands = 28;
    static const Info& info()
    {
        static const Info i {
            "Hyperfocus", "Pick one thing. It gets huge and clear, and the rest of the world disappears. Drag the light, or let it find the loudest thing.",
            {
                { "focus", "Focus", "How deep you go. Draw this for a big moment.", 0, 100, 75, "%" },
                { "place", "What you focus on", "Low is bass, middle is voices, high is sparkle. You can drag the light.", 60, 12000, 900, "Hz" },
                { "width", "Size of the light", "Small picks out one note. Big keeps a whole voice.", 0, 100, 45 },
                choice ("lock", "The light", "It can look for the loudest thing by itself.", { "Stays where I put it", "Finds the loudest" }, 0),
                { "rest", "The world gets quiet", "How much everything else is turned down.", 0, 100, 70 },
                { "far", "The world gets far", "Everything else sounds like it is in another room.", 0, 100, 55 },
                { "glow", "Glow", "The thing you focus on gets rich and warm.", 0, 100, 40 },
            },
            {
                { "Only This", "One thing is clear.", {} },
                { "Lost In The Melody", "Finds the loudest note by itself.", { { "lock", 1 }, { "width", 25 }, { "glow", 60 } } },
                { "Bass Brain", "Only the low end matters.", { { "place", 85 }, { "width", 55 }, { "glow", 65 }, { "rest", 60 } } },
                { "Forgot To Eat", "Very deep. The world is gone.", { { "focus", 100 }, { "rest", 95 }, { "width", 30 }, { "glow", 70 } } },
                { "Tiny Sparkle", "Only the top.", { { "place", 7500 }, { "width", 60 }, { "rest", 80 } } },
                { "Half Listening", "The world is still there.", { { "focus", 50 }, { "rest", 35 }, { "far", 80 } } },
            }, { "Controls" }, false, 1, 190 };
        return i;
    }
    void prepare (double rate) override { for (auto& c : cut) for (auto& f : c) f.reset(); for (auto& f : dull) f.reset(); rm.prepare (rate); for (int b = 0; b < kBands; ++b) { bank[b].reset(); bank[b].set (rate, std::min ((float) rate * 0.42f, hzOf (b)), 3.2f); env[b] = 0; } at = 0; for (auto& d : dc) d.reset(); }
    void process (float* l, float* r, int n, const float* v, const Transport&) override
    {
        const float a = v[focus] / 100.0f, dt = (float) n / (float) sr; int best = 0; float top = 0; for (int b = 0; b < kBands; ++b) { const float w = env[b] * (0.7f + 0.3f * std::min (1.0f, (float) b / 6.0f)); if (w > top) { top = w; best = b; } }
        const float want = v[lock] > 0.5f && top > 0.003f ? hzOf (best) : v[place]; if (at < 1) at = want; at *= std::pow (want / at, std::min (1.0f, dt * 9.0f)); const float half = std::exp2 (0.12f + 1.6f * v[width] / 100.0f), lo = std::max (15.0f, at / half), hi = std::min ((float) sr * 0.45f, at * half);
        for (auto& c : cut) { c[0].set (sr, lo, 0.54f); c[1].set (sr, lo, 1.3f); c[2].set (sr, hi, 0.54f); c[3].set (sr, hi, 1.3f); } const float f = v[far_] / 100.0f * a, quiet = dbToGain (-38.0f * a * v[rest] / 100.0f), big = dbToGain (5.0f * a + 3.0f * (1.0f - v[width] / 100.0f) * a), g = v[glow] / 100.0f * a, drive = 1.0f + 3.0f * g; for (auto& q : dull) q.set (sr, 19000.0f * std::pow (0.045f, f), 0.6f);
        const float fall = std::exp (-1.0f / ((float) sr * 0.12f));
        for (int i = 0; i < n; ++i)
        {
            const float x[2] = { l[i], r[i] }, m = 0.5f * (x[0] + x[1]); for (int b = 0; b < kBands; ++b) env[b] = std::max (std::abs (bank[b].bandpass (m)), env[b] * fall); float y[2], z[2];
            for (int c = 0; c < 2; ++c) { float q = cut[c][0].highpass (x[c]); q = cut[c][1].highpass (q); q = cut[c][2].lowpass (q); q = cut[c][3].lowpass (q); q *= big; y[c] = g < 0.003f ? q : lerp (q, dc[c].process ((std::tanh (q * drive + 0.15f * g) - std::tanh (0.15f * g)) / std::pow (drive, 0.6f)), std::min (1.0f, g * 3.0f)); z[c] = f < 0.002f ? x[c] : lerp (x[c], dull[c].lowpass (x[c]), std::min (1.0f, f * 6.0f)); }
            float ra, rb; rm.process (z[0] * f, z[1] * f, 1.1f, 0.6f, 0.35f, ra, rb); l[i] = softCeiling ((z[0] * (1.0f - 0.5f * f) + 1.2f * ra) * quiet + y[0] * a); r[i] = softCeiling ((z[1] * (1.0f - 0.5f * f) + 1.2f * rb) * quiet + y[1] * a);
        }
        for (int b = 0; b < kBands; ++b) seen[(size_t) b].store (env[b], std::memory_order_relaxed);
        shownAt.store (at, std::memory_order_relaxed);
    }
    std::unique_ptr<juce::Component> createExtra (FxProcessor& p) override { return std::make_unique<View> (*this, p); }
    float lookingAt() const { return shownAt.load(); }
private:
    static float hzOf (int b) { return 60.0f * std::pow (200.0f, (float) b / (float) (kBands - 1)); }
    class View : public juce::Component, private juce::Timer
    {
    public:
        View (Hyperfocus& e, FxProcessor& p) : engine (e), proc (p) { startTimerHz (30); }
        void paint (juce::Graphics& g) override
        {
            const auto b = getLocalBounds().toFloat().withTrimmedRight (4).reduced (1.5f); const float a = getControl (proc, "focus") / 100.0f, w = b.getWidth() / (float) kBands, x = place (engine.lookingAt()), half = (0.12f + 1.6f * getControl (proc, "width") / 100.0f) / std::log2 (200.0f) * b.getWidth(); g.setColour (colours::ink.interpolatedWith (colours::soft, 1.0f - a)); g.fillRoundedRectangle (b, 12);
            { juce::Graphics::ScopedSaveState save (g); juce::Path clip; clip.addRoundedRectangle (b, 12); g.reduceClipRegion (clip); juce::Path beam; beam.startNewSubPath (x - 10, b.getY()); beam.lineTo (x + 10, b.getY()); beam.lineTo (x + half, b.getBottom()); beam.lineTo (x - half, b.getBottom()); beam.closeSubPath(); g.setColour (colours::yellow); g.fillPath (beam);
              for (int k = 0; k < kBands; ++k) { shown[(size_t) k] += (juce::jlimit (0.0f, 1.0f, (gainToDb (engine.seen[(size_t) k].load() + 1.0e-5f) + 60.0f) / 56.0f) - shown[(size_t) k]) * 0.35f; const float h = std::max (4.0f, shown[(size_t) k] * (b.getHeight() - 30)), cx = b.getX() + w * ((float) k + 0.5f); g.setColour (std::abs (cx - x) < half ? colours::pink : colours::teal.withAlpha (1.0f - 0.65f * a)); g.fillRoundedRectangle (cx - w * 0.38f, b.getBottom() - h, w * 0.76f, h + 6, 4); } }
            g.setColour (colours::ink); g.drawRoundedRectangle (b, 12, 2.5f); g.setColour (a > 0.5f ? colours::paper : colours::ink); g.setFont (font (13, true)); g.drawText ("Drag the light", b.reduced (12, 7), x < b.getCentreX() ? juce::Justification::topRight : juce::Justification::topLeft);
        }
        void mouseDown (const juce::MouseEvent& e) override { mouseDrag (e); }
        void mouseDrag (const juce::MouseEvent& e) override { if (getControl (proc, "lock") > 0.5f) setControl (proc, "lock", 0); setControl (proc, "place", 60.0f * std::pow (200.0f, clamp01 ((float) e.x / ((float) getWidth() - 4.0f)))); }
    private:
        float place (float hz) const { return ((float) getWidth() - 4.0f) * std::log (std::max (60.0f, hz) / 60.0f) / std::log (200.0f); }
        void timerCallback() override { repaint(); }
        Hyperfocus& engine; FxProcessor& proc; std::array<float, kBands> shown {};
    };
    Filter cut[2][4], dull[2], bank[kBands]; Room rm; DcBlock dc[2]; float env[kBands] {}, at = 0; std::array<std::atomic<float>, kBands> seen {}; std::atomic<float> shownAt { 900.0f };
};
} // namespace msg::fx
