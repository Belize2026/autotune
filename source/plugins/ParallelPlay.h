#pragma once
#include "fx/Squash.h"
#include "fx/Rack.h"

namespace msg::fx
{
// Two copies of your sound sit next to each other and do their own thing. One is not touched. The other is squashed flat, bright and rough.
class ParallelPlay : public Squeezer
{
public:
    enum { buddy, crush, smile, dirt, wide, turns, speed, match };
    static const Info& info()
    {
        static const Info i {
            "Parallel Play", "Your sound stays the same. A squashed friend plays next to it and makes it huge. Famous on drums and vocals.",
            {
                { "buddy", "Friend", "How loud the friend is. Your own sound is never touched.", 0, 100, 45, "%" },
                { "crush", "How squashed", "How flat the friend is.", 0, 100, 75 },
                { "smile", "Smile", "The friend gets more bottom and more sparkle.", 0, 100, 45 },
                { "dirt", "Messy friend", "The friend gets rough.", 0, 100, 20 },
                { "wide", "Sits apart", "The friend moves to the sides, so the middle stays clear.", 0, 100, 30 },
                { "turns", "Take turns", "The friend waits while you are loud, and fills the gaps.", 0, 100, 0 },
                { "speed", "Speed", "Right is fast and pumps.", 0, 100, 60 },
                onOff ("match", "Same loudness", "Keeps it as loud as before, so you can hear the real difference.", false),
            },
            {
                { "New York Friend", "Big drums that still snap.", {} },
                { "Vocal Shadow", "Your voice, but always there.", { { "buddy", 40 }, { "smile", 60 }, { "wide", 15 }, { "dirt", 10 }, { "speed", 40 } } },
                { "Loud Friend", "Rough, wide and wild.", { { "buddy", 75 }, { "crush", 100 }, { "dirt", 75 }, { "wide", 70 } } },
                { "Polite Friend", "Only talks in the gaps.", { { "turns", 90 }, { "buddy", 70 }, { "speed", 80 } } },
                { "Big Bottom", "Fat 808s and kicks.", { { "smile", 90 }, { "wide", 0 }, { "dirt", 35 }, { "speed", 30 } } },
            }, { "Controls" }, false, 0, 190 };
        return i;
    }
    static float line (const float* v) { return -14.0f - 0.32f * v[crush]; }
    static float slope (const float* v) { return 0.55f + 0.0042f * v[crush]; }
    float shape (float db, const std::vector<float>& v) const override { const float line_ = line (v.data()), b = v[buddy] / 100.0f, f = db - squash (db, line_, slope (v.data()), 5.0f) - line_ * slope (v.data()) * 0.8f; return gainToDb (dbToGain (db) + b * 0.8f * dbToGain (f)); }
    void prepare (double rate) override { fair.prepare (rate); story.prepare (rate); gr = 0; for (int c = 0; c < 2; ++c) { lo[c].reset(); hi[c].reset(); dc[c].reset(); clip[c].reset(); } far.reset(); busy.setup (rate, 3.0f, 160.0f); busy.reset(); }
    void process (float* l, float* r, int n, const float* v, const Transport&) override
    {
        const float b = v[buddy] / 100.0f, at = line (v), sl = slope (v), k = v[speed] / 100.0f, up = glideFor (sr, 12.0 * std::pow (0.05, (double) k)), down = glideFor (sr, 500.0 * std::pow (0.09, (double) k)), s = v[smile] / 100.0f, d = v[dirt] / 100.0f, w = v[wide] / 100.0f, wait = v[turns] / 100.0f, back = dbToGain (-at * sl * 0.8f) * 0.8f;
        for (auto& f : lo) f.set (sr, 95.0f, 0.65f);
        for (auto& f : hi) f.set (sr, 6500.0f, 0.6f);
        far.set (sr, 180.0f); const float a = dbToGain (9.0f * s) - 1.0f, z_ = dbToGain (11.0f * s) - 1.0f, drive = 1.0f + 14.0f * d * d, trim = std::pow (drive, -0.6f);
        for (int i = 0; i < n; ++i)
        {
            const float x[2] = { l[i], r[i] }, big = loudest (x[0], x[1]), want = squash (gainToDb (big + 1.0e-6f), at, sl, 5.0f); gr += (want - gr) * (want > gr ? up : down); const float quiet = 1.0f - wait * clamp01 (busy.process (big) * 7.0f), g = dbToGain (-gr) * back * b * quiet; float y[2];
            for (int c = 0; c < 2; ++c) { float z = x[c]; z += a * lo[c].lowpass (z); z += z_ * hi[c].highpass (z); z *= g; if (d > 0.003f) z = dc[c].process (clip[c].process (z * drive) * trim); y[c] = z; }
            // The sides grow, the middle steps back. The deep part stays in the middle.
            const float mid = 0.5f * (y[0] + y[1]), diff = 0.5f * (y[0] - y[1]) * (1.0f + 1.8f * w), away = far.highpass (mid); const float m = mid - 0.55f * w * away; float o[2] = { x[0] + m + diff, x[1] + m - diff };
            const float q = fair.process (0.5f * (x[0] * x[0] + x[1] * x[1]), 0.5f * (o[0] * o[0] + o[1] * o[1]), v[match] > 0.5f); l[i] = b < 0.001f ? x[0] : softCeiling (o[0] * q); r[i] = b < 0.001f ? x[1] : softCeiling (o[1] * q); story.push (big, loudest (l[i], r[i]), gr);
        }
    }
private:
    Filter lo[2], hi[2], far; DcBlock dc[2]; SoftClip clip[2]; Envelope busy; float gr = 0;
};
} // namespace msg::fx
