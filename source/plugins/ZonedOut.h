#pragma once
#include "fx/More.h"

namespace msg::fx
{
// The longer a sound goes on, the further away you drift. A new sound brings you straight back.
class ZonedOut : public Engine
{
public:
    enum { amount, time, size, dull, back, float_, bass };
    float louder (const float* v) const override { return 3.0f * v[amount] / 100.0f; }
    static const Info& info()
    {
        static const Info i {
            "Zoned Out", "Hold a note and the world slowly drifts away. When something new happens, you are back in the room at once.",
            {
                { "amount", "How far away", "How far you drift.", 0, 100, 70, "%" },
                { "time", "Drift time", "How long until you are gone.", 0.2f, 6, 1.4f, "s" },
                { "size", "Size of the dream", "How big the space is.", 0, 100, 65 },
                { "dull", "Voices get dull", "Like people talking while you look out of the window.", 0, 100, 60 },
                choice ("back", "What wakes you", "What brings you back into the room.", { "A new sound", "Every beat", "Every bar", "Nothing" }, 0),
                { "float", "Floating", "The dream moves and bends a little.", 0, 100, 35 },
                { "bass", "Feet on the ground", "Bass stays dry and clear.", 0, 100, 50 },
            },
            {
                { "Looking Out The Window", "Long notes drift away.", {} },
                { "Sorry, What Did You Say", "Drifts fast, wakes fast.", { { "time", 0.4f }, { "amount", 85 }, { "size", 45 }, { "output", -3.5f } } },
                { "Long Bus Ride", "Slow, big and dreamy.", { { "time", 4 }, { "size", 95 }, { "amount", 90 }, { "float", 60 }, { "output", 1 } } },
                { "Drift Every Bar", "A wave that starts again each bar.", { { "back", 2 }, { "time", 1.8f }, { "amount", 85 }, { "output", -1.5f } } },
                { "Never Came Back", "Always far away.", { { "back", 3 }, { "amount", 100 }, { "size", 85 }, { "dull", 80 }, { "output", -6 } } },
                { "Clear Words", "Every word starts close and ends far.", { { "time", 0.7f }, { "dull", 35 }, { "amount", 60 }, { "bass", 80 }, { "output", -1 } } },
            } };
        return i;
    }
    void prepare (double rate) override { rm.prepare (rate); finder.prepare (rate); for (int c = 0; c < 2; ++c) { lp[c].reset(); lo[c].reset(); lo[c].set (rate, 160.0f); d[c].prepare ((int) (rate * 0.05)); } gone = 0; waking = 0; turn = 0; last = -1; level.setup (rate, 3.0f, 200.0f); level.reset(); }
    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        const float a = v[amount] / 100.0f, dt = 1.0f / (float) sr, grow = dt / v[time], wake = std::exp (-dt / 0.018f), b = v[bass] / 100.0f, sz = v[size] / 100.0f; const int what = (int) v[back]; const auto k = what == 1 ? floorTo (t.ppq) : what == 2 ? floorTo (t.ppq / 4.0) : 0; if (k != last) { if (last >= 0 && (what == 1 || what == 2)) waking = 0.09f; last = k; }
        const float e0 = smooth (gone) * a; for (auto& f : lp) f.set (sr, 19000.0f * std::pow (0.04f, e0 * v[dull] / 100.0f), 0.65f); const float dark = std::min (1.0f, e0 * v[dull] / 100.0f * 10.0f);
        for (int i = 0; i < n; ++i)
        {
            const float x[2] = { l[i], r[i] }, big = level.process (std::max (std::abs (x[0]), std::abs (x[1]))); if (finder.process (x[0] + x[1], 0.7f, 90.0f) && what == 0) waking = 0.09f; if (waking > 0) { waking -= dt; gone *= wake; } else if (big > 0.004f) gone = std::min (1.0f, gone + grow); const float e = smooth (gone) * a;
            turn = wrapF (turn + 0.27f * dt); float y[2], low[2]; for (int c = 0; c < 2; ++c) { float hi; lo[c].process (x[c], low[c], hi); low[c] *= b; y[c] = b < 0.002f ? x[c] : x[c] - low[c]; d[c].push (y[c]); const float m = e * v[float_] / 100.0f; if (m > 0.0005f) y[c] = lerp (y[c], d[c].read ((float) sr * (0.010f + 0.0085f * std::sin (kTau * wrapF (turn + 0.25f * (float) c)))), std::min (1.0f, m * 4.0f)); y[c] = lerp (y[c], lp[c].lowpass (y[c]), dark); }
            float p, q; rm.process (y[0] * e, y[1] * e, 1.0f + 7.5f * sz, 0.4f + 0.6f * sz, 0.45f, p, q); const float dry = 1.0f - 0.92f * e; l[i] = softCeiling (y[0] * dry + p * 2.4f + low[0]); r[i] = softCeiling (y[1] * dry + q * 2.4f + low[1]);
        }
        shown.store (smooth (gone) * a, std::memory_order_relaxed);
    }
    bool draw (juce::Graphics& g, juce::Rectangle<float> r) override
    {
        const float e = shown.load(); g.setColour (colours::ink); g.setFont (font (14, true)); g.drawText (e < 0.15f ? "Here" : e < 0.5f ? "Drifting" : "Far away", r.removeFromTop (20), juce::Justification::left); const auto w = juce::Rectangle<float> (std::min (r.getWidth(), 150.0f), r.getHeight() - 6).withCentre (r.getCentre()); juce::Path clip; clip.addRoundedRectangle (w, 12); { juce::Graphics::ScopedSaveState s (g); g.reduceClipRegion (clip); g.setColour (colours::tealLt); g.fillRect (w); g.setColour (colours::teal); g.fillEllipse (w.getX() - 30, w.getBottom() - 26, w.getWidth() + 60, 90);
          const float size_ = juce::jmap (e, 46.0f, 7.0f), x = w.getCentreX() + e * w.getWidth() * 0.27f, y = w.getCentreY() - e * w.getHeight() * 0.25f; g.setColour (colours::pink); g.fillEllipse (juce::Rectangle<float> (size_, size_).withCentre ({ x, y })); g.setColour (colours::ink); g.drawEllipse (juce::Rectangle<float> (size_, size_).withCentre ({ x, y }), 2); g.drawLine (x, y + size_ * 0.5f, x, y + size_ * 0.5f + size_ * 0.9f, 1.6f); } g.setColour (colours::ink); g.drawRoundedRectangle (w, 12, 3); return true;
    }
private:
    static float smooth (float x) { return x * x * (3.0f - 2.0f * x); }
    Room rm; HitFinder finder; Filter lp[2]; Split lo[2]; Delay d[2]; Envelope level; float gone = 0, turn = 0, waking = 0; juce::int64 last = -1; std::atomic<float> shown { 0.0f };
};
} // namespace msg::fx
