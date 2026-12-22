#pragma once
#include "fx/Tools.h"

namespace msg::fx
{
// Swirling movement, including sweeps that seem to rise or fall for ever.
class Dizzy : public Engine
{
public:
    enum { amount, kind, speed, depth, feedback, spread, centre, sync };

    static const Info& info()
    {
        static const Info i {
            "Dizzy", "Swirls and sweeps that make your head spin. Two of them seem to rise or fall for ever.",
            {
                { "amount", "Dizzy", "How strong the swirl is.", 0, 100, 60, "%" },
                choice ("kind", "Swirl", "Which kind of movement.", { "Phaser", "Jet flanger", "Rises for ever", "Falls for ever", "Robot bells", "Sea sick" }, 0),
                { "speed", "Speed", "How fast it moves. Only used when Sync is Free.", 0, 100, 30 },
                { "depth", "Depth", "How far it sweeps.", 0, 100, 70 },
                { "feedback", "Ring", "Makes the sweep sharper, until it nearly whistles.", 0, 100, 40 },
                { "spread", "Spread", "Left and right swirl at different times.", 0, 100, 50 },
                { "centre", "Pitch area", "Which part of the sound swirls. Low is deep, high is airy.", 0, 100, 45 },
                choice ("sync", "Sync", "Lock the swirl to your song.", { "Free", "4 bars", "2 bars", "1 bar", "1/2", "1/4", "1/8" }, 0),
            },
            {
                { "Slow Swirl", "A classic phaser.", {} },
                { "Endless Rise", "Always going up. Great before a drop.", { { "kind", 2 }, { "feedback", 65 }, { "amount", 80 }, { "speed", 25 } } },
                { "Endless Fall", "Always going down.", { { "kind", 3 }, { "feedback", 65 }, { "amount", 80 }, { "speed", 25 } } },
                { "Jet Plane", "A strong flanger over two bars.", { { "kind", 1 }, { "sync", 2 }, { "feedback", 75 }, { "depth", 90 } } },
                { "Robot Bells", "Metal notes that do not belong.", { { "kind", 4 }, { "amount", 55 }, { "centre", 40 } } },
                { "Sea Sick", "The pitch sways like a boat.", { { "kind", 5 }, { "depth", 60 }, { "amount", 100 }, { "speed", 40 } } },
            }, { "Controls" }, false, 0 };
        return i;
    }

    void prepare (double rate) override
    {
        for (auto& c : ch) { c.d.prepare ((int) (rate * 0.06)); c.fb = 0.0f; for (auto& z : c.ap) z = 0.0f; for (auto& h : c.hil) h = {}; }
        free = 0.0; shift = 0.0; bell = 0.0;
    }

    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        static const double beats[] = { 1, 16, 8, 4, 2, 1, 0.5 };
        const int k = (int) v[kind], sy = (int) v[sync];
        const double hz = sy > 0 ? 1.0 / (beats[sy] * 60.0 / t.bpm) : 0.04 * std::pow (150.0, v[speed] / 100.0);
        const float a = v[amount] / 100.0f, dep = v[depth] / 100.0f, res = v[feedback] / 100.0f * 0.93f, c0 = v[centre] / 100.0f;
        for (int i = 0; i < n; ++i)
        {
            free = sy > 0 ? wrap1 ((t.ppq + t.beatsPerSample * i) / beats[sy]) : wrap1 (free + hz / sr);
            shift = wrap1 (shift + hz * (0.5 + 1.5 * dep) * (k == 3 ? -1.0 : 1.0) / sr);
            bell = wrap1 (bell + (60.0 * std::pow (25.0, (double) c0)) / sr);
            float* io[2] = { l + i, r + i };
            for (int c = 0; c < 2; ++c)
            {
                auto& s = ch[c];
                const float x = *io[c];
                const float p = kTau * (float) (free + (c == 1 ? 0.5 * v[spread] / 100.0 * 0.5 : 0.0)), lfo = std::sin (p);
                float y = x;
                if (k == 0)
                {
                    const float f = 150.0f * std::pow (28.0f, c0) * std::exp2 (lfo * dep * 2.0f);
                    const float g = std::tan (kPi * std::min (f, (float) sr * 0.4f) / (float) sr), ac = (g - 1.0f) / (g + 1.0f);
                    float w = x + s.fb * res * 0.8f;
                    for (auto& z : s.ap) { const float o = ac * w + z; z = w - ac * o; w = o; }
                    s.fb = std::tanh (w); y = 0.5f * (x + w) * 1.2f;
                }
                else if (k == 1 || k == 5)
                {
                    const float base = (k == 1 ? 0.0004f + 0.006f * (1.0f - c0) : 0.016f) * (float) sr;
                    const float d = 2.0f + base * (1.0f + dep * 0.95f * lfo);
                    s.d.push (x + (k == 1 ? s.fb * res : 0.0f));
                    const float w = s.d.read (d);
                    s.fb = std::tanh (w); y = k == 1 ? 0.6f * (x + w) : w;
                }
                else if (k == 2 || k == 3)
                {
                    // Shifting every frequency by a tiny amount inside a short echo makes the sweep climb without end.
                    float re, im;
                    s.hilbert (x + s.fb * res, re, im);
                    const float q = kTau * (float) (shift + (c == 1 ? 0.25 * v[spread] / 100.0 : 0.0));
                    const float w = re * std::cos (q) + im * std::sin (q);
                    s.d.push (w);
                    s.fb = std::tanh (s.d.read ((0.0005f + 0.004f * (1.0f - c0)) * (float) sr));
                    y = 0.6f * (x + s.fb * 1.1f);
                }
                else
                {
                    float re, im;
                    s.hilbert (x, re, im);
                    const float q = kTau * (float) bell + 0.8f * dep * lfo + (c == 1 ? kPi * v[spread] / 200.0f : 0.0f);
                    y = lerp (re * std::cos (q) + im * std::sin (q), re * std::cos (q), 0.5f) * 1.2f + s.fb * res * 0.5f;
                    s.d.push (y); s.fb = std::tanh (s.d.read (0.03f * (float) sr));
                }
                *io[c] = lerp (x, y, a);
            }
        }
    }

private:
    struct Pair { float x1 = 0, x2 = 0, y1 = 0, y2 = 0; float run (float x, float a2) { const float y = a2 * (x + y2) - x2; x2 = x1; x1 = x; y2 = y1; y1 = y; return y; } };
    struct Channel
    {
        Delay d; float fb = 0.0f, last = 0.0f; std::array<float, 6> ap {}; std::array<Pair, 8> hil {};
        // Two copies of the sound, a quarter turn apart.
        void hilbert (float x, float& re, float& im)
        {
            static const float a[8] = { 0.6923878f, 0.9360654322959f, 0.9882295226860f, 0.9987488452737f, 0.4021921162426f, 0.8561710882420f, 0.9722909545651f, 0.9952884791278f };
            float p = x, q = x;
            for (int k = 0; k < 4; ++k) p = hil[(size_t) k].run (p, a[k] * a[k]);
            for (int k = 4; k < 8; ++k) q = hil[(size_t) k].run (q, a[k] * a[k]);
            re = last; last = p; im = q;
        }
    };
    Channel ch[2];
    double free = 0.0, shift = 0.0, bell = 0.0;
};
} // namespace msg::fx
