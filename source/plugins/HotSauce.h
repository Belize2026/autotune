#pragma once
#include "fx/Parts.h"

namespace msg::fx
{
// Distortion in flavours, with a separate amount for lows, mids and highs.
class HotSauce : public Engine
{
public:
    enum { heat, flavour, low, mid, high, split1, split2, bias, tone, squash, wide };

    static const Info& info()
    {
        static const Info i {
            "Hot Sauce", "Distortion in eight flavours. Heat up only the lows, only the middle, or only the top. Good on synths, drums, bass and vocals.",
            {
                { "heat", "Heat", "How much burn.", 0, 100, 45, "%" },
                choice ("flavour", "Flavour", "Each one breaks the sound in its own way.", { "Warm tube", "Tape", "Hard clip", "Folded", "Fuzz", "Digital", "Square", "Fried" }, 0),
                { "low", "Lows", "How much heat the bass gets.", 0, 100, 50 },
                { "mid", "Middle", "How much heat the middle gets.", 0, 100, 100 },
                { "high", "Highs", "How much heat the top gets.", 0, 100, 60 },
                { "split1", "Lows end at", "Everything below this counts as low.", 60, 600, 180, "Hz" },
                { "split2", "Highs start at", "Everything above this counts as high.", 1000, 10000, 3000, "Hz" },
                { "bias", "Uneven", "Pushes one side harder. Adds a thick, singing sound.", 0, 100, 20 },
                { "tone", "Tone", "Darker or brighter after the heat.", -100, 100, 0 },
                { "squash", "Squash", "Presses the loud parts down first, so the heat is steady.", 0, 100, 20 },
                { "wide", "Two sauces", "Heats left and right in slightly different ways, for width.", 0, 100, 0 },
            },
            {
                { "Mild", "A little warmth on anything.", {} },
                { "Rage Lead", "Loud, bright and folded.", { { "heat", 75 }, { "flavour", 3 }, { "high", 90 }, { "wide", 60 }, { "low", 20 } } },
                { "Bass Growl", "Dirty middle, clean sub.", { { "heat", 70 }, { "flavour", 4 }, { "low", 0 }, { "split1", 130 }, { "mid", 100 }, { "high", 40 } } },
                { "Tape Drums", "Glues and rounds a drum loop.", { { "flavour", 1 }, { "heat", 55 }, { "low", 80 }, { "squash", 45 } } },
                { "Vocal Grit", "Attitude without losing the words.", { { "heat", 40 }, { "flavour", 0 }, { "mid", 80 }, { "high", 30 }, { "low", 0 }, { "bias", 45 } } },
                { "Deep Fried", "Do not turn this up in headphones.", { { "heat", 100 }, { "flavour", 7 }, { "low", 100 }, { "mid", 100 }, { "high", 100 }, { "squash", 80 }, { "output", -2 } } },
                { "Robot Blood", "Cold digital steps.", { { "flavour", 5 }, { "heat", 65 }, { "tone", 20 }, { "wide", 40 } } },
            } };
        return i;
    }

    void prepare (double rate) override { for (auto& o : os) o.prepare(); for (int c = 0; c < 2; ++c) { a[c].reset(); b[c].reset(); fix[c].reset(); shelf[c].reset(); dc[c].reset(); } env.setup (rate, 1.0f, 70.0f); env.reset(); in.setup (rate, 40.0f, 300.0f); out.setup (rate, 40.0f, 300.0f); in.reset(); out.reset(); gain = 1.0f; }
    int latency() const override { return os[0].latency(); }

    void process (float* l, float* r, int n, const float* v, const Transport&) override
    {
        float* io[2] = { l, r }; float x[3][2][kChunk]; const float h = v[heat] / 100.0f, sq = v[squash] / 100.0f; float before[kChunk];
        for (int c = 0; c < 2; ++c) { a[c].set (sr, v[split1]); fix[c].set (sr, v[split2]); b[c].set (sr, v[split2]); shelf[c].set (sr, 2500.0f, 0.6f); }
        for (int i = 0; i < n; ++i)
        {
            before[i] = 0.5f * (l[i] * l[i] + r[i] * r[i]);
            const float e = env.process (std::max (std::abs (l[i]), std::abs (r[i]))), g = e > 0.1f ? std::pow (0.1f / e, sq * 0.75f) : 1.0f;
            for (int c = 0; c < 2; ++c) { float lo, rest, m, t, p, q; a[c].process (io[c][i] * g, lo, rest); b[c].process (rest, m, t); fix[c].process (lo, p, q); x[0][c][i] = p + q; x[1][c][i] = m; x[2][c][i] = t; }     // the low part takes the same turn as the others, so they line up again
        }
        const int kind = (int) v[flavour]; const float un = v[bias] / 100.0f, w = v[wide] / 100.0f;
        for (int k = 0; k < 3; ++k)
        {
            const float amt = h * v[low + k] / 100.0f, drive = 1.0f + 45.0f * amt * amt * (k == 2 ? 1.4f : 1.0f), trim = 1.0f / std::pow (drive, 0.62f), mix_ = clamp01 (amt * 8.0f);
            os[k].process (x[k][0], x[k][1], n, [=] (float s, int c)
            {
                const float off = un * 0.35f * (w > 0.0f && c == 1 ? 1.0f - 2.0f * w : 1.0f), d = drive * (c == 1 ? 1.0f + 0.5f * w : 1.0f);
                return lerp (s, (shape (s * d + off * amt * 2.0f, kind, amt) - shape (off * amt * 2.0f, kind, amt)) * trim * (kind == Square_ ? 0.7f : 1.0f), mix_);
            });
        }
        const float t = std::pow (10.0f, v[tone] / 100.0f * 0.6f);
        for (int i = 0; i < n; ++i)
        {
            float y[2]; for (int c = 0; c < 2; ++c) { const float s = dc[c].process (x[0][c][i] + x[1][c][i] + x[2][c][i]), lo = shelf[c].lowpass (s); y[c] = lo + (s - lo) * t; }
            // Keep it about as loud as before, so you judge the sound and not the volume.
            const float p = in.process (before[i]), q = out.process (0.5f * (y[0] * y[0] + y[1] * y[1])), want = juce::jlimit (0.25f, 4.0f, std::sqrt ((p + 1.0e-7f) / (q + 1.0e-7f)));
            gain += (want - gain) * 0.0005f; l[i] = softCeiling (y[0] * gain); r[i] = softCeiling (y[1] * gain);
        }
    }

private:
    enum { Tube, Tape_, Hard, Fold, Fuzz_, Digital_, Square_, Fried_ };
    static float shape (float x, int kind, float amt)
    {
        switch (kind)
        {
            case Tube: return x > 0.0f ? std::tanh (x) : std::tanh (x * 0.7f) * 1.15f;
            case Tape_: return x / std::pow (1.0f + std::pow (std::abs (x), 2.4f), 1.0f / 2.4f);
            case Hard: return juce::jlimit (-1.0f, 1.0f, x);
            case Fold: return std::sin (x * 1.3f);
            case Fuzz_: return juce::jlimit (-0.7f, 1.0f, x * 1.8f) * (std::abs (x) < 0.03f ? std::abs (x) / 0.03f : 1.0f);
            case Digital_: { const float s = 22.0f - 18.0f * amt; return std::round (std::tanh (x) * s) / s; }
            case Square_: return lerp (std::tanh (x), x / (std::abs (x) + 0.02f), amt);
            default: return std::tanh (std::sin (x * 2.2f) * 2.0f + 0.6f * juce::jlimit (-1.0f, 1.0f, x * 3.0f));
        }
    }
    Oversampled os[3]; Split a[2], b[2], fix[2]; Filter shelf[2]; DcBlock dc[2]; Envelope env, in, out; float gain = 1.0f;
};
} // namespace msg::fx
