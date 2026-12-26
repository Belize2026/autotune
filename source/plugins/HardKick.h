#pragma once
#include "fx/Tools.h"

namespace msg::fx
{
// Turns a normal kick into a rave kick.
class HardKick : public Engine
{
public:
    enum { amount, type, tok, body, tail, screech, rumble, low, top };

    float louder (const float*) const override { return 2.5f; }
    static const Info& info()
    {
        static const Info i {
            "Hard Kick", "Turns a normal kick into a rave kick: hardstyle, hardcore, donk or techno. Put it on your kick track.",
            {
                { "amount", "Hard", "How much distortion.", 0, 100, 65, "%" },
                choice ("type", "Type", "The flavour of distortion.", { "Warm", "Hard", "Folded", "Broken" }, 1),
                { "tok", "Tok", "The knock at the very start of the kick.", 0, 100, 45 },
                { "body", "Punch note", "Which part of the kick gets pushed hardest into the distortion.", 60, 900, 170, "Hz" },
                { "tail", "Tail", "Makes the end of the kick longer and louder.", 0, 100, 40 },
                { "screech", "Screech", "A ringing note that sweeps down with the kick.", 0, 100, 0 },
                { "rumble", "Rumble", "A dark techno rumble that fills the gap after the kick.", 0, 100, 0 },
                { "low", "Low end", "Turns the clean sub under the distortion up or down.", -12, 12, 0, "dB" },
                { "top", "Top", "Takes the fizz off the top. High is brighter.", 1500, 18000, 9000, "Hz" },
            },
            {
                { "Rave Kick", "Loud with a clear knock.", {} },
                { "Hardstyle", "Long tail and a big tok.", { { "amount", 80 }, { "tok", 75 }, { "tail", 80 }, { "body", 210 }, { "screech", 25 } } },
                { "Hardcore", "Brutal. For ravecore and gabber.", { { "amount", 100 }, { "type", 3 }, { "tail", 90 }, { "body", 260 }, { "top", 12000 }, { "output", 2.5f } } },
                { "Donk", "Short, hollow and bouncy.", { { "type", 2 }, { "body", 420 }, { "tail", 5 }, { "tok", 60 }, { "screech", 45 }, { "output", 2.5f } } },
                { "Techno Rumble", "A round kick with a rolling low end.", { { "amount", 35 }, { "type", 0 }, { "rumble", 70 }, { "tail", 15 }, { "top", 6000 } } },
                { "Hyperpop Thud", "Short and loud.", { { "amount", 75 }, { "tail", 20 }, { "tok", 55 }, { "low", 3 } } },
            } };
        return i;
    }

    void prepare (double rate) override
    {
        os.prepare();
        for (int c = 0; c < 2; ++c) { low1[c].set (rate, 85.0f); low1[c].reset(); bodyF[c].reset(); lp[c].reset(); tokHp[c].reset(); dc[c].reset(); delayClean[c].prepare (64); }
        fast.setup (rate, 0.3f, 25.0f); slow.setup (rate, 12.0f, 160.0f); level.setup (rate, 1.0f, 220.0f);
        fast.reset(); slow.reset(); level.reset();
        ring.reset(); rumLp.reset(); rumLp2.reset();
        for (int k = 0; k < 4; ++k) room[k].prepare ((int) (rate * (0.031 + 0.011 * k)));
        sweep = 0.0f; duck = 0.0f;
    }
    int latency() const override { return os.latency(); }

    void process (float* l, float* r, int n, const float* v, const Transport&) override
    {
        const float a = v[amount] / 100.0f, drive = std::pow (60.0f, a);
        const int kind = (int) v[type];
        const float lowGain = dbToGain (v[low]), tailAmt = v[tail] / 100.0f, scr = v[screech] / 100.0f, rum = v[rumble] / 100.0f;
        for (int c = 0; c < 2; ++c) { bodyF[c].set (sr, v[body], 0.9f); lp[c].set (sr, v[top]); tokHp[c].set (sr, 1800.0f); }
        rumLp.set (sr, 110.0f); rumLp2.set (sr, 110.0f);
        std::array<float, kChunk> envs {}, rumbleOut {};
        float* io[2] = { l, r };
        for (int i = 0; i < n; ++i)
        {
            const float x = std::max (std::abs (l[i]), std::abs (r[i]));
            const float f = fast.process (x), s = slow.process (x), e = level.process (x);
            envs[(size_t) i] = e;
            const float hit = juce::jlimit (0.0f, 1.0f, (f - s * 1.25f) * 3.0f / (e + 0.05f));
            sweep = std::max (sweep * (1.0f - 9.0f / (float) sr), hit);
            // The tail: hold the level up as the kick fades.
            const float hold = std::min (8.0f, std::pow (0.7f / std::max (0.03f, s), tailAmt * 0.75f));
            const float mono = 0.5f * (l[i] + r[i]);

            // Rumble: a dark little room that gets out of the way of each kick.
            const float into = std::tanh (rumLp.lowpass (mono) * 2.0f) * rum;
            float y = 0.0f;
            for (int k = 0; k < 4; ++k) { const float old = room[k].at ((int) (sr * (0.029 + 0.011 * k))); y += old; room[k].push (into + old * -0.78f + (k > 0 ? roomLast * 0.08f : 0.0f)); }
            roomLast = y;
            duck += ((e > 0.12f ? s * 1.4f : 0.0f) - duck) * 0.004f;
            rumbleOut[(size_t) i] = rumLp2.lowpass (y) * 0.55f * (1.0f - juce::jlimit (0.0f, 0.85f, duck));

            if ((i & 7) == 0) ring.set (sr, 180.0f + 2600.0f * sweep * sweep, 9.0f);
            const float ringing = ring.bandpass (mono * hold) * scr * 2.2f;
            for (int c = 0; c < 2; ++c)
            {
                float lo, hi;
                low1[c].process (io[c][i], lo, hi);
                delayClean[c].push (lo * hold);
                float z = lo * 0.6f + hi;
                z = bodyF[c].bell (z, 1.0f + 1.8f * a) * hold + ringing;
                z += tokHp[c].highpass (io[c][i]) * hit * v[tok] / 100.0f * 5.0f;
                io[c][i] = z;
            }
        }
        const float trim = std::pow (drive, -0.32f) * 0.95f;
        os.process (l, r, n, [=] (float x, int)
        {
            const float d = x * drive;
            switch (kind)
            {
                case 0: return (std::tanh (d * 0.8f + 0.25f) - std::tanh (0.25f)) * trim;
                case 1: return juce::jlimit (-1.0f, 1.0f, d * 0.9f - 0.12f * d * std::abs (std::tanh (d))) * trim;
                case 2: return std::sin (kPi * 0.5f * std::tanh (d * 0.25f) * (1.0f + 2.5f * a)) * trim;
                default: { const float t = std::tanh (d * 1.3f); return (t - 0.45f * std::sin (t * 7.5f) * a) * trim; }
            }
        });
        const int lat = os.latency();
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < n; ++i)
            {
                const float clean = delayClean[c].at (n - 1 - i + lat);
                const float y = dc[c].process (lp[c].lowpass (io[c][i])) + clean * 0.7f * lowGain * (0.4f + 0.6f * a) + rumbleOut[(size_t) i];
                io[c][i] = softCeiling (y);
            }
    }

private:
    Oversampled os;
    Split low1[2];
    Filter bodyF[2], lp[2], tokHp[2], ring, rumLp, rumLp2;
    DcBlock dc[2];
    Delay delayClean[2], room[4];
    Envelope fast, slow, level;
    float sweep = 0.0f, duck = 0.0f, roomLast = 0.0f;
};
} // namespace msg::fx
