#pragma once
#include "fx/Squash.h"

namespace msg::fx
{
// Shapes the first moment of every sound, and what comes after it.
class Startle : public Engine
{
public:
    enum { jump, body, sense, where, length, scare, guard };
    static const Info& info()
    {
        static const Info i {
            "Startle", "Changes how every sound begins. Right makes hits jump out at you. Left makes sudden sounds soft, so nothing makes you jump.",
            {
                { "jump", "Jump", "Right is sharp and sudden. Left is soft and safe.", -100, 100, 55 },
                { "body", "What comes after", "Left makes sounds short. Right makes them ring longer.", -100, 100, 0 },
                { "sense", "How jumpy", "Turn up to react to small sounds too.", 0, 100, 60 },
                choice ("where", "Listen to", "The part of the sound that changes.", { "Everything", "Low sounds", "Middle sounds", "High sounds" }, 0),
                { "length", "Length of the jump", "How long the start lasts.", 3, 80, 18, "ms" },
                { "scare", "Surprise hits", "Some hits jump much more than the others.", 0, 100, 0 },
                onOff ("guard", "Protect my ears", "Soft limit, so a jump never gets too loud.", true),
            },
            {
                { "Snappy Drums", "Every hit jumps.", {} },
                { "Nothing Sudden", "Soft starts. Kind to sensitive ears.", { { "jump", -80 }, { "body", 25 } } },
                { "Jump Scare", "You never know which hit.", { { "scare", 90 }, { "jump", 35 }, { "body", -30 }, { "output", -2.5f } } },
                { "Tight And Dry", "Short and punchy.", { { "jump", 45 }, { "body", -75 } } },
                { "Longer Tails", "Rooms and cymbals ring out.", { { "jump", 0 }, { "body", 75 } } },
                { "Only The Kick", "A bigger kick in a finished loop.", { { "where", 1 }, { "jump", 90 }, { "length", 30 } } },
                { "Plucky Synth", "Turns chords into plucks.", { { "jump", 80 }, { "body", -90 }, { "length", 45 }, { "output", -4.5f } } },
            }, { "Controls" }, false, 1, 190 };
        return i;
    }
    void prepare (double rate) override { story.prepare (rate); for (auto& f : band) f.reset(); a = b = c_ = d_ = 0; g = 0; hits = 0; luck = 0; finder.prepare (rate); }
    void process (float* l, float* r, int n, const float* v, const Transport&) override
    {
        const int w = (int) v[where]; const float s = v[sense] / 100.0f, j = v[jump] / 100.0f, t = v[body] / 100.0f; static const float hz[] = { 1000, 110, 900, 6500 }; for (auto& f : band) f.set (sr, hz[w], w == 2 ? 0.45f : 0.7f);
        const float quick = glideFor (sr, 0.25), slowUp = glideFor (sr, v[length]), fall = glideFor (sr, 40.0), longFall = glideFor (sr, 450.0), glide = glideFor (sr, 0.5);
        for (int i = 0; i < n; ++i)
        {
            const float x[2] = { l[i], r[i] }; float p[2]; for (int c = 0; c < 2; ++c) { band[c].process (x[c]); p[c] = w == 0 ? x[c] : w == 1 ? band[c].low : w == 2 ? band[c].band * band[c].k : band[c].high; }
            const float big = std::max (std::abs (p[0]), std::abs (p[1])); if (finder.process (p[0] + p[1], 0.3f + 0.7f * s, 60.0f)) { ++hits; luck = dice ((juce::uint32) hits, 390) < 0.3f ? 1.0f : 0.0f; }
            // Two followers. While the fast one is ahead, this is the start of a sound. While the long one is ahead, it is the tail.
            a += (big - a) * (big > a ? quick : fall); b += (big - b) * (big > b ? slowUp : fall); c_ += (big - c_) * (big > c_ ? quick : longFall); d_ += (big - d_) * (big > d_ ? quick : fall);
            const float floor_ = 0.02f * std::pow (0.02f, s), start = clamp01 ((gainToDb (a + floor_) - gainToDb (b + floor_)) / 12.0f), tail = clamp01 ((gainToDb (c_ + floor_) - gainToDb (d_ + floor_)) / 14.0f); const float power = j + luck * v[scare] / 100.0f * 1.1f * start;
            const float want = start * (power > 0 ? 15.0f : 20.0f) * power + tail * 14.0f * t; g += (want - g) * glide; const float k = dbToGain (g) - 1.0f; float o[2] = { x[0] + p[0] * k, x[1] + p[1] * k }; if (v[guard] > 0.5f) for (auto& q : o) q = softCeiling (q); l[i] = o[0]; r[i] = o[1]; story.push (top_ (x), top_ (o), -g);
        }
    }
    std::unique_ptr<juce::Component> createExtra (FxProcessor& p) override { return std::make_unique<SqueezeView> (story, p, nullptr); }
    SqueezeStory story;
private:
    static float top_ (const float* x) { return std::max (std::abs (x[0]), std::abs (x[1])); }
    Filter band[2]; HitFinder finder; float a = 0, b = 0, c_ = 0, d_ = 0, g = 0, luck = 0; int hits = 0;
};
} // namespace msg::fx
