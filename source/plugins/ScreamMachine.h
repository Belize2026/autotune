#pragma once
#include "fx/Parts.h"

namespace msg::fx
{
// Makes talking or shouting sound like a scenecore scream.
class ScreamMachine : public Engine
{
public:
    enum { rage, kind, throat, rattle, voice, teeth, body, tight, twin, room };

    float louder (const float*) const override { return 10.0f; }
    static const Info& info()
    {
        static const Info i {
            "Scream Machine", "Makes talking or light shouting sound like a real scream. It saves your throat. Best on short, loud words.",
            {
                { "rage", "Rage", "How hard it screams.", 0, 100, 65, "%" },
                choice ("kind", "Scream", "The type of scream.", { "High scream", "Low growl", "Pig squeal", "Crunk shout", "Demon pair" }, 0),
                { "throat", "Throat", "Left is a big monster, right is thin and piercing.", -100, 100, 0 },
                { "rattle", "Rattle", "The rough tearing in the voice.", 0, 100, 60 },
                { "voice", "Real voice", "Mixes your clean voice back in, so the words stay clear.", 0, 100, 15 },
                { "teeth", "Teeth", "Bite and edge, so it cuts through guitars.", 0, 100, 55 },
                { "body", "Chest", "Adds weight at the bottom.", 0, 100, 35 },
                { "tight", "Tight", "Shuts off fast when you stop, so there is no hiss between words.", 0, 100, 50 },
                { "twin", "Twin", "A second scream on each side.", 0, 100, 50 },
                { "room", "Room", "Puts the scream in a hall.", 0, 100, 15 },
            },
            {
                { "Scene Kid", "High and sharp. The 2008 sound.", {} },
                { "Breakdown", "Deep growl for the heavy part.", { { "kind", 1 }, { "rage", 80 }, { "throat", -30 }, { "body", 70 }, { "twin", 60 }, { "output", -1.5f } } },
                { "Squeal", "You know the one.", { { "kind", 2 }, { "rage", 75 }, { "rattle", 80 }, { "throat", 30 }, { "output", 1 } } },
                { "Party Shout", "Loud crunkcore gang shout.", { { "kind", 3 }, { "rage", 55 }, { "twin", 100 }, { "voice", 35 }, { "output", -2 } } },
                { "Two Demons", "One high, one low, both angry.", { { "kind", 4 }, { "rage", 80 }, { "twin", 80 }, { "room", 35 } } },
                { "Angry Hyperpop", "Rough edge on a clean voice.", { { "rage", 40 }, { "voice", 55 }, { "teeth", 70 }, { "twin", 35 } } },
            } };
        return i;
    }

    void prepare (double rate) override
    {
        for (int c = 0; c < 2; ++c) { hp[c].reset(); lp[c].reset(); f1[c].reset(); f2[c].reset(); edge[c].reset(); chest[c].reset(); late[c].prepare ((int) (rate * 0.04)); dc[c].reset(); }
        for (auto& s : up) s.prepare (rate, 34.0f);
        low.prepare (rate, 40.0f); os.prepare(); lev.setup (rate, 2.0f, 110.0f); lev.reset(); gate = 0.0f; noise = {}; slow = 0.0f; sub = 0.0f; room_.prepare (rate); follow.prepare (rate); hz = 160.0f;
    }
    int latency() const override { return os.latency(); }

    void process (float* l, float* r, int n, const float* v, const Transport&) override
    {
        struct K { float st, f1, q1, f2, q2, sub, breath; };
        static const K kinds[] = { { 5.0f, 1150, 1.6f, 2900, 2.2f, 0.25f, 0.5f }, { -5.0f, 480, 1.4f, 1500, 1.5f, 0.8f, 0.35f }, { 9.0f, 900, 3.5f, 2300, 5.0f, 0.55f, 0.3f }, { 1.0f, 900, 1.0f, 2200, 1.2f, 0.1f, 0.25f }, { -8.0f, 620, 1.4f, 2500, 2.0f, 0.65f, 0.45f } };
        const auto& k = kinds[(int) v[kind]];
        const float a = v[rage] / 100.0f, rat = v[rattle] / 100.0f, size = std::exp2 (v[throat] / 100.0f * 0.8f), two = v[twin] / 100.0f;
        const float ratio = std::exp2 (k.st * (0.35f + 0.65f * a) / 12.0f), drive = 2.0f + 26.0f * a * a;
        for (int c = 0; c < 2; ++c)
        {
            hp[c].set (sr, 130.0f - 60.0f * v[body] / 100.0f); lp[c].set (sr, 9500.0f, 0.6f); edge[c].set (sr, 3600.0f, 0.8f); chest[c].set (sr, 210.0f, 0.8f);
            f1[c].set (sr, juce::jlimit (150.0f, 6000.0f, k.f1 * size), k.q1); f2[c].set (sr, juce::jlimit (400.0f, 9000.0f, k.f2 * size), k.q2);
        }
        float mix[kChunk], clean[2][kChunk];
        const float close = v[tight] / 100.0f, shut = 0.004f + 0.05f * close * close, down = fallFor (sr, 0.13 - 0.12 * close);
        for (int i = 0; i < n; ++i)
        {
            const float x = 0.5f * (l[i] + r[i]);
            clean[0][i] = l[i]; clean[1][i] = r[i];
            if (follow.push (x) && follow.voiced) hz = follow.hz;
            const float e = lev.process (std::abs (x));
            level[i] = e;
            gate = e > shut ? gate + (1.0f - gate) * 0.02f : gate * down;
            const float even = x / (e + 0.012f) * 0.35f;       // every word equally loud before it tears
            const float hi = up[0].process (even, ratio), deep = low.process (even, ratio * 0.5f);
            // The tearing: the volume jumps about at half and a third of the note, never quite the same twice.
            slow += (noise.next() - slow) * 0.004f;
            sub = wrapF (sub + juce::jlimit (28.0f, 140.0f, hz * ratio * (v[kind] > 0.5f && v[kind] < 2.5f ? 0.33f : 0.5f)) * (1.0f + slow * 6.0f) / (float) sr);
            const float tear = 1.0f - rat * (0.55f + 0.4f * a) * (0.5f + 0.5f * std::sin (kTau * sub)) - rat * 0.4f * std::abs (noise.next()) * a;
            mix[i] = ((hi + deep * k.sub * 1.4f) * tear * 1.5f + noise.next() * k.breath * 0.16f * a * (0.4f + 0.6f * tear)) * gate;
            const float other = up[1].process (even, ratio * (v[kind] > 3.5f ? 2.4f : 0.965f)) * tear * gate * 1.6f;
            late[0].push (other); late[1].push (other);
            l[i] = mix[i] + late[0].read (0.011f * (float) sr) * two * 0.8f; r[i] = mix[i] + late[1].read (0.019f * (float) sr) * two * -0.8f;
        }
        os.process (l, r, n, [=] (float s, int) { const float y = std::tanh (s * drive); return std::tanh (y * 1.6f + 0.25f * y * y) * 0.62f; });
        for (int i = 0; i < n; ++i)
        {
            float* io[2] = { l + i, r + i }; float y[2];
            for (int c = 0; c < 2; ++c)
            {
                float x = dc[c].process (*io[c]);
                x = x * 0.32f + f1[c].bandpass (x) * 0.8f + f2[c].bandpass (x) * 0.75f;
                x += edge[c].bandpass (x) * v[teeth] / 100.0f * 1.5f;
                x = chest[c].bell (x, 1.0f + 1.6f * v[body] / 100.0f);
                y[c] = lp[c].lowpass (hp[c].highpass (x)) * std::min (1.0f, level[i] * 6.0f + 0.35f) * gate * 0.62f;
            }
            float ra, rb; room_.process (y[0], y[1], 1.6f, 0.6f, 0.7f, ra, rb);
            const float w = v[room] / 100.0f, me = v[voice] / 100.0f;
            l[i] = softCeiling (y[0] + ra * w * 1.2f + clean[0][i] * me); r[i] = softCeiling (y[1] + rb * w * 1.2f + clean[1][i] * me);
        }
    }

private:
    QuickShifter up[2], low; VoicePitch follow; Oversampled os; Envelope lev; Noise noise; Room room_; Delay late[2];
    Filter hp[2], lp[2], f1[2], f2[2], edge[2], chest[2]; DcBlock dc[2];
    float gate = 0.0f, slow = 0.0f, sub = 0.0f, hz = 160.0f, level[kChunk] {};
};
} // namespace msg::fx
