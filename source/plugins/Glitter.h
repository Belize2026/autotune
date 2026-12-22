#pragma once
#include "fx/Tools.h"

namespace msg::fx
{
// Tiny copies of the sound, pitched up and scattered around the ears.
class Glitter : public Engine
{
public:
    enum { amount, density, size, pitch, backwards, spread, scatter, tail, shine };

    static const Info& info()
    {
        static const Info i {
            "Glitter", "Throws tiny pitched copies of your sound around your ears. Lovely on vocals, bells and synths.",
            {
                { "amount", "Glitter", "How loud the sparkles are. Your own sound stays the same.", 0, 100, 55, "%" },
                { "density", "Density", "How many sparkles. Low is a few, high is a cloud.", 0, 100, 45 },
                { "size", "Size", "How long each sparkle is. Short is crisp, long is dreamy.", 20, 400, 110, "ms" },
                choice ("pitch", "Pitch", "Which notes the sparkles play, compared with your sound.",
                        { "Same note", "One octave up", "Two octaves up", "Octave and fifth", "One octave down", "Octaves, mixed" }, 1),
                { "backwards", "Backwards", "How many sparkles play in reverse.", 0, 100, 30, "%" },
                { "spread", "Spread", "How far left and right they fly.", 0, 100, 90 },
                { "scatter", "Scatter", "How late they can arrive. High leaves a trail.", 0, 100, 40 },
                { "tail", "Tail", "Feeds sparkles back in, so they keep multiplying.", 0, 100, 30 },
                { "shine", "Shine", "Cuts the low part of the sparkles, so they stay light.", 0, 100, 50 },
            },
            {
                { "Fairy Dust", "Light octave sparkles.", {} },
                { "Magic Girl", "Bright, busy and very high.", { { "pitch", 2 }, { "density", 75 }, { "size", 60 }, { "shine", 70 } } },
                { "Backwards Dream", "Long reversed grains. Good for intros.", { { "backwards", 100 }, { "size", 320 }, { "tail", 60 }, { "scatter", 70 } } },
                { "Chord Cloud", "Octaves and fifths turn one note into a chord.", { { "pitch", 3 }, { "density", 70 }, { "size", 220 }, { "tail", 55 } } },
                { "Shadow", "Dark copies one octave below.", { { "pitch", 4 }, { "shine", 5 }, { "size", 200 }, { "amount", 45 } } },
                { "Shatter", "Short, wide and chaotic.", { { "pitch", 5 }, { "size", 28 }, { "density", 95 }, { "scatter", 85 }, { "tail", 50 } } },
            }, { "Controls" }, false, false };
        return i;
    }

    void prepare (double rate) override
    {
        for (auto& b : buf) b.prepare ((int) (rate * 3.0));
        for (auto& g : grains) g.on = false;
        for (auto& f : hp) f.reset();
        next = 0.0f; back[0] = back[1] = 0.0f; noise = {};
    }

    void process (float* l, float* r, int n, const float* v, const Transport&) override
    {
        const float perSecond = 3.0f * std::pow (30.0f, v[density] / 100.0f), len = v[size] * 0.001f * (float) sr;
        const float overlap = std::max (1.0f, perSecond * v[size] * 0.001f);
        const float level = v[amount] / 100.0f * 1.6f / std::sqrt (overlap), feed = v[tail] / 100.0f * 0.75f;
        for (auto& f : hp) f.set (sr, 60.0f * std::pow (30.0f, v[shine] / 100.0f));
        for (int i = 0; i < n; ++i)
        {
            buf[0].push (l[i] + back[0] * feed);
            buf[1].push (r[i] + back[1] * feed);
            if (--next <= 0.0f)
            {
                next = (float) sr / perSecond * (0.4f + 1.2f * noise.next01());
                start (v, len);
            }
            float o[2] {};
            for (auto& g : grains)
            {
                if (! g.on) continue;
                const float p = g.age / g.len;
                const float w = 0.5f - 0.5f * std::cos (kTau * p);
                // Each grain moves through the past at its own speed.
                const float ago = g.reverse ? g.delay + g.age * (1.0f + g.rate) : g.delay + g.age * (1.0f - g.rate);
                o[0] += buf[0].read (ago) * w * g.left;
                o[1] += buf[1].read (ago) * w * g.right;
                if (++g.age >= g.len) g.on = false;
            }
            for (int c = 0; c < 2; ++c) { o[c] = hp[c].highpass (o[c]) ; back[c] = std::tanh (o[c] * 0.8f / std::sqrt (overlap)); }
            l[i] += o[0] * level; r[i] += o[1] * level;
        }
    }

private:
    struct Grain { bool on = false, reverse = false; float age = 0, len = 1, delay = 0, rate = 1, left = 1, right = 1; };

    void start (const float* v, float len)
    {
        for (auto& g : grains)
        {
            if (g.on) continue;
            static const float sets[6][3] = { { 0, 0, 0 }, { 12, 12, 12 }, { 24, 24, 24 }, { 12, 19, 12 }, { -12, -12, -12 }, { 12, 24, 0 } };
            const float st = sets[(int) v[pitch]][std::min (2, (int) (noise.next01() * 3.0f))];
            g.on = true; g.age = 0.0f;
            g.len = std::max (64.0f, len * (0.7f + 0.6f * noise.next01()));
            g.rate = std::exp2 ((st + noise.next() * 0.06f) / 12.0f);
            g.reverse = noise.next01() * 100.0f < v[backwards];
            const float far = v[scatter] / 100.0f * noise.next01() * (float) sr * 0.8f;
            // A fast grain must start far enough back that it never catches up with now.
            g.delay = 8.0f + far + (g.reverse ? 0.0f : std::max (0.0f, (g.rate - 1.0f) * g.len));
            const float pan = 0.5f + 0.5f * noise.next() * v[spread] / 100.0f;
            g.left = std::cos (pan * kPi * 0.5f) * 1.414f; g.right = std::sin (pan * kPi * 0.5f) * 1.414f;
            return;
        }
    }

    Delay buf[2];
    std::array<Grain, 48> grains;
    Filter hp[2];
    Noise noise;
    float next = 0.0f, back[2] {};
};
} // namespace msg::fx
