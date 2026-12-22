#pragma once
#include "fx/Tools.h"

namespace msg::fx
{
// Big, dreamy spaces with a glittering octave on top.
class DreamVerb : public Engine
{
public:
    enum { amount, size, length, shimmer, duck, tone, lowcut, gap, drift, freeze };

    static const Info& info()
    {
        static const Info i {
            "Dream Verb", "A huge dreamy space. The shimmer adds a choir of octaves, and duck keeps your words clear.",
            {
                { "amount", "Dream", "How loud the space is. Your own sound stays the same.", 0, 100, 35, "%" },
                { "size", "Size", "From a small room to a cathedral.", 0, 100, 70 },
                { "length", "Length", "How long it takes to fade away.", 300, 20000, 3500, "ms" },
                { "shimmer", "Shimmer", "The echo climbs up in octaves, like angels.", 0, 100, 20 },
                { "duck", "Duck", "The space goes quiet while you sing and blooms in the gaps.", 0, 100, 30 },
                { "tone", "Bright", "Low is dark and warm. High is icy.", 0, 100, 55 },
                { "lowcut", "Low cut", "Keeps bass out of the space, so it does not get muddy.", 20, 1000, 220, "Hz" },
                { "gap", "Gap", "A short wait before the space starts.", 0, 250, 20, "ms" },
                { "drift", "Drift", "Slow movement, so it never sounds metallic.", 0, 100, 40 },
                onOff ("freeze", "Freeze", "Holds the sound in the air for as long as this is on. Great to automate."),
            },
            {
                { "Dream Pop", "Wide and soft.", {} },
                { "Angel Choir", "Strong shimmer.", { { "shimmer", 75 }, { "length", 7000 }, { "amount", 45 }, { "size", 90 } } },
                { "Vocal Halo", "Short, and hides while you sing.", { { "size", 40 }, { "length", 1500 }, { "duck", 70 }, { "shimmer", 10 }, { "gap", 45 } } },
                { "Tiny Room", "Small and real.", { { "size", 8 }, { "length", 450 }, { "shimmer", 0 }, { "duck", 0 }, { "drift", 10 }, { "gap", 0 } } },
                { "Dark Club", "Low and moody.", { { "tone", 15 }, { "shimmer", 0 }, { "length", 2600 }, { "lowcut", 90 }, { "duck", 60 } } },
                { "Endless Void", "Almost never stops.", { { "length", 20000 }, { "size", 100 }, { "shimmer", 45 }, { "amount", 55 }, { "drift", 80 } } },
            }, { "Controls" }, false, 0 };
        return i;
    }

    void prepare (double rate) override
    {
        for (int k = 0; k < kLines; ++k) { line[k].prepare ((int) (rate * 0.19)); damp[k] = 0.0f; phase[k] = (double) k / kLines; }
        for (int c = 0; c < 2; ++c)
        {
            static const double ms[] = { 4.77, 3.59, 12.73, 9.31 };
            for (int k = 0; k < 4; ++k) diffuse[c][k].prepare ((int) (rate * (ms[k] + c * 0.37) * 0.001));
            pre[c].prepare ((int) (rate * 0.27)); cut[c].reset(); shimHp[c].reset();
        }
        up.prepare (rate, 70.0f); env.setup (rate, 8.0f, 260.0f); env.reset();
        sizeNow = -1.0f; hold = 0.0f; shim = 0.0f;
    }

    void process (float* l, float* r, int n, const float* v, const Transport&) override
    {
        static const float ms[kLines] = { 37.1f, 43.7f, 53.3f, 61.9f, 71.3f, 83.9f, 97.1f, 109.7f };
        const float target = 0.18f + 1.1f * v[size] / 100.0f;
        sizeNow = sizeNow < 0.0f ? target : sizeNow + (target - sizeNow) * 0.004f;
        const bool frozen = v[freeze] > 0.5f;
        float len[kLines], g[kLines];
        for (int k = 0; k < kLines; ++k)
        {
            len[k] = ms[k] * 0.001f * sizeNow * (float) sr;
            g[k] = frozen ? 1.0f : std::pow (10.0f, -3.0f * len[k] / (float) sr / (v[length] * 0.001f));
        }
        const float dampA = frozen ? 0.0f : std::exp (-kTau * 700.0f * std::pow (26.0f, v[tone] / 100.0f) / (float) sr);
        const float move = v[drift] / 100.0f * 0.0007f * (float) sr;
        for (auto& f : cut) f.set (sr, v[lowcut]);
        for (auto& f : shimHp) f.set (sr, 400.0f);
        const float wet = std::pow (v[amount] / 100.0f, 1.3f) * 1.5f, shimAmt = frozen ? 0.0f : v[shimmer] / 100.0f * 0.62f;
        for (int i = 0; i < n; ++i)
        {
            hold += ((frozen ? 0.0f : 1.0f) - hold) * 0.0015f;
            const float key = env.process (std::max (std::abs (l[i]), std::abs (r[i])));
            pre[0].push (l[i]); pre[1].push (r[i]);
            float x[2];
            for (int c = 0; c < 2; ++c)
            {
                x[c] = cut[c].highpass (pre[c].read (1.0f + v[gap] * 0.001f * (float) sr)) * hold;
                for (int k = 0; k < 4; ++k) x[c] = diffuse[c][k].process (x[c], k < 2 ? 0.7f : 0.6f);
            }
            float y[kLines], sum = 0.0f;
            for (int k = 0; k < kLines; ++k)
            {
                phase[k] += (0.13 + 0.05 * k) / sr;
                if (phase[k] >= 1.0) phase[k] -= 1.0;
                const float p = (float) phase[k], tri = p < 0.5f ? 4.0f * p - 1.0f : 3.0f - 4.0f * p;
                const float raw = line[k].read (len[k] + move * (1.0f + tri));
                damp[k] = raw + dampA * (damp[k] - raw);
                y[k] = damp[k] * g[k];
                sum += y[k];
            }
            const float outL = (y[0] - y[2] + y[4] - y[6]) * 0.5f, outR = (y[1] - y[3] + y[5] - y[7]) * 0.5f;
            shim = shimAmt > 0.001f ? shimHp[1].highpass (shimHp[0].highpass (up.process ((outL + outR) * 0.5f, 2.0f))) * shimAmt : 0.0f;
            // Every line hears every other line, so the space fills in quickly.
            for (int k = 0; k < kLines; ++k)
                line[k].push (y[k] - sum * (2.0f / kLines) + ((k & 1) ? x[1] : x[0]) * 0.5f + (k < 4 ? shim : -shim));
            const float under = 1.0f - v[duck] / 100.0f * juce::jlimit (0.0f, 0.95f, key * 4.0f);
            l[i] += std::tanh (outL * 0.7f) * 1.43f * wet * under;
            r[i] += std::tanh (outR * 0.7f) * 1.43f * wet * under;
        }
    }

private:
    static constexpr int kLines = 8;
    Delay line[kLines], pre[2];
    AllPass diffuse[2][4];
    Filter cut[2], shimHp[2];
    QuickShifter up;
    Envelope env;
    float damp[kLines] {}, sizeNow = -1.0f, hold = 0.0f, shim = 0.0f;
    double phase[kLines] {};
};
} // namespace msg::fx
