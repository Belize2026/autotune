#pragma once
#include "fx/Parts.h"

namespace msg::fx
{
// Moves every frequency by the same amount, which nothing on earth does.
class AlienRadio : public Engine
{
public:
    enum { amount, kind, note, move, wobble, speed, again, wide, broken };

    static const Info& info()
    {
        static const Info i {
            "Alien Radio", "Makes anything sound like a message from space. It bends sound in a way no normal pitch effect can.",
            {
                { "amount", "Alien", "How much of the message comes from space.", 0, 100, 70, "%" },
                choice ("kind", "Signal", "The type of alien.", { "Robot ring", "Drift up", "Drift down", "Endless climb", "Endless fall", "Both ways" }, 0),
                choice ("note", "Tuned to", "Robot ring uses this note, so it fits your key.", { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }, 9),
                { "move", "Distance", "How far it is moved. A little is a shimmer, a lot is a strange metal sound.", 0, 100, 40 },
                { "wobble", "Wobble", "The signal comes and goes.", 0, 100, 15 },
                { "speed", "Wobble speed", "How fast it wobbles and climbs.", 0, 100, 35 },
                { "again", "Echo to space", "Each echo gets moved again.", 0, 100, 30 },
                { "wide", "Wide", "Left and right receive different signals.", 0, 100, 40 },
                { "broken", "Bad signal", "Drops out and crackles, but only while there is sound.", 0, 100, 0 },
            },
            {
                { "First Contact", "A robot voice in your key.", {} },
                { "Endless Climb", "Rises forever and never arrives.", { { "kind", 3 }, { "move", 25 }, { "speed", 50 }, { "again", 55 }, { "amount", 60 } } },
                { "Satellite Phone", "A call from orbit, falling apart.", { { "kind", 1 }, { "move", 30 }, { "broken", 70 }, { "again", 10 }, { "amount", 100 } } },
                { "Metal Bells", "Turns drums and chords into bells.", { { "kind", 5 }, { "move", 65 }, { "wide", 80 }, { "again", 20 } } },
                { "Slow Shimmer", "Tiny movement. Nice on pads.", { { "kind", 1 }, { "move", 4 }, { "again", 65 }, { "wide", 100 }, { "amount", 50 } } },
                { "Black Hole", "Everything falls in.", { { "kind", 4 }, { "move", 45 }, { "again", 90 }, { "wobble", 50 }, { "amount", 80 } } },
            } };
        return i;
    }

    void prepare (double rate) override { for (int c = 0; c < 2; ++c) { h[c] = {}; fb[c] = {}; tail[c].prepare ((int) (rate * 1.3)); ph[c] = 0.0f; ph2[c] = 0.0f; soft[c].reset(); dc[c].reset(); } lfo = 0.0f; climb = 0.0f; drop = 1.0f; dropTo = 1.0f; left = 0; noise = {}; env.setup (rate, 3.0f, 80.0f); env.reset(); }

    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        const int k = (int) v[kind]; const float m = v[move] / 100.0f, far = 2.0f * std::pow (700.0f, m), w = v[wide] / 100.0f, a = v[amount] / 100.0f, back = v[again] / 100.0f * 0.75f, bad = v[broken] / 100.0f, rate = 0.06f * std::pow (90.0f, v[speed] / 100.0f);
        const float ring = noteToHz (24.0f + v[note] + 12.0f * std::floor (m * 4.99f)); const float gap = (float) juce::jlimit (64.0, 1.2 * sr, 0.75 / t.beatsPerSample); for (auto& f : soft) f.set (sr, 5500.0f);
        for (int i = 0; i < n; ++i)
        {
            lfo = wrapF (lfo + rate / (float) sr); climb = wrapF (climb + rate * 0.35f / (float) sr); const float e = env.process (std::max (std::abs (l[i]), std::abs (r[i])));
            if (--left <= 0) { left = (int) (sr * (0.01 + 0.09 * noise.next01())); dropTo = noise.next01() < bad * 0.45f ? 0.05f : 1.0f; } drop += (dropTo - drop) * 0.03f;
            float* io[2] = { l + i, r + i };
            for (int c = 0; c < 2; ++c)
            {
                const float wob = 1.0f + v[wobble] / 100.0f * 0.5f * std::sin (kTau * (lfo + 0.25f * w * (float) c)), side = c == 0 ? 1.0f - 0.3f * w : 1.0f + 0.3f * w, x = *io[c]; const float echo = soft[c].lowpass (dc[c].process (tail[c].read (gap)));
                float re, im; h[c].process (x + echo * back, re, im); float y;
                auto turn = [&] (float& p, float hz) { p += hz / (float) sr; p -= std::floor (p); return p * kTau; };
                if (k == 0) { const float p = turn (ph[c], ring * (1.0f + 0.004f * w * (c ? 1.0f : -1.0f)) * (1.0f + 0.03f * (wob - 1.0f))); y = x * std::sin (p) * 1.4f + (re * std::cos (p) - im * std::sin (p)) * 0.25f + echo * back * std::sin (p); }
                else if (k == 1 || k == 2) { const float p = turn (ph[c], far * wob * side); y = re * std::cos (p) + (k == 1 ? -im : im) * std::sin (p); }
                else if (k == 5) { const float p = turn (ph[c], far * wob * side); const bool up = c == 0; y = re * std::cos (p) + im * std::sin (p) * (up ? -1.0f : 1.0f) * lerp (0.0f, 1.0f, std::max (0.3f, w)); }
                else
                {
                    // Several moved copies fade in at the bottom and out at the top, so it seems to climb forever.
                    y = 0.0f; for (int q = 0; q < 3; ++q) { float f = wrapF (climb + (float) q / 3.0f + 0.1f * w * (float) c); if (k == 4) f = 1.0f - f; const float shift = far * (f - 0.5f) * 1.6f * wob; float& p = bar[c][q]; p += shift / (float) sr; p -= std::floor (p); y += (re * std::cos (p * kTau) - im * std::sin (p * kTau)) * (0.5f - 0.5f * std::cos (kTau * f)); } y *= 0.8f;
                }
                tail[c].push (softCeiling (y)); y = y * lerp (1.0f, drop, bad) + (noise.next01() > 1.0f - 0.004f * bad ? noise.next() : 0.0f) * bad * std::min (0.5f, e * 1.5f); *io[c] = lerp (x, softCeiling (y), a);
            }
        }
    }
private:
    // Makes a copy a quarter turn behind, which is what lets every frequency move by the same amount.
    struct Quarter
    {
        float x1[8] {}, x2[8] {}, y1[8] {}, y2[8] {}, late = 0.0f;
        void process (float x, float& re, float& im)
        {
            static const float c[8] = { 0.6923878f, 0.9360654322959f, 0.9882295226860f, 0.9987488452737f, 0.4021921162426f, 0.8561710882420f, 0.9722909545651f, 0.9952884791278f }; float a = x, b = x;
            auto step = [&] (int k, float s) { const float g = c[k] * c[k], y = g * (s + y2[k]) - x2[k]; x2[k] = x1[k]; x1[k] = s; y2[k] = y1[k]; y1[k] = y; return y; };
            for (int k = 0; k < 4; ++k) a = step (k, a);
            for (int k = 4; k < 8; ++k) b = step (k, b);
            re = late; late = a; im = -b;
        }
    };
    Quarter h[2], fb[2]; Delay tail[2]; Filter soft[2]; DcBlock dc[2]; Envelope env; Noise noise; float ph[2] {}, ph2[2] {}, bar[2][3] {}, lfo = 0.0f, climb = 0.0f, drop = 1.0f, dropTo = 1.0f; int left = 0;
};
} // namespace msg::fx
