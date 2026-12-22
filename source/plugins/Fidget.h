#pragma once
#include "fx/Squash.h"

namespace msg::fx
{
// Extremely fast, like the famous studio box with the push buttons. It can also press its own buttons in time with your song.
class Fidget : public Squeezer
{
public:
    enum { amount, attack, release, buttons, dirt, busy, match };
    static const Info& info()
    {
        static const Info i {
            "Fidget", "A super fast compressor that can not sit still. It grabs every sound in an instant and makes it exciting and loud.",
            {
                { "amount", "Squeeze", "How hard your sound is pushed into it.", 0, 100, 50, "%" },
                { "attack", "Grab", "Left grabs at once. Right lets a tiny click through first.", 0, 100, 40 },
                { "release", "Let go", "Short sounds excited. Long sounds steady.", 40, 1100, 110, "ms" },
                choice ("buttons", "Buttons", "Bigger numbers hold tighter. All of them at once is a famous trick for drums.", { "4", "8", "12", "20", "All of them!" }, 0),
                { "dirt", "Grit", "Rougher the harder it works.", 0, 100, 25 },
                { "busy", "Can not sit still", "It presses its own buttons in time with your song.", 0, 100, 0 },
                onOff ("match", "Same loudness", "Keeps it as loud as before, so you can hear the real difference.", true),
            },
            {
                { "Quick Vocal", "Bright, close and in your face.", {} },
                { "All The Buttons", "Smashed drums with a huge room.", { { "buttons", 4 }, { "amount", 65 }, { "release", 60 }, { "dirt", 60 } } },
                { "Rap Pen", "Every word clicks.", { { "buttons", 1 }, { "attack", 65 }, { "release", 60 }, { "amount", 60 } } },
                { "Leg Bounce", "It moves in time by itself.", { { "busy", 80 }, { "buttons", 2 }, { "amount", 70 } } },
                { "Spin Spin Spin", "Wild and different on every beat.", { { "busy", 100 }, { "buttons", 4 }, { "amount", 80 }, { "dirt", 70 }, { "release", 45 } } },
                { "Hands Still", "Gentle and tidy.", { { "amount", 30 }, { "release", 300 }, { "dirt", 5 } } },
            }, { "Controls" }, false, 1, 190 };
        return i;
    }
    static float line (const float* v) { return -6.0f - 0.32f * v[amount]; }
    static float slope (const float* v) { static const float ratio[] = { 4, 8, 12, 20, 30 }; return slopeOf (ratio[(size_t) juce::jlimit (0, 4, (int) v[buttons])]) * std::min (1.0f, v[amount] / 8.0f); }
    float shape (float db, const std::vector<float>& v) const override { return db - squash (db, line (v.data()), slope (v.data()), v[buttons] > 3.5f ? 1.0f : 5.0f); }
    void prepare (double rate) override { fair.prepare (rate); story.prepare (rate); os.prepare(); gr = 0; over = 0; moved = 0; relMove = 1; for (auto& d : dc) d.reset(); }
    int latency() const override { return os.latency(); }
    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        const bool all = v[buttons] > 3.5f; const float b = v[busy] / 100.0f; const auto step = (juce::uint32) (floorTo (t.ppq * 2.0) & 0xffff); const float go = 0.12f;
        moved += ((dice (step, 7) - 0.5f) * 22.0f * b - moved) * go; relMove += (std::pow (6.0f, (dice (step, 9) - 0.6f) * 1.6f * b) - relMove) * go;
        const float at = line (v) + moved, sl = slope (v), up = glideFor (sr, 0.02 * std::pow (60.0, v[attack] / 100.0) * (all ? 3.0 : 1.0)), down = glideFor (sr, v[release] * relMove * 0.5), k = all ? 1.0f : 5.0f, rough = v[dirt] / 100.0f; float in[2][kChunk];
        for (int i = 0; i < n; ++i)
        {
            const float x[2] = { l[i], r[i] }; in[0][i] = x[0]; in[1][i] = x[1]; const float want = squash (gainToDb (loudest (x[0], x[1]) + 1.0e-6f), at, sl, k); gr += (want - gr) * (want > gr ? up : down);
            // All the buttons: it holds a little too much after each hit, then springs back.
            over += (gr - over) * down * 0.5f; const float g = dbToGain (-(all ? gr * 0.85f + 0.4f * over : gr)); l[i] *= g; r[i] *= g; held[i] = gr;
        }
        const float push = rough * (0.6f + 0.09f * gr) * (all ? 1.6f : 1.0f), lift = dbToGain (std::min (20.0f, gr * 0.6f)); os.process (l, r, n, [=] (float z, int) { return rough < 0.003f ? z : tube (z * lift, push) / lift; });
        for (int i = 0; i < n; ++i)
        {
            float y[2] = { lerp (l[i], dc[0].process (l[i]), std::min (1.0f, rough * 20)), lerp (r[i], dc[1].process (r[i]), std::min (1.0f, rough * 20)) }; const float m = fair.process (0.5f * (in[0][i] * in[0][i] + in[1][i] * in[1][i]), 0.5f * (y[0] * y[0] + y[1] * y[1]), v[match] > 0.5f);
            l[i] = softCeiling (y[0] * m); r[i] = softCeiling (y[1] * m); story.push (loudest (in[0][i], in[1][i]), loudest (l[i], r[i]), held[i]);
        }
    }
private:
    Oversampled os; DcBlock dc[2]; float gr = 0, over = 0, moved = 0, relMove = 1, held[kChunk] {};
};
} // namespace msg::fx
