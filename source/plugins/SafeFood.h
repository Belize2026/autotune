#pragma once
#include "fx/Squash.h"

namespace msg::fx
{
// Fat and loud, and always the same. It first brings every sound to one level, so the flavour never changes.
class SafeFood : public Squeezer
{
public:
    enum { amount, flavour, texture, portion, crumbs, same, match };
    static const Info& info()
    {
        static const Info i {
            "Safe Food", "The one that always tastes the same. Turn one knob and any sound gets fat, loud and tasty, with no surprises.",
            {
                { "amount", "Yum", "Fatter and louder.", 0, 100, 45, "%" },
                { "flavour", "Flavour", "Left is dark and savoury. Right is bright and sweet.", -100, 100, 0 },
                choice ("texture", "Texture", "How it feels.", { "Smooth", "Mixed", "Crunchy", "Extra crispy" }, 1),
                { "portion", "Portion", "More bass on your plate.", 0, 100, 30 },
                { "crumbs", "Crumbs", "Tiny bits of fizz on top.", 0, 100, 0 },
                { "same", "Always the same", "Quiet and loud sounds get the same flavour.", 0, 100, 70 },
                onOff ("match", "Same loudness", "Keeps it as loud as before, so you can hear the real difference.", false),
            },
            {
                { "The Usual", "Works on everything.", {} },
                { "Plain Pasta", "Only a little warmer.", { { "amount", 20 }, { "texture", 0 }, { "portion", 10 } } },
                { "Extra Crispy", "Burnt on purpose.", { { "amount", 85 }, { "texture", 3 }, { "crumbs", 40 }, { "flavour", 25 } } },
                { "Big Portion 808", "Fat bass you hear on a phone.", { { "portion", 85 }, { "amount", 65 }, { "flavour", -20 }, { "texture", 1 } } },
                { "Crunchy Drums", "Loud with a bite.", { { "texture", 2 }, { "amount", 60 }, { "portion", 45 } } },
                { "Sweet Cereal", "Bright and sugary.", { { "flavour", 75 }, { "crumbs", 60 }, { "amount", 45 }, { "portion", 10 } } },
            }, { "Controls" }, false, 1, 190 };
        return i;
    }
    static float drive (const float* v) { return 1.0f + 11.0f * std::pow (v[amount] / 100.0f, 1.5f); }
    static float bend (float x, int kind) { switch (kind) { case 0: return std::tanh (x); case 1: return x > 0 ? std::tanh (x) : 1.25f * std::tanh (x * 0.8f); case 2: return x / std::pow (1.0f + x * x * x * x, 0.25f); default: { const float y = juce::jlimit (-1.0f, 1.0f, x); return y + 0.12f * std::sin (kPi * 3.0f * y); } } }
    float shape (float db, const std::vector<float>& v) const override { const float d = drive (v.data()); return v[amount] < 0.3f ? db : gainToDb (0.8f * bend (dbToGain (db) * d, (int) v[texture])); }
    void prepare (double rate) override { fair.prepare (rate); story.prepare (rate); os.prepare(); for (int c = 0; c < 2; ++c) { dc[c].reset(); lo[c].reset(); tilt[c].reset(); fizz[c].reset(); } level.setup (rate, 25.0f, 600.0f); level.reset(); even = 1; noise = {}; }
    int latency() const override { return os.latency(); }
    void process (float* l, float* r, int n, const float* v, const Transport&) override
    {
        const float a = v[amount] / 100.0f, d = drive (v), s = v[same] / 100.0f * std::min (1.0f, a * 5.0f), f = v[flavour] / 100.0f, lowUp = dbToGain (9.0f * v[portion] / 100.0f) - 1.0f, wet = std::min (1.0f, a * 8.0f), crumb = v[crumbs] / 100.0f; const int kind = (int) v[texture]; for (int c = 0; c < 2; ++c) { lo[c].set (sr, 105.0f, 0.7f); tilt[c].set (sr, 1100.0f, 0.5f); fizz[c].set (sr, 7000.0f, 0.7f); }
        const float dark = dbToGain (-7.0f * f), light = dbToGain (7.0f * f); float x[2][kChunk]; const float glide = glideFor (sr, 30.0);
        for (int i = 0; i < n; ++i)
        {
            x[0][i] = l[i]; x[1][i] = r[i]; const float p = std::sqrt (level.process (0.5f * (l[i] * l[i] + r[i] * r[i])) + 1.0e-9f), to = p < 0.002f ? 1.0f : std::pow (juce::jlimit (0.25f, 10.0f, 0.14f / p), s); even += (to - even) * glide;
            for (int c = 0; c < 2; ++c) { float z = x[c][i] * even; z += lowUp * lo[c].lowpass (z); tilt[c].process (z); const float bend_ = tilt[c].low * dark + tilt[c].high * light + tilt[c].band * tilt[c].k; (c == 0 ? l : r)[i] = lerp (z, bend_, wet); }
        }
        os.process (l, r, n, [=] (float z, int) { return lerp (z, 0.8f * bend (z * d, kind), wet); });
        for (int i = 0; i < n; ++i)
        {
            float y[2] = { dc[0].process (l[i]), dc[1].process (r[i]) }; for (int c = 0; c < 2; ++c) { const float sound = std::abs (y[c]); y[c] += crumb * 0.5f * fizz[c].highpass (y[c] * (noise.next01() < 0.5f ? 2.2f : 0.3f) * (0.5f + sound)); }
            const float m = fair.process (0.5f * (x[0][i] * x[0][i] + x[1][i] * x[1][i]), 0.5f * (y[0] * y[0] + y[1] * y[1]), v[match] > 0.5f); l[i] = softCeiling (y[0] * m); r[i] = softCeiling (y[1] * m); const float in = loudest (x[0][i], x[1][i]), o = loudest (l[i], r[i]); story.push (in, o, -juce::jlimit (-24.0f, 24.0f, gainToDb (even)));
        }
    }
private:
    Oversampled os; DcBlock dc[2]; Filter lo[2], tilt[2], fizz[2]; Envelope level; Noise noise; float even = 1;
};
} // namespace msg::fx
