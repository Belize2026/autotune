#pragma once
#include "fx/Squash.h"

namespace msg::fx
{
// Works like the old compressors with a light bulb inside: slow, soft and heavy. The longer it holds, the slower it lets go.
class WeightedBlanket : public Squeezer
{
public:
    enum { weight, lift, bottom, warm, tuck, kind, match };
    static const Info& info()
    {
        static const Info i {
            "Weighted Blanket", "A slow, heavy, soft compressor. It lies on top of your sound and calms it down. Lovely on singing, bass and pads.",
            {
                { "weight", "Weight", "How heavy the blanket is.", 0, 100, 50, "%" },
                { "lift", "Slow to lift", "How long it stays after a loud part. Heavy blankets lift very slowly.", 0, 100, 45 },
                { "bottom", "Ignore bass", "Stops a deep sound from pushing everything down.", 0, 100, 25 },
                { "warm", "Warm", "Adds the warmth of old tubes.", 0, 100, 30 },
                { "tuck", "Tuck in", "Makes the low end cosy and the sharp end soft.", 0, 100, 20 },
                choice ("kind", "Blankets", "Two blankets hold much tighter.", { "One blanket", "Two blankets" }, 0),
                onOff ("match", "Same loudness", "Keeps it as loud as before, so you can hear the real difference.", true),
            },
            {
                { "Calm Voice", "Smooth and close.", {} },
                { "Bass Under Covers", "Every bass note is as strong as the last.", { { "weight", 65 }, { "bottom", 0 }, { "warm", 50 }, { "lift", 30 } } },
                { "Heavy Sleep", "Very heavy and very slow.", { { "weight", 90 }, { "lift", 85 }, { "kind", 1 }, { "tuck", 45 }, { "output", 4.5f } } },
                { "Just A Sheet", "You hardly notice it.", { { "weight", 25 }, { "warm", 10 }, { "tuck", 0 } } },
                { "Hug The Drums", "Pumps slowly like a big hug.", { { "weight", 80 }, { "lift", 5 }, { "bottom", 0 }, { "warm", 60 } } },
                { "Cosy Pads", "Warm, dark and still.", { { "weight", 60 }, { "tuck", 80 }, { "lift", 70 } } },
            }, { "Controls" }, false, 1, 190 };
        return i;
    }
    static float line (const float* v) { return -8.0f - 0.30f * v[weight]; }
    static float slope (const float* v) { return v[weight] < 0.3f ? 0.0f : slopeOf (v[kind] > 0.5f ? 12.0f : 3.2f); }
    float shape (float db, const std::vector<float>& v) const override { return db - squash (db, line (v.data()), slope (v.data()), 14.0f); }

    void prepare (double rate) override { fair.prepare (rate); story.prepare (rate); quick = slow = charge = 0; for (int c = 0; c < 2; ++c) { side[c].reset(); lo[c].reset(); hi[c].reset(); dc[c].reset(); } key.setup (rate, 3.0f, 40.0f); key.reset(); }
    void process (float* l, float* r, int n, const float* v, const Transport&) override
    {
        const float at = line (v), sl = slope (v), up = glideFor (sr, 9.0), fast = glideFor (sr, 60.0), k = v[lift] / 100.0f, w = v[warm] / 100.0f, t = v[tuck] / 100.0f, down = glideFor (sr, 220.0 * std::pow (14.0, (double) k) * (0.5 + 0.12 * charge)), fill = glideFor (sr, 2500.0);
        for (auto& f : side) f.set (sr, 20.0f * std::pow (15.0f, v[bottom] / 100.0f));
        for (auto& f : lo) f.set (sr, 130.0f, 0.6f);
        for (auto& f : hi) f.set (sr, 5500.0f, 0.6f);
        const float lowUp = dbToGain (4.0f * t) - 1.0f, highDown = dbToGain (-7.0f * t) - 1.0f;
        for (int i = 0; i < n; ++i)
        {
            const float x[2] = { l[i], r[i] }; const float db = gainToDb (key.process (loudest (side[0].highpass (x[0]), side[1].highpass (x[1]))) + 1.0e-6f), want = squash (db, at, sl, 14.0f);
            quick += (want - quick) * (want > quick ? up : fast); slow += (want - slow) * (want > slow ? up * 0.6f : down); const float gr = 0.5f * (quick + slow); charge += (gr - charge) * fill; const float g = dbToGain (-gr); float y[2], *io[2] = { l + i, r + i };
            for (int c = 0; c < 2; ++c) { float z = x[c] * g; z = lerp (z, dc[c].process (tube (z, w)), std::min (1.0f, w * 20.0f)); z += lowUp * lo[c].lowpass (z); z += highDown * hi[c].highpass (z); y[c] = z; }
            const float m = fair.process (0.5f * (x[0] * x[0] + x[1] * x[1]), 0.5f * (y[0] * y[0] + y[1] * y[1]), v[match] > 0.5f); for (int c = 0; c < 2; ++c) *io[c] = softCeiling (y[c] * m); story.push (loudest (x[0], x[1]), loudest (*io[0], *io[1]), gr);
        }
    }
private:
    Filter side[2], lo[2], hi[2]; DcBlock dc[2]; Envelope key; float quick = 0, slow = 0, charge = 0;
};
} // namespace msg::fx
