#pragma once
#include "fx/Amp.h"
#include "msg/MsgDSP.h"

namespace msg::fx
{
// A guitar amp for guitars, basses, synths and shouting.
class SceneAmp : public Engine
{
public:
    enum { gain, amp, cab, tight, bass, middle, treble, gateAmt, twin, trem, room };

    float louder (const float*) const override { return 2.5f; }
    static const Info& info()
    {
        static const Info i {
            "Scene Amp", "A guitar amp and speaker. Plug in a guitar, or be brave and use it on synths, drums and screams.",
            {
                { "gain", "Gain", "How distorted the amp is.", 0, 100, 55, "%" },
                choice ("amp", "Amp", "The type of amp.", Amp::names(), 2),
                choice ("cab", "Speaker", "The box the sound comes out of.", Amp::cabs(), 2),
                { "tight", "Tight low end", "Turn up for fast riffs. Turn down for a huge slow sound.", 0, 100, 50 },
                { "bass", "Bass", "Low end. The middle is flat.", 0, 100, 50 },
                { "middle", "Middle", "Low is the scooped metal sound. High cuts through.", 0, 100, 50 },
                { "treble", "Treble", "Bite and pick noise.", 0, 100, 55 },
                { "gate", "Noise gate", "Silence between riffs. Turn up if the amp hisses.", 0, 100, 35 },
                { "twin", "Fake double", "Makes one guitar sound like two, left and right.", 0, 100, 0 },
                { "trem", "Shake", "The volume shakes in time with your song.", 0, 100, 0 },
                { "room", "Room", "The space around the amp.", 0, 100, 10 },
            },
            {
                { "Breakdown", "Tight and heavy.", {} },
                { "Clean And Sad", "For soft picking.", { { "amp", 0 }, { "gain", 30 }, { "cab", 1 }, { "room", 45 }, { "gate", 0 }, { "twin", 50 }, { "tight", 20 } } },
                { "Pop Punk", "Crunchy and bright.", { { "amp", 1 }, { "gain", 65 }, { "middle", 65 }, { "treble", 60 }, { "twin", 60 } } },
                { "Fuzz Wall", "Thick and rude.", { { "amp", 3 }, { "gain", 80 }, { "tight", 10 }, { "twin", 80 }, { "room", 25 } } },
                { "Bass Rig", "Big round bass with teeth.", { { "amp", 4 }, { "gain", 50 }, { "tight", 0 }, { "bass", 65 }, { "treble", 40 }, { "output", 2.5f } } },
                { "Synth Killer", "Put a synth lead through this.", { { "amp", 2 }, { "gain", 45 }, { "cab", 1 }, { "gate", 10 }, { "twin", 100 } } },
                { "Tiny Radio", "A small broken speaker.", { { "amp", 5 }, { "cab", 3 }, { "gain", 60 } } },
            } };
        return i;
    }

    void prepare (double rate) override { box.prepare (rate); rm.prepare (rate); env.setup (rate, 0.5f, 60.0f); env.reset(); open = 0.0f; shake = 1.0f; for (auto& d : late) d.prepare ((int) (rate * 0.05)); drift = 0.0f; in.setup (rate, 40.0f, 400.0f); out.setup (rate, 40.0f, 400.0f); in.reset(); out.reset(); level = 1.0f; }
    int latency() const override { return box.latency(); }

    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        const float g = v[gateAmt] / 100.0f, shut = 0.0006f * std::pow (60.0f, g), two = v[twin] / 100.0f, tr = v[trem] / 100.0f; float before[kChunk];
        for (int i = 0; i < n; ++i)
        {
            const float e = env.process (std::max (std::abs (l[i]), std::abs (r[i]))); before[i] = 0.5f * (l[i] * l[i] + r[i] * r[i]);
            const float want = g < 0.005f || e > shut ? 1.0f : 0.0f; open += (want - open) * (want > open ? 0.01f : 0.0006f); l[i] *= open; r[i] *= open;
        }
        box.process (l, r, n, (int) v[amp], v[gain] / 100.0f, v[tight] / 100.0f, v[bass] / 100.0f, v[middle] / 100.0f, v[treble] / 100.0f, (int) v[cab]);
        const float w = v[room] / 100.0f;
        for (int i = 0; i < n; ++i)
        {
            drift = wrapF (drift + 0.37f / (float) sr); late[0].push (0.5f * (l[i] + r[i]));
            // The second guitar is late by an amount that never sits still.
            const float d = late[0].read ((0.017f + 0.0035f * std::sin (kTau * drift)) * (float) sr); float a = lerp (l[i], 0.5f * (l[i] + r[i]) * 1.05f, two), b = lerp (r[i], d * 1.1f, two);
            const float beat = (float) wrap1 ((t.ppq + t.beatsPerSample * i) * 4.0), dip = 1.0f - tr * (0.5f - 0.5f * std::cos (kTau * beat)); shake += (dip - shake) * 0.01f;
            // Loud amps get turned down and quiet ones up, so changing the gain does not change the volume much.
            const float p = in.process (before[i]), q = out.process (0.5f * (a * a + b * b)); level += (juce::jlimit (0.15f, 2.5f, std::sqrt ((p + 1.0e-6f) / (q + 1.0e-6f))) - level) * 0.0004f;
            a *= shake * level * 1.2f; b *= shake * level * 1.2f; float ra, rb; rm.process (a * w, b * w, 1.0f, 0.45f, 0.55f, ra, rb); l[i] = softCeiling (a + ra); r[i] = softCeiling (b + rb);
        }
    }
private:
    Amp box; Room rm; Envelope env, in, out; Delay late[2]; float open = 0.0f, shake = 1.0f, drift = 0.0f, level = 1.0f;
};
} // namespace msg::fx
