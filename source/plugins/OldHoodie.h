#pragma once
#include "fx/Squash.h"
#include "fx/Rack.h"

namespace msg::fx
{
// Like the huge old tube compressors: the louder it gets, the tighter it holds. Then a worn tape on top.
class OldHoodie : public Squeezer
{
public:
    enum { amount, worn, loose, age, cosy, match };
    static const Info& info()
    {
        static const Info i {
            "Old Hoodie", "The soft one you always wear. A warm old compressor with worn tape on top. Everything feels rounder and closer.",
            {
                { "amount", "Hug", "How tightly it holds you.", 0, 100, 45, "%" },
                { "worn", "Worn in", "Warm and a little fuzzy, like tape that was played a lot.", 0, 100, 35 },
                { "loose", "Loose threads", "The tape wobbles.", 0, 100, 15 },
                { "age", "Age", "New is quick. Old is slow and lazy.", 0, 100, 45 },
                { "cosy", "Cosy", "Less sharp top, more soft bottom.", 0, 100, 30 },
                onOff ("match", "Same loudness", "Keeps it as loud as before, so you can hear the real difference.", true),
            },
            {
                { "Favourite Hoodie", "Warm and steady.", {} },
                { "Fresh From The Dryer", "Warm but clean.", { { "worn", 15 }, { "loose", 0 }, { "cosy", 45 }, { "age", 20 } } },
                { "Falling Apart", "Holes everywhere.", { { "worn", 90 }, { "loose", 80 }, { "cosy", 60 }, { "amount", 70 } } },
                { "Whole Song Warmth", "For your master track.", { { "amount", 25 }, { "worn", 18 }, { "loose", 0 }, { "cosy", 10 }, { "age", 70 } } },
                { "Hood Up", "Dark and close.", { { "cosy", 95 }, { "amount", 65 }, { "worn", 45 } } },
                { "Thrift Shop Synth", "Pads from an old tape.", { { "loose", 55 }, { "worn", 50 }, { "amount", 55 } } },
            }, { "Controls" }, false, 1, 190 };
        return i;
    }
    // The slope grows with the level, so it never has a corner.
    static float hold (float db, float a) { const float over = std::max (0.0f, db + 12.0f + 34.0f * a); return a < 0.003f ? 0.0f : over * (0.18f + 0.62f * std::min (1.0f, over / 32.0f)); }
    float shape (float db, const std::vector<float>& v) const override { return db - hold (db, v[amount] / 100.0f); }
    void prepare (double rate) override { fair.prepare (rate); story.prepare (rate); gr = slow = 0; wait = (int) (rate * 0.006); for (int c = 0; c < 2; ++c) { clip[c].reset(); d[c].prepare (wait * 3); lo[c].reset(); hi[c].reset(); dc[c].reset(); clip[c].reset(); late[c].prepare (wait); } key.setup (rate, 4.0f, 60.0f); key.reset(); wow = flutter = 0; }
    int latency() const override { return (int) (sr * 0.006); }
    void process (float* l, float* r, int n, const float* v, const Transport&) override
    {
        const float a = v[amount] / 100.0f, w = v[worn] / 100.0f, t = v[loose] / 100.0f, c = v[cosy] / 100.0f, up = glideFor (sr, 6.0 + 0.2 * v[age]), down = glideFor (sr, 90.0 * std::pow (25.0, v[age] / 100.0)), dt = 1.0f / (float) sr; for (auto& f : lo) f.set (sr, 160.0f, 0.6f); for (auto& f : hi) f.set (sr, 3800.0f, 0.5f);
        const float lowUp = dbToGain (4.5f * c) - 1.0f, highDown = dbToGain (-14.0f * c * c - 3.0f * c) - 1.0f, drive = 1.0f + 5.0f * w * w, wet = std::min (1.0f, w * 8.0f);
        for (int i = 0; i < n; ++i)
        {
            const float x[2] = { l[i], r[i] }; const float want = hold (gainToDb (key.process (loudest (x[0], x[1])) + 1.0e-6f), a); gr += (want - gr) * (want > gr ? up : down); const float g = dbToGain (-gr);
            wow = wrapF (wow + 0.62f * dt); flutter = wrapF (flutter + 7.3f * dt); const float move = (float) wait * (1.0f + t * (0.55f * std::sin (kTau * wow) + 0.02f * std::sin (kTau * flutter))); float y[2], was[2];
            for (int q = 0; q < 2; ++q) { was[q] = late[q].process (x[q]); d[q].push (x[q] * g); float z = t < 0.002f ? d[q].at (wait) : d[q].read (move); z = lerp (z, dc[q].process ((clip[q].process (z * drive + 0.12f * w) - std::tanh (0.12f * w)) / std::pow (drive, 0.75f)), wet); z += lowUp * lo[q].lowpass (z); z += highDown * hi[q].highpass (z); y[q] = z; }
            const float m = fair.process (0.5f * (x[0] * x[0] + x[1] * x[1]), 0.5f * (y[0] * y[0] + y[1] * y[1]), v[match] > 0.5f); l[i] = softCeiling (y[0] * m); r[i] = softCeiling (y[1] * m); story.push (loudest (was[0], was[1]), loudest (l[i], r[i]), gr);
        }
    }
private:
    Delay d[2]; msg::FixedDelay late[2]; Filter lo[2], hi[2]; DcBlock dc[2]; SoftClip clip[2]; Envelope key; float gr = 0, slow = 0, wow = 0, flutter = 0; int wait = 300;
};
} // namespace msg::fx
