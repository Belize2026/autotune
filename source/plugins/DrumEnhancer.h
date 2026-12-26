#pragma once
#include "fx/Tools.h"

namespace msg::fx
{
// One knob drums: punch, crunch, glue and boom.
class DrumEnhancer : public Engine
{
public:
    enum { amount, smack, boom, boomHz, crunch, glue, snap, tight, room, clip };

    float louder (const float* v) const override { return 5.5f * v[amount] / 100.0f; }
    static const Info& info()
    {
        static const Info i {
            "Drum Enhancer", "Makes drums hit harder and sound finished. Put it on your drum group or a drum loop.",
            {
                { "amount", "MSG", "Turns everything up or down together.", 0, 100, 70, "%" },
                { "smack", "Smack", "Makes the start of each hit louder.", -100, 100, 45 },
                { "boom", "Boom", "Adds a low note under the kick.", 0, 100, 25 },
                { "boomHz", "Boom note", "The pitch of the boom. Match it to your 808 or your key.", 35, 90, 52, "Hz" },
                { "crunch", "Crunch", "Dirt in the middle, for loud lo-fi drums.", 0, 100, 25 },
                { "glue", "Glue", "Mixes in a squashed copy, so all the drums sound like one kit.", 0, 100, 35 },
                { "snap", "Snap", "Brightens snares and hats only when they hit.", 0, 100, 35 },
                { "tight", "Tight", "Shortens ringing and room sound.", 0, 100, 0 },
                { "room", "Room", "Adds a short real room around the drums.", 0, 100, 10 },
                { "clip", "Clip", "Shaves the peaks, so the drums can be louder.", 0, 100, 35 },
            },
            {
                { "Drum Goodiser", "Punchy and finished.", {} },
                { "Hyperpop Kit", "Loud, bright and crushed.", { { "crunch", 55 }, { "clip", 75 }, { "snap", 60 }, { "smack", 55 }, { "output", -2 } } },
                { "Breakcore Break", "For fast sampled breaks.", { { "crunch", 45 }, { "glue", 75 }, { "tight", 40 }, { "smack", 60 }, { "boom", 0 } } },
                { "Trap Knock", "Hard smack and a low boom.", { { "smack", 75 }, { "boom", 55 }, { "clip", 60 }, { "room", 0 }, { "output", -1 } } },
                { "Rave Room", "Big and live.", { { "room", 60 }, { "glue", 55 }, { "boom", 35 } } },
                { "Soft Kit", "Rounder and quieter hits.", { { "smack", -50 }, { "crunch", 10 }, { "snap", 0 }, { "clip", 10 }, { "glue", 50 }, { "output", 3.5f } } },
            } };
        return i;
    }

    void prepare (double rate) override
    {
        os.prepare(); shaper.prepare (rate); gate.setup (rate, 1.0f, 45.0f); gate.reset(); gateLong.setup (rate, 5.0f, 700.0f); gateLong.reset();
        comp.env.setup (rate, 3.0f, 90.0f); comp.env.reset(); kick.setup (rate, 1.0f, 60.0f); kick.reset(); snapF.setup (rate, 0.4f, 45.0f); snapF.reset(); snapS.setup (rate, 20.0f, 150.0f); snapS.reset();
        kickLp.reset(); kickLp2.reset(); boomEnv = 0.0f; phase = 0.0; armed = true;
        for (int c = 0; c < 2; ++c) { hi[c].reset(); roomHp[c].reset();
            for (int k = 0; k < 4; ++k) { comb[c][k].prepare ((int) (rate * 0.05)); combZ[c][k] = 0; } }
    }
    int latency() const override { return os.latency(); }

    void process (float* l, float* r, int n, const float* v, const Transport&) override
    {
        const float a = v[amount] / 100.0f, bm = v[boom] / 100.0f * a, sn = v[snap] / 100.0f * a, gl = v[glue] / 100.0f * a, tg = v[tight] / 100.0f * a, rm = v[room] / 100.0f * a;
        comp.threshold = -30.0f; comp.ratio = 8.0f; comp.knee = 10.0f; comp.makeup = 14.0f;
        kickLp.set (sr, 110.0f); kickLp2.set (sr, 110.0f);
        for (int c = 0; c < 2; ++c) { hi[c].set (sr, 3500.0f); roomHp[c].set (sr, 250.0f); }
        const float boomDie = std::exp (-1.0f / (float) (sr * 0.16));
        float* io[2] = { l, r };
        for (int i = 0; i < n; ++i)
        {
            const float loud = std::max (std::abs (l[i]), std::abs (r[i]));
            float g = shaper.process (loud, v[smack] / 100.0f * a);
            if (tg > 0.001f)
            {
                const float short_ = gate.process (loud), long_ = gateLong.process (loud);
                g *= std::pow (juce::jlimit (0.02f, 1.0f, short_ / (long_ * 0.5f + 1.0e-4f)), tg * 1.5f);
            }
            const float m = 0.5f * (l[i] + r[i]);
            // Boom: a sine that starts again on every kick.
            const float k = kick.process (std::abs (kickLp2.lowpass (kickLp.lowpass (m))));
            if (armed && k > 0.04f && k > boomEnv * 0.9f) { phase = 0.0; armed = false; rising = (int) (sr * 0.03); }
            if (rising > 0) { --rising; boomEnv = std::max (boomEnv, std::min (1.0f, k * 3.0f)); }
            if (k < boomEnv * 0.45f || k < 0.02f) armed = true;
            boomEnv *= boomDie;
            phase = wrap1 (phase + v[boomHz] * (1.0f + 0.6f * boomEnv * boomEnv) / sr);
            const float boomOut = std::sin (kTau * (float) phase) * boomEnv * bm * 0.9f;
            const float hf = 0.5f * std::abs (hi[0].highpass (l[i]) + hi[1].highpass (r[i]));
            const float open = juce::jlimit (0.0f, 1.0f, (snapF.process (hf) - snapS.process (hf)) * 8.0f);
            const float cg = comp.process (loud * g);
            for (int c = 0; c < 2; ++c)
            {
                float x = io[c][i] * g;
                x += hi[c].high * g * open * sn * 1.6f;
                x = x * (1.0f - 0.3f * gl) + x * cg * gl * 0.55f + boomOut;
                if (rm > 0.001f)
                {
                    static const float ms[2][4] = { { 13.3f, 17.9f, 23.1f, 29.7f }, { 14.1f, 19.3f, 24.7f, 31.1f } };
                    float y = 0.0f; const float in = roomHp[c].highpass (x);
                    for (int q = 0; q < 4; ++q)
                    {
                        const float o = comb[c][q].at ((int) (ms[c][q] * 0.001f * (float) sr));
                        combZ[c][q] += (o - combZ[c][q]) * 0.45f;
                        comb[c][q].push (in + combZ[c][q] * (q & 1 ? -0.72f : 0.72f));
                        y += o * (q < 2 ? 1.0f : -1.0f);
                    }
                    x += y * rm * 0.35f;
                }
                io[c][i] = x;
            }
        }
        const float cr = v[crunch] / 100.0f * a, drive = 1.0f + cr * 14.0f, cl = v[clip] / 100.0f * a, push = 1.0f + cl * 2.2f, fold = 1.0f / std::sqrt (drive);
        os.process (l, r, n, [=] (float x, int)
        {
            if (cr > 0.001f) x = lerp (x, std::tanh (x * drive) * fold, std::min (1.0f, cr * 1.6f));
            if (cl > 0.001f) { const float y = x * push; const float ay = std::abs (y); x = (ay < 0.7f ? y : std::copysign (0.7f + 0.25f * std::tanh ((ay - 0.7f) * 4.0f), y)); }
            return x;
        });
    }

private:
    Oversampled os;
    TransientShaper shaper;
    Envelope gate, gateLong, kick, snapF, snapS;
    Compressor comp;
    Filter kickLp, kickLp2, hi[2], roomHp[2];
    Delay comb[2][4];
    float combZ[2][4] {}, boomEnv = 0.0f;
    double phase = 0.0;
    bool armed = true;
    int rising = 0;
};
} // namespace msg::fx
