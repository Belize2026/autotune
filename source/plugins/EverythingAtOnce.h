#pragma once
#include "fx/Squash.h"

namespace msg::fx
{
// Splits the sound in three. Each part is pushed down when it is loud and pulled up when it is quiet, all the time. The sound of modern bass music and hyperpop.
class EverythingAtOnce : public Squeezer
{
public:
    enum { depth, speed, lift, hold, low, mid, high, guard };
    static const Info& info()
    {
        static const Info i {
            "Everything At Once", "You hear every tiny detail at the same time. Quiet things come up, loud things go down. The classic hyperpop sparkle.",
            {
                { "depth", "How much", "How much of everything. Try 20 on a voice and 60 on a synth.", 0, 100, 45, "%" },
                { "speed", "Speed", "Right is fast and fizzy.", 0, 100, 50 },
                { "lift", "Quiet things up", "Pulls up breaths, tails and tiny sounds.", 0, 100, 75 },
                { "hold", "Loud things down", "Pushes down the peaks.", 0, 100, 80 },
                { "low", "Low", "Bass and kick.", -12, 12, 0, "dB" },
                { "mid", "Middle", "Voices and chords.", -12, 12, 0, "dB" },
                { "high", "High", "Air and sparkle.", -12, 12, 0, "dB" },
                { "guard", "Protect my ears", "Stops the top from getting too sharp.", 0, 100, 40 },
            },
            {
                { "Full Sparkle", "For synths and drops.", {} },
                { "Vocal Detail", "Every breath, but not harsh.", { { "depth", 25 }, { "guard", 75 }, { "low", -2 } } },
                { "Way Too Much", "On purpose.", { { "depth", 100 }, { "speed", 80 }, { "lift", 100 }, { "hold", 100 }, { "guard", 10 } } },
                { "Reese Bass", "Huge moving bass.", { { "depth", 80 }, { "low", 2 }, { "mid", 2 }, { "speed", 35 } } },
                { "Only The Tails", "Pulls out the echoes and rooms.", { { "hold", 0 }, { "lift", 100 }, { "depth", 60 } } },
                { "Tidy", "Only pushes down.", { { "lift", 0 }, { "depth", 60 }, { "guard", 60 } } },
            }, { "Controls" }, false, 0, 190 };
        return i;
    }
    // Positive goes down, negative comes up.
    static float change (float db, float top, float bottom, float up, float down) { float o = db > top ? (db - top) * 0.92f * down : 0.0f; if (db < bottom) o -= std::min (30.0f, (bottom - db) * 0.72f) * up * clamp01 ((db + 78.0f) / 22.0f); return o; }
    float shape (float db, const std::vector<float>& v) const override { return db - change (db, -26.0f, -34.0f, v[lift] / 100.0f, v[hold] / 100.0f) * v[depth] / 100.0f; }
    void prepare (double rate) override { story.prepare (rate); for (int c = 0; c < 2; ++c) { lowCut[c].reset(); highCut[c].reset(); lineUp[c].reset(); ear[c].reset(); soft[c].reset(); } for (int b = 0; b < 3; ++b) { env[b].reset(); gain[b] = 0; } sharp.setup (rate, 1.0f, 60.0f); sharp.reset(); deep.setup (rate, 1.0f, 60.0f); deep.reset(); }
    void process (float* l, float* r, int n, const float* v, const Transport&) override
    {
        const float d = v[depth] / 100.0f, k = (float) std::pow (12.0, (0.5 - v[speed] / 100.0) * 1.3); static const float att[] = { 28, 14, 8 }, rel[] = { 180, 130, 90 }, top[] = { -24, -26, -31 }, bottom[] = { -32, -34, -40 }, extra[] = { 3.5f, 1.5f, 4.0f }; float up[3], down[3], set[3] = { v[low], v[mid], v[high] };
        for (int b = 0; b < 3; ++b) { env[b].setup (sr, 1.0f, 18.0f); up[b] = glideFor (sr, att[b] * k); down[b] = glideFor (sr, rel[b] * k); } for (int c = 0; c < 2; ++c) { lowCut[c].set (sr, 110.0f); highCut[c].set (sr, 2500.0f); lineUp[c].set (sr, 2500.0f); ear[c].set (sr, 6500.0f, 0.6f); soft[c].set (sr, 9500.0f, 0.4f); } const float care = v[guard] / 100.0f, whole = dbToGain (7.0f * d * v[hold] / 100.0f);
        for (int i = 0; i < n; ++i)
        {
            const float x[2] = { l[i], r[i] }; float p[3][2]; for (int c = 0; c < 2; ++c) { float a, z; lowCut[c].process (x[c], a, z); highCut[c].process (z, p[1][c], p[2][c]); float q0, q1; lineUp[c].process (a, q0, q1); p[0][c] = q0 + q1; }
            float y[2] {}, most = 0;
            for (int b = 0; b < 3; ++b)
            {
                const float want = change (gainToDb (env[b].process (loudest (p[b][0], p[b][1])) + 1.0e-6f), top[b], bottom[b], v[lift] / 100.0f, v[hold] / 100.0f) * d; gain[b] += (want - gain[b]) * (want > gain[b] ? up[b] : down[b]); if (std::abs (gain[b]) > std::abs (most)) most = gain[b];
                const float g = dbToGain (-gain[b] + set[b] + extra[b] * d); y[0] += p[b][0] * g; y[1] += p[b][1] * g;
            }
            const float o[2] = { y[0] * whole, y[1] * whole };
            // Sharp sounds above 6 kHz are turned down when they stick out from the rest.
            const float h0 = ear[0].highpass (o[0]), h1 = ear[1].highpass (o[1]), sting = sharp.process (loudest (h0, h1)), rest = deep.process (loudest (o[0] - h0, o[1] - h1)), all = 0.025f + 0.22f * rest, g = sting > all ? lerp (1.0f, std::max (0.15f, all / sting), care) : 1.0f; l[i] = softCeiling (soft[0].bell (o[0], g)); r[i] = softCeiling (soft[1].bell (o[1], g)); story.push (loudest (x[0], x[1]), loudest (l[i], r[i]), most);
        }
    }
private:
    Split lowCut[2], highCut[2], lineUp[2]; Filter ear[2], soft[2]; Envelope env[3], sharp, deep; float gain[3] {};
};
} // namespace msg::fx
