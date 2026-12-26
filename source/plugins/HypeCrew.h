#pragma once
#include "fx/More.h"

namespace msg::fx
{
// One voice becomes a crowd that shouts along.
class HypeCrew : public Engine
{
public:
    enum { crew, people, sloppy, sizes, who, shout, low, wide, hall, me };
    static constexpr int kPeople = 14;

    static const Info& info()
    {
        static const Info i {
            "Hype Crew", "You shout once and a whole crew shouts with you. Every person has their own size, timing and place in the room.",
            {
                { "crew", "Crew", "How loud the crew is.", 0, 100, 75, "%" },
                { "people", "People", "How many friends came.", 1, kPeople, 9 },
                { "sloppy", "Messy", "How badly they shout at the same time.", 0, 100, 45 },
                { "sizes", "Different voices", "How different the people are from each other.", 0, 100, 55 },
                { "who", "Who came", "Left is big deep people, right is small high people.", -100, 100, 0 },
                { "shout", "Shout", "How hard they push their voices.", 0, 100, 45 },
                { "low", "Giant", "Adds one huge person an octave lower.", 0, 100, 0 },
                { "wide", "Wide", "How far apart they stand.", 0, 100, 90 },
                { "hall", "Hall", "The place they shout in.", 0, 100, 30 },
                { "me", "Your voice", "How loud you are in the middle.", 0, 100, 80, "%" },
            },
            {
                { "Gang Vocals", "For the shouted part of a scene song.", {} },
                { "Rave Crowd", "Everybody in the warehouse.", { { "people", 14 }, { "sloppy", 80 }, { "hall", 80 }, { "shout", 60 }, { "crew", 55 } } },
                { "Three Best Friends", "Small and tight.", { { "people", 3 }, { "sloppy", 20 }, { "hall", 10 }, { "shout", 20 } } },
                { "Tiny Army", "Little cartoon people.", { { "who", 90 }, { "people", 12 }, { "sizes", 70 } } },
                { "Football Fans", "Big, loud and late.", { { "who", -60 }, { "people", 14 }, { "sloppy", 95 }, { "hall", 60 }, { "low", 35 }, { "shout", 70 }, { "crew", 60 } } },
                { "Boss And Minions", "One giant with small helpers.", { { "low", 90 }, { "who", 70 }, { "people", 7 }, { "hall", 40 }, { "crew", 60 } } },
            }, { "Controls" }, false, 0 };
        return i;
    }

    void prepare (double rate) override
    {
        for (int k = 0; k < kPeople; ++k) { auto& p = crowd[(size_t) k]; p.shift.prepare (rate, 38.0f); p.late.prepare ((int) (rate * 0.2)); p.gain = 0; p.at = -1; p.lp.reset(); p.pan = ((k & 1) ? 1.0f : -1.0f) * (0.25f + 0.75f * dice ((juce::uint32) k, 3)); p.voice = dice ((juce::uint32) k, 1) * 2 - 1; p.time = dice ((juce::uint32) k, 2); p.phase = dice ((juce::uint32) k, 4); }
        giant.prepare (rate, 60.0f); hallRoom.prepare (rate); for (int c = 0; c < 2; ++c) { hp[c].reset(); mid[c].reset(); dc[c].reset(); }
    }
    void process (float* l, float* r, int n, const float* v, const Transport&) override
    {
        const int want = juce::roundToInt (v[people]); const float mess = v[sloppy] / 100.0f, diff = v[sizes] / 100.0f, w = v[wide] / 100.0f, loud = v[crew] / 100.0f, push = v[shout] / 100.0f, drive = 1.0f + push * push * 14.0f, trim = 1.0f / std::pow (drive, 0.62f), mine = v[me] / 100.0f, h = v[hall] / 100.0f, even = 1.5f / std::sqrt ((float) std::max (1, want));
        for (int c = 0; c < 2; ++c) { hp[c].set (sr, 130.0f); mid[c].set (sr, 2300.0f, 0.7f); }
        for (int k = 0; k < kPeople; ++k) { auto& p = crowd[(size_t) k]; p.lp.set (sr, 4200.0f + 5200.0f * dice ((juce::uint32) k, 5)); p.ratio = std::exp2 ((p.voice * diff * 3.2f + v[who] / 100.0f * 5.5f + 0.35f * std::sin (kTau * p.phase)) / 12.0f); p.phase = wrapF (p.phase + (0.13f + 0.3f * p.time) * (float) n / (float) sr); p.want = (float) sr * (0.004f + mess * 0.085f * p.time); if (p.at < 0) p.at = p.want; }
        for (int i = 0; i < n; ++i)
        {
            const float x = 0.5f * (l[i] + r[i]); float a = 0, b = 0;
            for (int k = 0; k < kPeople; ++k)
            {
                auto& p = crowd[(size_t) k]; const float g = k < want ? 1.0f : 0.0f; p.gain += (g - p.gain) * 0.0005f; p.late.push (x); if (p.gain < 0.001f && g < 0.5f) continue;
                p.at += (p.want - p.at) * 0.0003f; const float y = p.lp.lowpass (p.shift.process (p.late.read (std::max (2.0f, p.at)), p.ratio)) * p.gain; a += y * std::min (1.0f, 1.0f - p.pan * w); b += y * std::min (1.0f, 1.0f + p.pan * w);
            }
            const float g = giant.process (x, 0.5f) * v[low] / 100.0f * 1.6f; a = a * even * 0.8f + g; b = b * even * 0.8f + g;
            float q[2] = { a, b }; for (int c = 0; c < 2; ++c) { float y = hp[c].highpass (q[c]); y = mid[c].bell (y, 1.0f + push * 0.9f); q[c] = dc[c].process ((std::tanh (y * drive + 0.12f * push) - std::tanh (0.12f * push)) * trim); }
            float ra, rb; hallRoom.process (q[0] * h, q[1] * h, 1.9f, 0.7f, 0.5f, ra, rb); l[i] = softCeiling (l[i] * mine + (q[0] + ra * 1.5f) * loud); r[i] = softCeiling (r[i] * mine + (q[1] + rb * 1.5f) * loud);
        }
    }
private:
    struct Person { QuickShifter shift; Delay late; Filter lp; float gain = 0, pan = 0, voice = 0, time = 0, phase = 0, ratio = 1, want = 0, at = 400; };
    std::array<Person, kPeople> crowd; QuickShifter giant; Room hallRoom; Filter hp[2], mid[2]; DcBlock dc[2];
};
} // namespace msg::fx
