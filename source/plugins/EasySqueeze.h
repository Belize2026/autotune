#pragma once
#include "fx/Parts.h"
#include "msg/Theme.h"

namespace msg::fx
{
// A compressor with one important knob.
class EasySqueeze : public Engine
{
public:
    enum { amount, style, hit, relax, lows, breathe, colour, makeup };

    static const Info& info()
    {
        static const Info i {
            "Easy Squeeze", "A compressor without the maths. It makes quiet and loud parts closer together, so everything sounds steady and strong.",
            {
                { "amount", "Squeeze", "How hard it holds the sound. Watch the pink bar: a small amount of movement is usually enough.", 0, 100, 45, "%" },
                choice ("style", "Style", "What kind of hands are squeezing.", { "Smooth vocal", "Punchy drums", "Glue it together", "Pump and breathe", "Crush it" }, 0),
                { "hit", "Let hits through", "Turn up to keep the snap at the start of each sound.", 0, 100, 40 },
                { "relax", "Let go", "Low lets go fast and sounds exciting. High is slow and calm.", 0, 100, 45 },
                { "lows", "Ignore bass", "Stops a big kick or 808 from pushing everything down.", 0, 100, 40 },
                { "breathe", "Your sound too", "Mixes in your sound from before the squeeze, for natural weight.", 0, 100, 0 },
                { "colour", "Warm", "Adds a little warmth when it works hard.", 0, 100, 20 },
                onOff ("makeup", "Same loudness", "Keeps it as loud as before, so you can hear the real difference.", true),
            },
            {
                { "Steady Vocal", "Every word is easy to hear.", {} },
                { "In Your Face Vocal", "Close, loud and modern.", { { "amount", 80 }, { "hit", 15 }, { "relax", 20 }, { "lows", 60 } } },
                { "Snappy Drums", "Keeps the snap and lifts the rest.", { { "style", 1 }, { "amount", 55 }, { "hit", 75 }, { "relax", 25 } } },
                { "Whole Song Glue", "Gently holds a mix together.", { { "style", 2 }, { "amount", 30 }, { "hit", 70 }, { "relax", 60 }, { "lows", 70 } } },
                { "French Pump", "Everything breathes with the kick.", { { "style", 3 }, { "amount", 75 }, { "hit", 10 }, { "lows", 0 } } },
                { "New York Drums", "Crushed drums under your normal drums.", { { "style", 4 }, { "amount", 90 }, { "breathe", 60 }, { "colour", 50 } } },
            } };
        return i;
    }

    void prepare (double rate) override { gr = 0.0f; slow = 0.0f; for (int c = 0; c < 2; ++c) { side[c].reset(); dc[c].reset(); } in.setup (rate, 60.0f, 500.0f); out.setup (rate, 60.0f, 500.0f); in.reset(); out.reset(); make = 1.0f; level = 0.0f; }

    void process (float* l, float* r, int n, const float* v, const Transport&) override
    {
        struct Style { float ratio, knee, attack, release, reach; }; static const Style all[] = { { 3.5f, 10, 6, 130, 30 }, { 4.5f, 5, 4, 90, 28 }, { 2.0f, 12, 15, 220, 22 }, { 7.0f, 6, 3, 260, 34 }, { 20.0f, 3, 0.6f, 60, 40 } };
        const auto& s = all[(size_t) v[style]]; const float a = v[amount] / 100.0f, line = -6.0f - s.reach * a, up = glideFor (sr, s.attack * std::pow (12.0f, v[hit] / 100.0f) * 0.4f), down = glideFor (sr, s.release * std::pow (7.0f, v[relax] / 100.0f - 0.45f)), hp = 20.0f * std::pow (15.0f, v[lows] / 100.0f), warm = v[colour] / 100.0f, back = v[breathe] / 100.0f; const float slope = (1.0f - 1.0f / s.ratio) * std::min (1.0f, a * 6.0f); for (auto& f : side) f.set (sr, hp);
        for (int i = 0; i < n; ++i)
        {
            const float x[2] = { l[i], r[i] }, key = std::max (std::abs (side[0].highpass (x[0])), std::abs (side[1].highpass (x[1]))); const float db = gainToDb (key + 1.0e-6f), over = db - line; float want = over <= -s.knee * 0.5f ? 0.0f : over >= s.knee * 0.5f ? over * slope : slope * (over + s.knee * 0.5f) * (over + s.knee * 0.5f) / (2.0f * s.knee);
            gr += (want - gr) * (want > gr ? up : down); slow += (gr - slow) * 0.00004f; const float g = dbToGain (-gr); shown.store (gr, std::memory_order_relaxed);
            float y[2]; for (int c = 0; c < 2; ++c) { const float d = 1.0f + warm * (0.4f + 0.12f * gr); y[c] = x[c] * g; if (warm > 0.003f && a > 0.003f) y[c] = lerp (y[c], dc[c].process (std::tanh (y[c] * d + 0.08f * warm) / d), std::min (1.0f, a * 10.0f) * warm); }
            const float p = in.process (0.5f * (x[0] * x[0] + x[1] * x[1])), q = out.process (0.5f * (y[0] * y[0] + y[1] * y[1])), to = a < 0.003f ? 1.0f : v[makeup] > 0.5f ? juce::jlimit (0.7f, 8.0f, std::sqrt ((p + 1.0e-7f) / (q + 1.0e-7f))) : 1.0f; make += (to - make) * 0.0003f;
            float* io[2] = { l + i, r + i }; for (int c = 0; c < 2; ++c) { float z = y[c] * make; z = z * (1.0f - 0.4f * back) + x[c] * back * 0.6f; *io[c] = std::abs (z) < 0.98f || a < 0.003f ? z : softCeiling (z); }
        }
    }
    bool draw (juce::Graphics& g, juce::Rectangle<float> r) override
    {
        const float a = shown.load(); g.setColour (colours::ink); g.setFont (font (14.0f, true)); g.drawText ("Pushing down " + juce::String (a, 1) + " dB", r.removeFromTop (22.0f), juce::Justification::left); g.setFont (font (12.5f)); g.drawText (a < 1.0f ? "Resting" : a < 7.0f ? "A nice amount" : a < 13.0f ? "Strong" : "Very strong. Is that what you want?", r.removeFromBottom (20.0f), juce::Justification::left);
        auto b = r.withSizeKeepingCentre (r.getWidth(), 30.0f); g.setColour (colours::paper); g.fillRoundedRectangle (b, 8.0f); g.setColour (colours::pink); g.fillRoundedRectangle (b.withWidth (b.getWidth() * clamp01 (a / 20.0f)), 8.0f); g.setColour (colours::ink); g.drawRoundedRectangle (b, 8.0f, 2.0f); return true;
    }
private:
    Filter side[2]; DcBlock dc[2]; Envelope in, out; float gr = 0.0f, slow = 0.0f, make = 1.0f, level = 0.0f; std::atomic<float> shown { 0.0f };
};
} // namespace msg::fx
