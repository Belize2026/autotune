#pragma once
#include "fx/Parts.h"
#include "msg/Theme.h"

namespace msg::fx
{
// Flies the sound around your head.
class SpinMe : public Engine
{
public:
    enum { amount, path, speed, place, distance, height, bass, tail };

    static const Info& info()
    {
        static const Info i {
            "Spin Me", "Flies the sound around your head. Put your headphones on. This is the 8D effect from the internet, but in time with your song.",
            {
                { "amount", "Spin", "How far it travels around you.", 0, 100, 85, "%" },
                choice ("path", "Path", "How it flies.", { "Around you", "Side to side", "Figure eight", "Random fly", "Stay in one place" }, 0),
                choice ("speed", "Speed", "How long one trip takes.", { "1/2 bar", "1 bar", "2 bars", "4 bars", "8 bars" }, 2),
                { "place", "Place", "Where the trip starts. With Stay in one place, this puts it there.", -180, 180, 0 },
                { "distance", "Distance", "Close to your ear, or far away in the dark.", 0, 100, 25 },
                { "height", "Behind you", "How different it sounds when it is behind your head.", 0, 100, 60 },
                { "bass", "Steady bass", "Everything below this stays still in the middle.", 20, 500, 140, "Hz" },
                { "tail", "Room", "The room it flies in.", 0, 100, 20 },
            },
            {
                { "8D Song", "Slow circles around your head.", {} },
                { "Fast Bee", "A bee around your ears.", { { "speed", 0 }, { "path", 3 }, { "distance", 5 } } },
                { "Tennis", "Left, right, left, right.", { { "path", 1 }, { "speed", 1 }, { "tail", 10 } } },
                { "Whisper In Your Ear", "Stays close on one side.", { { "path", 4 }, { "place", 80 }, { "distance", 0 }, { "tail", 5 }, { "bass", 20 } } },
                { "Far Behind", "Someone at the end of the hall.", { { "path", 4 }, { "place", 170 }, { "distance", 80 }, { "height", 100 }, { "tail", 60 } } },
                { "Dream Loop", "A slow figure eight in a big room.", { { "path", 2 }, { "speed", 4 }, { "tail", 65 }, { "distance", 45 } } },
            }, { "Controls" }, false, 0 };
        return i;
    }

    void prepare (double rate) override { for (int c = 0; c < 2; ++c) { ear[c].prepare ((int) (rate * 0.03)); shade[c].reset(); back[c].reset(); far_[c].reset(); lag[c] = 0.0f; g[c] = 1.0f; split[c].reset(); } rm.prepare (rate); angle = 0.0f; soft = 0.0f; }

    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        static const double lens[] = { 2, 4, 8, 16, 32 }; const double p = t.ppq / lens[(int) v[speed]]; const float turn = (float) wrap1 (p) * kTau, much = v[amount] / 100.0f; float a = 0.0f, near = 0.0f;
        switch ((int) v[path])
        {
            case 0: a = turn; break;
            case 1: a = std::sin (turn) * kPi * 0.5f; break;
            case 2: a = std::sin (turn) * kPi * 0.5f + (std::cos (turn) < 0.0f ? kPi - 2.0f * std::sin (turn) * kPi * 0.5f : 0.0f); near = 0.25f * std::sin (turn * 2.0f); break;
            case 3: { const auto k = (juce::int64) std::floor (p * 4.0); const float f = (float) (p * 4.0 - (double) k), s = f * f * (3.0f - 2.0f * f); a = lerp (where (k), where (k + 1), s); near = lerp (where (k + 7), where (k + 8), s) * 0.08f; break; }
            default: break;
        }
        a += v[place] * kPi / 180.0f; angle.store (a, std::memory_order_relaxed);
        // Ears hear a sound at the side sooner, louder and brighter on that side.
        const float side = std::sin (a), front = std::cos (a), d = clamp01 (v[distance] / 100.0f + near); dist.store (d, std::memory_order_relaxed);
        const float wait = 0.00066f * (float) sr, loud = 1.0f / (1.0f + 1.6f * d);
        for (int c = 0; c < 2; ++c)
        {
            const float s = c == 0 ? -side : side;                     // 1 when the sound is right at this ear
            goalLag[c] = wait * (1.0f - s) * 0.5f + 2.0f; goalG[c] = loud * 1.15f * std::pow (10.0f, (s > 0.0f ? 0.12f : 0.6f) * s * (1.0f - 0.35f * d)); shade[c].set (sr, std::min ((float) sr * 0.45f, 1500.0f * std::pow (14.0f, clamp01 (0.5f + 0.5f * s) * 0.7f + 0.3f)), 0.6f);
            back[c].set (sr, 3800.0f, 0.9f); far_[c].set (sr, 19000.0f * std::pow (0.2f, d), 0.6f); split[c].set (sr, v[bass]);
        }
        const float behind = clamp01 (-front) * v[height] / 100.0f, w = v[tail] / 100.0f * (0.6f + 0.8f * d);
        for (int i = 0; i < n; ++i)
        {
            float lo[2], hi[2]; split[0].process (l[i], lo[0], hi[0]); split[1].process (r[i], lo[1], hi[1]); const float x = 0.5f * (hi[0] + hi[1]) * 1.2f, sideIn = 0.5f * (hi[0] - hi[1]); float y[2]; ear[0].push (x); soft += (behind - soft) * 0.001f;
            for (int c = 0; c < 2; ++c) { lag[c] += (goalLag[c] - lag[c]) * 0.0015f; g[c] += (goalG[c] - g[c]) * 0.0015f; float s = shade[c].lowpass (ear[0].read (lag[c])); s = back[c].bell (s, 1.0f - 0.7f * soft) * (1.0f - 0.25f * soft); y[c] = far_[c].lowpass (s) * g[c]; }
            y[0] += sideIn * 0.35f; y[1] -= sideIn * 0.35f; float ra, rb; rm.process (0.5f * (x + y[0]) * w, 0.5f * (x + y[1]) * w, 1.2f, 0.5f, 0.6f, ra, rb);
            const float m[2] = { lo[0] + y[0] + ra, lo[1] + y[1] + rb }, still[2] = { l[i], r[i] }; l[i] = lerp (still[0], m[0], much); r[i] = lerp (still[1], m[1], much);
        }
    }

    bool draw (juce::Graphics& gr, juce::Rectangle<float> r) override
    {
        const auto c = r.getCentre(); const float big = r.getHeight() * 0.46f, a = angle.load(), d = 0.45f + 0.5f * dist.load(); gr.setColour (colours::ink.withAlpha (0.3f)); gr.drawEllipse (c.x - big, c.y - big, big * 2, big * 2, 2.0f);
        gr.setColour (colours::paper); gr.fillEllipse (c.x - 20, c.y - 22, 40, 44); gr.setColour (colours::ink); gr.drawEllipse (c.x - 20, c.y - 22, 40, 44, 2.5f); gr.fillEllipse (c.x - 25, c.y - 6, 8, 14); gr.fillEllipse (c.x + 17, c.y - 6, 8, 14); juce::Path nose; nose.addTriangle (c.x - 6, c.y - 21, c.x + 6, c.y - 21, c.x, c.y - 30); gr.fillPath (nose);
        const float x = c.x + std::sin (a) * big * d * 1.05f, y = c.y - std::cos (a) * big * d * 1.05f; gr.setColour (colours::pink); gr.fillEllipse (x - 11, y - 11, 22, 22); gr.setColour (colours::ink); gr.drawEllipse (x - 11, y - 11, 22, 22, 2.5f); return true;
    }
private:
    static float where (juce::int64 k) { juce::uint32 d = (juce::uint32) (k * 7919 + 13) * 2654435761u; return ((float) ((d >> 10) & 1023) / 1023.0f * 2.0f - 1.0f) * kPi; }
    Delay ear[2]; Filter shade[2], back[2], far_[2]; Split split[2]; Room rm; float lag[2] {}, g[2] {}, goalLag[2] {}, goalG[2] {}, soft = 0.0f; std::atomic<float> angle { 0.0f }, dist { 0.0f };
};
} // namespace msg::fx
