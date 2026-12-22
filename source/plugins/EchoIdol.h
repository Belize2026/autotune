#pragma once
#include "fx/Tools.h"

namespace msg::fx
{
// An echo where every repeat can change note.
class EchoIdol : public Engine
{
public:
    enum { amount, time, repeats, climb, sides, duck, dirt, tone, wobble, throwIt };

    static const Info& info()
    {
        static const Info i {
            "Echo Idol", "An echo in time with your song, where every repeat can climb or fall in pitch.",
            {
                { "amount", "Echo", "How loud the echoes are.", 0, 100, 40, "%" },
                choice ("time", "Time", "The gap between echoes.", beatNames(), 3),
                { "repeats", "Repeats", "How many echoes you hear. Over 95 it never stops.", 0, 100, 45 },
                { "climb", "Climb", "Each repeat moves this many notes up or down.", -12, 12, 0, "st" },
                { "sides", "Side to side", "Echoes jump between your ears.", 0, 100, 80 },
                { "duck", "Duck", "Echoes go quiet while you sing and come back in the gaps.", 0, 100, 40 },
                { "dirt", "Dirt", "Each repeat gets rougher.", 0, 100, 10 },
                { "tone", "Tone", "Low makes each repeat darker. High keeps them bright.", 0, 100, 55 },
                { "wobble", "Wobble", "Old tape movement.", 0, 100, 10 },
                onOff ("throw", "Mute new sound", "Turn it on and the echoes carry on, but nothing new goes in. Automate it so only one word echoes."),
            },
            {
                { "Hyper Echo", "Bouncy dotted echo.", {} },
                { "Stairway Up", "Climbs an octave each time.", { { "climb", 12 }, { "repeats", 60 }, { "time", 4 } } },
                { "Falling Down", "Drops every time, like a cartoon.", { { "climb", -5 }, { "repeats", 65 }, { "time", 6 }, { "tone", 40 } } },
                { "Slapback", "One quick echo.", { { "time", 8 }, { "repeats", 5 }, { "sides", 20 }, { "duck", 0 }, { "amount", 45 } } },
                { "Dub Siren", "Dark, dirty and long.", { { "time", 3 }, { "repeats", 85 }, { "dirt", 60 }, { "tone", 25 }, { "wobble", 50 } } },
                { "Fifths Machine", "Builds chords out of one note.", { { "climb", 7 }, { "repeats", 55 }, { "time", 4 }, { "amount", 50 } } },
                { "Vocal Space", "Tidy echo that stays out of the way.", { { "time", 2 }, { "repeats", 35 }, { "duck", 80 }, { "tone", 45 } } },
            }, { "Controls" }, false, 0 };
        return i;
    }

    void prepare (double rate) override
    {
        for (int c = 0; c < 2; ++c) { d[c].prepare ((int) (rate * 8.2)); lp[c].reset(); hp[c].reset(); sh[c].prepare (rate, 60.0f); }
        env.setup (rate, 5.0f, 250.0f); env.reset(); gap = -1.0f; send = 1.0f; phase = 0.0;
    }

    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        const float ratio = std::exp2 (v[climb] / 12.0f);
        const bool climbing = std::abs (v[climb]) > 0.01f;
        float want = (float) std::min (8.0 * sr, kBeatLengths[(int) v[time]] / t.beatsPerSample);
        if (climbing) want = std::max (32.0f, want - (float) sh[0].middle());
        gap = gap < 0.0f ? want : gap;
        const float fb = v[repeats] > 95.0f ? 1.0f : v[repeats] / 100.0f * 0.98f, cross = v[sides] / 100.0f, dr = v[dirt] / 100.0f;
        for (int c = 0; c < 2; ++c) { lp[c].set (sr, 900.0f * std::pow (20.0f, v[tone] / 100.0f)); hp[c].set (sr, 90.0f + 120.0f * dr); }
        const float move = std::pow (v[wobble] / 100.0f, 1.5f) * 0.0022f * (float) sr;
        for (int i = 0; i < n; ++i)
        {
            gap += (want - gap) * (float) (1.0 / (sr * 0.06));
            phase = wrap1 (phase + 0.7 / sr);
            send += ((v[throwIt] > 0.5f ? 0.0f : 1.0f) - send) * 0.002f;
            const float key = env.process (std::max (std::abs (l[i]), std::abs (r[i])));
            float y[2];
            for (int c = 0; c < 2; ++c)
            {
                y[c] = d[c].read (gap + move * (1.0f + std::sin (kTau * (float) phase + (float) c * 1.3f)));
                if (climbing) y[c] = sh[c].process (y[c], ratio);
                y[c] = hp[c].highpass (lp[c].lowpass (y[c]));
                if (dr > 0.001f) y[c] = lerp (y[c], std::tanh (y[c] * (1.0f + dr * 7.0f)) / std::pow (1.0f + dr * 7.0f, 0.6f), std::min (1.0f, dr * 3.0f));
            }
            // With "side to side" up, new sound goes into the left and the echoes swap ears.
            const float mid = 0.5f * (l[i] + r[i]) * send;
            const float inL = lerp (l[i] * send, mid * 1.3f, cross), inR = lerp (r[i] * send, 0.0f, cross);
            d[0].push (std::tanh ((inL + lerp (y[0], y[1], cross) * fb) * 0.6f) / 0.6f);
            d[1].push (std::tanh ((inR + lerp (y[1], y[0], cross) * fb) * 0.6f) / 0.6f);
            const float under = 1.0f - v[duck] / 100.0f * juce::jlimit (0.0f, 0.95f, key * 4.0f);
            l[i] += y[0] * under * v[amount] / 100.0f * 1.1f;
            r[i] += y[1] * under * v[amount] / 100.0f * 1.1f;
        }
    }

private:
    Delay d[2];
    Filter lp[2], hp[2];
    QuickShifter sh[2];
    Envelope env;
    float gap = -1.0f, send = 1.0f;
    double phase = 0.0;
};
} // namespace msg::fx
