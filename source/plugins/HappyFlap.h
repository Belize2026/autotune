#pragma once
#include "fx/Parts.h"
#include "msg/Theme.h"

namespace msg::fx
{
// Happy hands. A fast, joyful flutter in volume, sides and pitch, always in time.
class HappyFlap : public Engine
{
public:
    enum { amount, speed, side, bend, bright, bursts, free_ };
    static const Info& info()
    {
        static const Info i {
            "Happy Flap", "When something is so good that your hands have to fly. A fast, happy flutter that stays in time with your song.",
            {
                { "amount", "How happy", "How strong the flutter is.", 0, 100, 65, "%" },
                choice ("speed", "Speed", "How fast it flaps. Slow, for once, is not better.", { "1/8", "1/8 triplet", "1/16", "1/16 triplet", "1/32", "1/32 triplet" }, 3),
                { "side", "Two hands", "It flaps between left and right.", 0, 100, 55 },
                { "bend", "Wiggle", "The notes wiggle too.", 0, 100, 25 },
                { "bright", "Wind", "Each flap opens the top a little.", 0, 100, 35 },
                choice ("bursts", "When", "All the time, or in happy bursts.", { "All the time", "Last beat of a bar", "Every other beat", "When it gets loud" }, 0),
                { "free", "Real hands", "Not perfect, like a person.", 0, 100, 15 },
            },
            {
                { "Happy Hands", "A quick flutter from side to side.", {} },
                { "Good News", "A burst at the end of every bar.", { { "bursts", 1 }, { "speed", 4 }, { "amount", 85 } } },
                { "Tiny Wings", "Very fast and light.", { { "speed", 5 }, { "amount", 45 }, { "bend", 40 }, { "side", 80 } } },
                { "Rave Gate", "Hard and in time.", { { "speed", 2 }, { "amount", 100 }, { "side", 0 }, { "free", 0 }, { "bend", 0 } } },
                { "It Is My Favourite Song", "Flaps when the song gets loud.", { { "bursts", 3 }, { "amount", 90 }, { "bright", 70 } } },
                { "Butterfly", "Soft wiggles.", { { "speed", 1 }, { "amount", 40 }, { "bend", 75 }, { "free", 45 } } },
            } };
        return i;
    }
    int latency() const override { return (int) (sr * 0.004); }
    void prepare (double rate) override { for (int c = 0; c < 2; ++c) { d[c].prepare ((int) (rate * 0.02)); lp[c].reset(); g[c] = 1; } on = 0; last = 1; slow = 0; quick = 0; excited = 0; }
    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        static const double grids[] = { 0.5, 1.0 / 3, 0.25, 1.0 / 6, 0.125, 1.0 / 12 }; const double grid = grids[(size_t) v[speed]]; const int when = (int) v[bursts]; const float s = v[side] / 100.0f, w = v[free_] / 100.0f, go = glideFor (sr, 1.2), swap = glideFor (sr, 12.0), wait = (float) (int) (sr * 0.004), dt = 1.0f / (float) sr, aa = v[amount] / 100.0f;
        const float fastG = glideFor (sr, 60.0), slowG = glideFor (sr, 1500.0); float a = on * aa; for (auto& f : lp) f.set (sr, lerp (18000.0f, 2200.0f, std::sqrt (v[bright] / 100.0f) * a * (0.5f - 0.5f * last)), 0.7f);
        for (int i = 0; i < n; ++i)
        {
            const double b = t.ppq + t.beatsPerSample * i, q = b / grid; const auto k = floorTo_ (q); const float x = (float) (q - (double) k), loud = std::max (std::abs (l[i]), std::abs (r[i])); quick += (loud - quick) * fastG; slow += (loud - slow) * slowG; excited = quick > slow * 1.25f && quick > 0.02f ? std::min (1.0f, excited + dt * 60.0f) : std::max (0.0f, excited - dt * 2.0f);
            const auto beat = floorTo_ (b); const bool yes = when == 0 || (when == 1 && ((beat % 4) + 4) % 4 == 3) || (when == 2 && (beat & 1) != 0) || (when == 3 && excited > 0.15f); on += ((yes ? 1.0f : 0.0f) - on) * swap; a = on * aa; const float human = 1.0f - 0.55f * w * r1 (k), late = x - 0.12f * w * r1 (k + 77);
            const float wave = std::cos (kTau * late); last = wave; const bool left = (floorTo_ (q + 0.5) & 1) != 0;
            for (int c = 0; c < 2; ++c)
            {
                const float mine = s * ((c == 0) == left ? 1.0f : -1.0f), open = clamp01 (0.5f + 0.75f * wave) , hand = clamp01 (lerp (open, open * clamp01 (0.5f + 0.5f * mine) * 1.35f, s)), to = 1.0f - a * human * (1.0f - hand); g[c] += (to - g[c]) * go;
                float* io = c == 0 ? l : r; d[c].push (io[i]); const float m = a * v[bend] / 100.0f; float y = m < 0.0005f ? d[c].at ((int) wait) : d[c].read (wait * (1.0f + 0.7f * m * std::sin (kTau * (x + (c == 0 ? 0.0f : 0.25f * s))))); const float o = std::min (1.0f, a * v[bright] / 100.0f * 8.0f); y = lerp (y, lp[c].lowpass (y), o); io[i] = softCeiling (y * g[c] * (1.0f + 0.25f * a));
            }
        }
        shown.store (a, std::memory_order_relaxed); phase.store (last, std::memory_order_relaxed);
    }
    bool draw (juce::Graphics& gr, juce::Rectangle<float> r) override
    {
        const float a = shown.load(), p = calm::on() ? 0.0f : phase.load() * a; gr.setColour (colours::ink); gr.setFont (font (14, true)); gr.drawText (a > 0.3f ? "Happy!" : "Waiting for something good", r.removeFromTop (20), juce::Justification::left); const auto c = r.getCentre(); const float s = std::min (r.getHeight() * 0.8f, 78.0f);
        for (int side_ = -1; side_ <= 1; side_ += 2) { juce::Path hand; hand.addRoundedRectangle (-0.24f * s, -0.15f * s, 0.48f * s, 0.5f * s, 0.16f * s); for (int f = 0; f < 4; ++f) hand.addRoundedRectangle (-0.24f * s + 0.125f * s * (float) f, -0.5f * s + (f == 0 || f == 3 ? 0.08f * s : 0.0f), 0.105f * s, 0.5f * s, 0.05f * s); juce::Path thumb; thumb.addRoundedRectangle (-0.055f * s, -0.32f * s, 0.11f * s, 0.36f * s, 0.05f * s); hand.addPath (thumb, juce::AffineTransform::rotation (0.9f * (float) -side_).translated (0.2f * s * (float) -side_, 0.12f * s));
            const auto m = juce::AffineTransform::rotation ((float) side_ * (0.25f + 0.55f * p)).translated (c.x + (float) side_ * s * 0.75f, c.y); gr.setColour (side_ < 0 ? colours::pink : colours::teal); gr.fillPath (hand, m); gr.setColour (colours::ink); gr.strokePath (hand, juce::PathStrokeType (2.2f), m); } return true;
    }
private:
    static juce::int64 floorTo_ (double x) { return (juce::int64) std::floor (x + 1.0e-7); }
    static float r1 (juce::int64 k) { auto h = (juce::uint32) (k & 0xffffff) * 2654435761u; h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; return (float) (h >> 8) / 16777216.0f; }
    Delay d[2]; Filter lp[2]; float g[2] { 1, 1 }, on = 0, slow = 0, quick = 0, excited = 0, last = 1; std::atomic<float> shown { 0.0f }, phase { 0.0f };
};
} // namespace msg::fx
