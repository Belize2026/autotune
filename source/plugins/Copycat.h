#pragma once
#include "fx/Puller.h"

namespace msg::fx
{
// Listens to the track it is on and pulls a string in the same way.
class Copycat : public Puller
{
public:
    enum { pull, string, listen, sense, up, down, upside, here };
    static const Info& info()
    {
        static const Info i {
            "Copycat", "It copies your sound. When you get louder, higher or brighter, a knob in another MSG plugin moves too.",
            {
                { "pull", "Pull", "How far the string moves.", 0, 100, 100, "%" },
                choice ("string", "String", "The colour you pick on the other plugin.", stringNames(), 1),
                choice ("listen", "It copies", "What it listens to.", { "How loud", "How high the note is", "How bright", "Every hit" }, 0),
                { "sense", "Ears", "Turn up if your sound is quiet.", 0, 100, 50 },
                { "up", "Goes up in", "How fast the string follows you up.", 1, 1000, 12, "ms" },
                { "down", "Comes down in", "How slowly it falls back.", 10, 4000, 220, "ms" },
                onOff ("upside", "Opposite", "Goes down when your sound goes up."),
                hereParam(),
            },
            {
                { "Loud Is More", "The knob follows your volume.", {} },
                { "Follow My Tune", "High notes pull more.", { { "listen", 1 }, { "up", 30 }, { "down", 60 }, { "here", 2 } } },
                { "Drum Puppet", "Each hit pulls the string.", { { "listen", 3 }, { "up", 1 }, { "down", 300 }, { "here", 2 } } },
                { "Hide When I Sing", "Turns something down while you sing.", { { "upside", 1 }, { "down", 500 }, { "here", 1 } } },
                { "S Detector", "Bright sounds pull it.", { { "listen", 2 }, { "up", 3 }, { "down", 90 }, { "here", 3 } } },
                { "Slow Breath", "Follows the shape of the whole line.", { { "up", 500 }, { "down", 2000 }, { "here", 2 } } },
            }, { "Controls" }, false, 0, 190 };
        return i;
    }
    bool belongsToSong (const juce::String& id) const override { return id == "string"; }
    bool taken() const override { return grip.taken; }
    void prepare (double rate) override { Puller::prepare (rate); env.setup (rate, 1.0f, 60.0f); env.reset(); high.setup (rate, 2.0f, 30.0f); high.reset(); hp.set (rate, 3500.0f); hp.reset(); pitch.prepare (rate); hits.prepare (rate); y = 0; hit = 0; }
    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        const int kind = (int) v[listen]; const float s = v[sense] / 100.0f, p = v[pull] / 100.0f, rise = glideFor (sr, v[up] * 0.4f), fall = glideFor (sr, v[down] * 0.4f); float a = 0, b = 0;
        for (int i = 0; i < n; ++i)
        {
            const float m = 0.5f * (l[i] + r[i]); a = env.process (std::abs (m)); b = high.process (std::abs (hp.highpass (m))); if (kind == 1) pitch.push (m); if (hits.process (m, 0.2f + 0.7f * s)) hit = (int) (sr * 0.02 + sr * v[up] * 0.001); float to = 0; const float gate = clamp01 ((gainToDb (a + 1.0e-6f) + 66.0f + 20.0f * (s - 0.5f)) / 8.0f);
            if (kind == 0) to = clamp01 ((gainToDb (a + 1.0e-6f) + 34.0f + 40.0f * s - 20.0f) / 32.0f); else if (kind == 1) to = pitch.voiced ? clamp01 ((pitch.note() - 45.0f) / 32.0f) : y; else if (kind == 2) to = gate * clamp01 (b / (a + 1.0e-5f) * (0.7f + 1.6f * s)); else { to = hit > 0 ? 1.0f : 0.0f; if (hit > 0) --hit; }
            y += (to - y) * (to > y ? rise : fall);
        }
        const float out = v[upside] > 0.5f ? 1.0f - y : y; auto& m = grip.mine; m.kind = strings::live; m.pull = p; colour = (int) v[string]; grip.pull ((int) v[string], 2); grip.say (out, t.ppq, t.playing); moveHere (l, r, n, (int) v[here], out * p, p);
    }
    std::unique_ptr<juce::Component> createExtra (FxProcessor&) override { return std::make_unique<StringView> (*this); }
private:
    Envelope env, high; Filter hp; VoicePitch pitch; HitFinder hits; float y = 0; int hit = 0; strings::Grip grip;
};
} // namespace msg::fx
