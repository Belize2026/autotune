#pragma once
#include "fx/Squash.h"

namespace msg::fx
{
// One knob for holding feelings in or letting them all out. It works around the normal loudness of your sound, so it needs no setting up.
class BigFeelings : public Squeezer
{
public:
    enum { feel, speed, colour, much, bottom, edge, match };
    static const Info& info()
    {
        static const Info i {
            "Big Feelings", "Left holds the feelings in, so everything is even. Right lets them all out: loud parts get bigger and quiet parts get smaller.",
            {
                { "feel", "Feelings", "Left holds them in. Right lets them out. The middle does nothing.", -100, 100, -55 },
                { "speed", "Speed", "How quickly the feelings change.", 0, 100, 55 },
                choice ("colour", "Mood", "The flavour of the distortion.", { "Clear", "Warm", "Angry", "Both" }, 1),
                { "much", "How strong is the mood", "More mood when it works hard.", 0, 100, 30 },
                { "bottom", "Ignore bass", "Low sounds do not change the feelings.", 0, 100, 30 },
                { "edge", "Sensitive ears", "Sharp sounds count for more, so harsh notes get held more.", 0, 100, 20 },
                onOff ("match", "Same loudness", "Keeps it as loud as before, so you can hear the real difference.", true),
            },
            {
                { "Hold It In", "Every word is just as loud.", {} },
                { "Let It All Out", "Huge hits and quiet gaps.", { { "feel", 70 }, { "speed", 70 } } },
                { "Quiet Tears", "Warm and very even.", { { "feel", -85 }, { "speed", 25 }, { "much", 55 } } },
                { "Slam The Door", "Angry drums.", { { "feel", 90 }, { "speed", 90 }, { "colour", 2 }, { "much", 70 }, { "bottom", 0 } } },
                { "Scream In A Pillow", "Smashed flat and dirty.", { { "feel", -100 }, { "speed", 95 }, { "colour", 3 }, { "much", 100 } } },
                { "A Little Braver", "Adds some life to a flat song.", { { "feel", 30 }, { "speed", 50 }, { "much", 10 } } },
            }, { "Controls" }, false, 1, 190 };
        return i;
    }
    static float change (float db, float normal, float f) { if (db < -70.0f) return 0.0f; const float quiet = clamp01 ((db + 70.0f) / 18.0f); return juce::jlimit (-26.0f, 12.0f, f * 0.85f * (db - normal)) * quiet; }
    float shape (float db, const std::vector<float>& v) const override { return db + change (db, shownNormal.load(), v[feel] / 100.0f); }
    void prepare (double rate) override { fair.prepare (rate); story.prepare (rate); os.prepare(); normal = -24.0f; now = 0; heard = 0; for (int c = 0; c < 2; ++c) { side[c].reset(); sharp[c].reset(); dc[c].reset(); } key.setup (rate, 1.0f, 30.0f); key.reset(); }
    int latency() const override { return os.latency(); }
    void process (float* l, float* r, int n, const float* v, const Transport&) override
    {
        const float f = v[feel] / 100.0f, k = v[speed] / 100.0f, up = glideFor (sr, 60.0 * std::pow (0.012, (double) k)), down = glideFor (sr, 700.0 * std::pow (0.06, (double) k)), ear = dbToGain (12.0f * v[edge] / 100.0f); for (auto& q : side) q.set (sr, 20.0f * std::pow (15.0f, v[bottom] / 100.0f)); for (auto& q : sharp) q.set (sr, 4200.0f, 0.8f);
        float in[2][kChunk], g_[kChunk];
        for (int i = 0; i < n; ++i)
        {
            in[0][i] = l[i]; in[1][i] = r[i]; const float db = gainToDb (key.process (loudest (sharp[0].bell (side[0].highpass (l[i]), ear), sharp[1].bell (side[1].highpass (r[i]), ear))) + 1.0e-6f);
            // Its idea of normal comes quickly at first, then moves slowly.
            if (db > -60.0f) { heard = std::min (heard + 1.0f, (float) sr * 3.0f); normal += (db - normal) / std::max (200.0f, heard * 0.7f); }
            const float want = change (db, normal, f); now += (want - now) * (std::abs (want) > std::abs (now) ? up : down); g_[i] = now; const float g = dbToGain (now); l[i] *= g; r[i] *= g;
        }
        shownNormal.store (normal, std::memory_order_relaxed); const int mood = (int) v[colour]; const float m0 = mood == 0 ? 0.0f : v[much] / 100.0f, a = m0 * (0.55f + 0.045f * std::min (14.0f, std::abs (now))), loud = std::max (0.06f, dbToGain (normal + 6.0f));
        // Warm bends one side of the wave. Angry squares it off.
        os.process (l, r, n, [=] (float z, int) { if (a < 0.002f) return z; const float x = z / loud, two = std::tanh (x + 0.45f * a * x * x / (1.0f + std::abs (x) * 0.6f)), three = std::tanh (x * (1.0f + 3.5f * a)) / (1.0f + 1.2f * a); return loud * lerp (x, mood == 1 ? two : mood == 2 ? three : 0.5f * (two + three), a > 0.4f ? 1.0f : a * 2.5f); });
        for (int i = 0; i < n; ++i)
        {
            float y[2] = { a > 0.002f ? dc[0].process (l[i]) : l[i], a > 0.002f ? dc[1].process (r[i]) : r[i] }; const float m = fair.process (0.5f * (in[0][i] * in[0][i] + in[1][i] * in[1][i]), 0.5f * (y[0] * y[0] + y[1] * y[1]), v[match] > 0.5f); l[i] = softCeiling (y[0] * m); r[i] = softCeiling (y[1] * m); story.push (loudest (in[0][i], in[1][i]), loudest (l[i], r[i]), -g_[i]);
        }
    }
private:
    Oversampled os; Filter side[2], sharp[2]; DcBlock dc[2]; Envelope key; float normal = -24, now = 0, heard = 0; std::atomic<float> shownNormal { -24.0f };
};
} // namespace msg::fx
