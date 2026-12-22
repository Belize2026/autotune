#pragma once
#include "fx/Parts.h"
#include "msg/Theme.h"

namespace msg::fx
{
// Plays your song through other people's speakers.
class CarTest : public Engine
{
public:
    enum { amount, where, volume, around, mono, safe };

    static const Info& info()
    {
        static const Info i {
            "Car Test", "Hear your song on a phone, in a car, in a club and more, without leaving your chair. Put it last on the master track.",
            {
                { "amount", "Test", "0 is your own speakers. 100 is theirs.", 0, 100, 100, "%" },
                choice ("where", "Listen on", "What to check: phone, can you hear the bass line? Car, is the bass too big? Club, is the kick strong?", { "Phone speaker", "Laptop", "Car", "Cheap earbuds", "Bluetooth speaker", "Club", "TV", "Kitchen radio", "Next room" }, 0),
                choice ("volume", "How loud", "Ears hear less bass and less top when it is quiet. Quiet shows if the vocal is loud enough.", { "Normal", "Quiet", "Very quiet" }, 0),
                { "around", "Noise around you", "Adds road, crowd or kitchen noise while your song plays, like in real life.", 0, 100, 0 },
                onOff ("mono", "One speaker", "Joins left and right, as many phones and clubs do. Anything that vanishes needs to be less wide."),
                onOff ("safe", "Off when exporting", "Turns itself off when you save your song, so the test never ends up in the file.", true),
            },
            {
                { "Phone Check", "Most people will hear it like this.", {} },
                { "Drive Around", "Too much bass shows up here.", { { "where", 2 }, { "around", 25 } } },
                { "Quiet Check", "Can you still hear the vocal?", { { "where", 1 }, { "volume", 2 } } },
                { "Club Check", "Is the kick bigger than everything?", { { "where", 5 }, { "mono", 1 } } },
                { "Party Speaker", "One small loud box.", { { "where", 4 }, { "mono", 1 }, { "around", 40 } } },
                { "From The Next Room", "If it still sounds balanced here, the mix is good.", { { "where", 8 } } },
            }, { "Controls" }, false, 0, 0, 0, false };
        return i;
    }

    void prepare (double rate) override { for (int c = 0; c < 2; ++c) { for (auto& f : cut[c]) f.reset(); for (auto& f : bell[c]) f.reset(); hum[c].reset(); } rm.prepare (rate); env.setup (rate, 3.0f, 160.0f); env.reset(); here.setup (rate, 30.0f, 1200.0f); here.reset(); noise = {}; motor = 0.0f; on = -1.0f; hold = 1.0f; near = 0.0f; }

    void process (float* l, float* r, int n, const float* v, const Transport&) override
    {
        struct Box { float lo; int steep; float hi; float hz[3], db[3], q[3]; float narrow, room, roomTime, limit, trim; };
        static const Box all[] = {
            { 420, 2, 13000, { 900, 2600, 6200 }, { 3, 5, -4 }, { 1.0f, 1.2f, 1.6f }, 0.75f, 0.05f, 0.25f, 0.35f, 0.9f }, { 190, 2, 15000, { 420, 1300, 4200 }, { 3, -2, 3 }, { 1.4f, 1.0f, 1.3f }, 0.3f, 0.06f, 0.3f, 0.45f, 0.95f }, { 28, 1, 14000, { 62, 210, 3200 }, { 8, 3, -3 }, { 0.8f, 1.3f, 1.0f }, 0.35f, 0.28f, 0.14f, 1.0f, 0.5f }, { 35, 1, 16000, { 110, 2900, 8500 }, { 5, 5, 4 }, { 0.7f, 1.6f, 2.0f }, 0.0f, 0.0f, 0.2f, 1.0f, 0.75f },
            { 75, 2, 12500, { 120, 480, 3500 }, { 6, -2, 2 }, { 1.0f, 0.9f, 1.2f }, 0.85f, 0.12f, 0.4f, 0.4f, 0.85f }, { 25, 2, 13500, { 52, 260, 5200 }, { 8, -3, 2 }, { 0.8f, 0.8f, 1.0f }, 0.5f, 0.5f, 1.4f, 0.7f, 0.42f }, { 130, 2, 11500, { 300, 1100, 3000 }, { 2, 2, 3 }, { 1.0f, 1.0f, 1.0f }, 0.4f, 0.2f, 0.5f, 0.55f, 0.9f }, { 240, 2, 6200, { 640, 1500, 3000 }, { 4, 3, 2 }, { 1.4f, 1.4f, 1.2f }, 1.0f, 0.15f, 0.35f, 0.4f, 0.95f }, { 45, 1, 1100, { 130, 320, 700 }, { 4, 2, -3 }, { 1.0f, 1.0f, 1.0f }, 0.9f, 0.7f, 0.7f, 1.0f, 1.0f } };
        const int w = (int) v[where], q = (int) v[volume]; const auto& b = all[w]; const float a = v[amount] / 100.0f, busy = v[around] / 100.0f; const bool one = v[mono] > 0.5f, skip = v[safe] > 0.5f && exporting.load (std::memory_order_relaxed);
        const float quietLow = q == 0 ? 0.0f : q == 1 ? -7.0f : -13.0f, quietTop = q == 0 ? 0.0f : q == 1 ? -2.0f : -4.0f, quietAll = q == 0 ? 1.0f : q == 1 ? 0.5f : 0.22f;
        for (int c = 0; c < 2; ++c) { cut[c][0].set (sr, b.lo, b.steep == 2 ? 0.541f : 0.7071f); cut[c][1].set (sr, b.lo, 1.307f); cut[c][2].set (sr, b.hi, 0.541f); cut[c][3].set (sr, b.hi, 1.307f); for (int k = 0; k < 3; ++k) bell[c][k].set (sr, b.hz[k], b.q[k]); bell[c][3].set (sr, 70.0f, 0.5f); bell[c][4].set (sr, 11000.0f, 0.6f); }
        for (int i = 0; i < n; ++i)
        {
            on = on < 0.0f ? (skip ? 0.0f : a) : on + ((skip ? 0.0f : a) - on) * 0.003f; const float x[2] = { l[i], r[i] }, m = 0.5f * (x[0] + x[1]); float y[2]; const float nar = one ? 1.0f : b.narrow;
            for (int c = 0; c < 2; ++c)
            {
                float s = lerp (x[c], m, nar); s = cut[c][0].highpass (s); if (b.steep == 2) s = cut[c][1].highpass (s); s = cut[c][3].lowpass (cut[c][2].lowpass (s)); for (int k = 0; k < 3; ++k) s = bell[c][k].bell (s, dbToGain_ (b.db[k])); if (q > 0) s = bell[c][4].bell (bell[c][3].bell (s, dbToGain_ (quietLow)), dbToGain_ (quietTop)); y[c] = s * b.trim;
            }
            if (b.room > 0.001f) { float ra, rb; rm.process (y[0] * b.room, y[1] * b.room, b.roomTime, w == 5 ? 0.9f : 0.15f, 0.4f, ra, rb); y[0] += ra; y[1] += one ? ra : rb; if (one) y[1] = y[0]; }
            const float e = env.process (std::max (std::abs (y[0]), std::abs (y[1]))), g = e > b.limit ? std::pow (b.limit / e, 0.85f) : 1.0f; hold += (g - hold) * 0.02f; y[0] = softCeiling (y[0] * hold) * quietAll; y[1] = softCeiling (y[1] * hold) * quietAll;       // small speakers squash loud music
            const float there = here.process (std::abs (m)) > 0.002f ? 1.0f : 0.0f; near += (there - near) * 0.0002f;
            if (busy > 0.003f) { motor = wrapF (motor + 38.0f / (float) sr); for (int c = 0; c < 2; ++c) { hum[c].set (sr, w == 2 ? 130.0f : 550.0f, 0.5f); const float z = noise.next(); y[c] += (hum[c].bandpass (z) * 0.16f + (w == 2 ? 0.03f * std::sin (kTau * motor) : z * 0.004f)) * busy * near; } }
            l[i] = lerp (x[0], y[0], on); r[i] = lerp (x[1], y[1], on);
        }
    }
private:
    static float dbToGain_ (float db) { return std::pow (10.0f, db * 0.05f); }
    Filter cut[2][4], bell[2][5], hum[2]; Room rm; Envelope env, here; Noise noise; float motor = 0.0f, on = 1.0f, hold = 1.0f, near = 0.0f;
};
} // namespace msg::fx
