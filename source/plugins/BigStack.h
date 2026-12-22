#pragma once
#include "fx/Tools.h"

namespace msg::fx
{
// Turns one sound into a wall of copies, like a supersaw.
class BigStack : public Engine
{
public:
    enum { amount, detune, spread, up, down, late, shine, lows };

    static const Info& info()
    {
        static const Info i {
            "Big Stack", "Turns one synth, guitar or voice into a wall of eight. Like a supersaw, but for any sound.",
            {
                { "amount", "Stack", "How loud the copies are.", 0, 100, 65, "%" },
                { "detune", "Detune", "How far apart the copies are tuned. High is wild.", 0, 100, 35 },
                { "spread", "Spread", "How far left and right they stand.", 0, 100, 90 },
                { "up", "Octave up", "Adds copies one octave higher.", 0, 100, 25 },
                { "down", "Octave down", "Adds copies one octave lower.", 0, 100, 0 },
                { "late", "Loose", "Lets the copies play at slightly different times.", 0, 100, 35 },
                { "shine", "Shine", "Brightens only the copies.", 0, 100, 35 },
                { "lows", "Keep bass clean", "Copies below this point are removed, so the bass stays solid.", 20, 600, 160, "Hz" },
            },
            {
                { "Super Synth", "Wide and bright.", {} },
                { "Hyperpop Wall", "Huge, with a loud octave on top.", { { "amount", 90 }, { "detune", 50 }, { "up", 60 }, { "shine", 65 } } },
                { "Choir of Me", "One voice becomes a group.", { { "detune", 25 }, { "late", 80 }, { "up", 0 }, { "shine", 15 } } },
                { "Scene Guitars", "Thick and low.", { { "down", 55 }, { "up", 10 }, { "detune", 28 }, { "amount", 75 } } },
                { "Out of Tune Toy", "Very detuned and funny.", { { "detune", 100 }, { "amount", 80 }, { "up", 45 } } },
                { "Just Wider", "Subtle. Good for a lead that feels thin.", { { "amount", 40 }, { "detune", 18 }, { "up", 5 }, { "shine", 10 } } },
            }, { "Controls" }, false, 0 };
        return i;
    }

    void prepare (double rate) override
    {
        for (int k = 0; k < kVoices; ++k) { voice[k].prepare (rate, 30.0f); wait[k].prepare ((int) (rate * 0.05)); }
        for (auto& s : oct) s.prepare (rate, 50.0f);
        for (int c = 0; c < 2; ++c) { hp[c].reset(); hp2[c].reset(); air[c].reset(); }
    }

    void process (float* l, float* r, int n, const float* v, const Transport&) override
    {
        static const float cents[kVoices] = { -7, 9, -16, 14, -27, 24 }, place[kVoices] = { -0.6f, 0.6f, 1.0f, -1.0f, -0.35f, 0.35f };
        const float a = v[amount] / 100.0f, wide = v[spread] / 100.0f, shiny = v[shine] / 100.0f;
        const float det = std::pow (v[detune] / 100.0f, 1.4f) * 2.4f;
        float ratio[kVoices], gl[kVoices], gr[kVoices], d[kVoices];
        for (int k = 0; k < kVoices; ++k)
        {
            ratio[k] = std::exp2 (cents[k] * det / 1200.0f);
            const float p = (0.5f + 0.5f * place[k] * wide) * kPi * 0.5f;
            gl[k] = std::cos (p) * 0.62f; gr[k] = std::sin (p) * 0.62f;
            d[k] = 1.0f + v[late] / 100.0f * (0.004f + 0.0045f * (float) k) * (float) sr;
        }
        for (int c = 0; c < 2; ++c) { hp[c].set (sr, v[lows], 0.54f); hp2[c].set (sr, v[lows], 1.3f); air[c].set (sr, 5000.0f); }
        const float upG = v[up] / 100.0f * 0.8f, downG = v[down] / 100.0f * 0.9f;
        for (int i = 0; i < n; ++i)
        {
            const float mid = 0.5f * (l[i] + r[i]);
            float o[2] {};
            for (int k = 0; k < kVoices; ++k)
            {
                // Odd copies listen to the left, even copies to the right, so a stereo sound stays stereo.
                wait[k].push (lerp (mid, (k & 1) ? r[i] : l[i], 0.6f));
                const float y = voice[k].process (wait[k].read (d[k]), ratio[k]);
                o[0] += y * gl[k]; o[1] += y * gr[k];
            }
            if (upG > 0.001f)
            {
                const float a1 = oct[0].process (mid, 2.0f * (1.0f + 0.003f * det)), b1 = oct[1].process (mid, 2.0f * (1.0f - 0.003f * det));
                o[0] += (a1 + b1 * (1.0f - wide)) * upG; o[1] += (b1 + a1 * (1.0f - wide)) * upG;
            }
            if (downG > 0.001f)
            {
                const float y = oct[2].process (mid, 0.5f);
                o[0] += y * downG; o[1] += y * downG;
            }
            float* io[2] = { l + i, r + i };
            for (int c = 0; c < 2; ++c)
            {
                float y = hp2[c].highpass (hp[c].highpass (o[c]));
                y += air[c].highpass (y) * shiny * 1.5f;
                *io[c] = *io[c] * (1.0f - 0.35f * a) + y * a;
            }
        }
    }

private:
    static constexpr int kVoices = 6;
    QuickShifter voice[kVoices], oct[3];
    Delay wait[kVoices];
    Filter hp[2], hp2[2], air[2];
};
} // namespace msg::fx
