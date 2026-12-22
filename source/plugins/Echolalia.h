#pragma once
#include "fx/More.h"

namespace msg::fx
{
// Remembers your last few words and says parts of them again, in time and in tune.
class Echolalia : public Engine
{
public:
    enum { amount, when, step, cut, tune, key, scale, fade, back, room };
    static const Info& info()
    {
        static const Info i {
            "Echolalia", "It catches your last words and says them back in new ways. The same sound again and again, because it feels good to say.",
            {
                { "amount", "How much", "How loud the repeats are.", 0, 100, 75, "%" },
                choice ("when", "It answers", "After you stop is a friendly answer. All the time is a cloud of words.", { "After I stop", "All the time" }, 0),
                choice ("step", "Timing", "How often it says something.", { "1/2", "1/4", "1/8", "1/8 triplet", "1/16" }, 2),
                choice ("cut", "Piece", "How much of a word it says.", { "Whole word", "Half a word", "The first bit" }, 1),
                choice ("tune", "Melody", "What happens to the notes.", { "The same note", "Jumps in key", "Climbs up", "Falls down" }, 1),
                choice ("key", "Key", "The key of your song.", keyNames(), 0),
                choice ("scale", "Scale", "Major is happy, minor is sad.", scaleNames(), 1),
                { "fade", "Slowly forgets", "Each repeat gets quieter. At zero it never stops by itself.", 0, 100, 35 },
                { "back", "Backwards", "How often a word comes out the wrong way round.", 0, 100, 10 },
                { "room", "Room", "Puts the repeats in a space.", 0, 100, 25 },
            },
            {
                { "Say It Again", "Answers you in the gaps.", {} },
                { "Broken Record", "The first bit, over and over.", { { "cut", 2 }, { "step", 4 }, { "tune", 0 }, { "fade", 20 }, { "room", 5 } } },
                { "Happy Climb", "Your words walk up the stairs.", { { "tune", 2 }, { "scale", 0 }, { "fade", 25 }, { "step", 3 } } },
                { "Word Cloud", "All your words at once.", { { "when", 1 }, { "cut", 0 }, { "step", 2 }, { "room", 70 }, { "back", 35 }, { "amount", 60 } } },
                { "Falling Asleep", "Down and away.", { { "tune", 3 }, { "cut", 0 }, { "step", 1 }, { "fade", 45 }, { "room", 80 } } },
                { "Hyper Chop", "Fast chops under your voice.", { { "when", 1 }, { "cut", 2 }, { "step", 4 }, { "tune", 1 }, { "room", 10 } } },
            } };
        return i;
    }
    void prepare (double rate) override { mem.prepare ((int) (rate * 14.0)); pitch.prepare (rate); rm.prepare (rate); level.setup (rate, 3.0f, 60.0f); level.reset(); time = 0; count = 0; speaking = false; still = 0; said = 0; last = -1; turn = 0; for (auto& p : play) p = {}; heardNote = 60; notes = 0; }
    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        static const double grids[] = { 2, 1, 0.5, 1.0 / 3.0, 0.25 }; const double grid = grids[(size_t) v[step]]; const float a = v[amount] / 100.0f, w = v[room] / 100.0f, dt = 1.0f / (float) sr, edge = (float) sr * 0.006f; const bool always = v[when] > 0.5f;
        for (int i = 0; i < n; ++i)
        {
            const float x = 0.5f * (l[i] + r[i]), loud = level.process (std::abs (x)); mem.push (x); ++time;
            if (pitch.push (x) && pitch.voiced && pitch.since > 2 && speaking) { heardNote = notes == 0 ? pitch.note() : lerp (heardNote, pitch.note(), 0.25f); ++notes; }
            // A word starts when it gets loud, and ends when it gets quiet or dips a lot.
            peak = std::max (loud, peak * (1.0f - 4.0f * dt)); if (! speaking && loud > 0.02f && loud > 0.4f * peak) { speaking = true; from = time; notes = 0; } else if (speaking && (loud < 0.012f || loud < 0.22f * peak || time - from > (juce::int64) (sr * 1.6))) { speaking = false; if (time - from > (juce::int64) (sr * 0.06)) { auto& q = words[(size_t) (count % kWords)]; q = { from - (juce::int64) (sr * 0.008), (int) (time - from), notes > 0 ? heardNote : 0.0f }; ++count; } }
            still = loud < 0.012f ? still + dt : 0.0f; if (still <= 0) said = 0;
            const double b = t.ppq + t.beatsPerSample * i; const auto k = floorTo (b / grid); if (k != last) { last = k; if (count > 0 && (always || (still > 0.09f && ! speaking))) say (v, k, grid / t.beatsPerSample); }
            float y[2] {};
            for (auto& p : play) if (p.left > 0)
            {
                const double ago = (double) time - p.at; if (ago < 4 || ago > sr * 13.5) { p.left = 0; continue; } const float g = p.gain * std::min (1.0f, std::min ((float) p.left / edge, (float) (p.length - p.left) / edge)), s = mem.read ((float) ago) * g; y[0] += s * p.pan[0]; y[1] += s * p.pan[1]; p.at += p.rate; --p.left;
            }
            float ra, rb; rm.process (y[0] * w, y[1] * w, 2.2f, 0.7f, 0.55f, ra, rb); l[i] = softCeiling (l[i] + a * (y[0] + 1.4f * ra)); r[i] = softCeiling (r[i] + a * (y[1] + 1.4f * rb));
        }
    }
    int known() const { return count; }
private:
    static constexpr int kWords = 6; struct Word { juce::int64 at = 0; int length = 0; float note = 0; }; struct Player { double at = 0, rate = 1; int left = 0, length = 0; float gain = 0, pan[2] { 1, 1 }; };
    void say (const float* v, juce::int64 k, double gap)
    {
        const auto s = (juce::uint32) (k & 0xffffff); const float forget = std::pow (1.0f - 0.45f * v[fade] / 100.0f, (float) said); const bool always = v[when] > 0.5f; if (! always && forget < 0.03f) return;
        const int have = std::min (count, always ? 4 : 3), pick = (int) (dice (s, 3) * dice (s, 4) * (float) have * 0.999f); const auto& w = words[(size_t) ((count - 1 - pick) % kWords)]; if (time - w.at > (juce::int64) (sr * 11)) return;
        const int piece = std::max ((int) (sr * 0.05), v[cut] < 0.5f ? w.length : v[cut] < 1.5f ? w.length / 2 : std::min (w.length, (int) (sr * 0.11))), kind = (int) v[tune]; static const int jumps[] = { 0, 2, 4, 0, -3, 7, 2, -1 }; const int move = kind == 0 ? 0 : kind == 1 ? jumps[(int) (dice (s, 5) * 7.99f)] : kind == 2 ? turn : -turn; turn = (turn + 1) % 8;
        float shift = 0; if (w.note > 0 && kind > 0) { const bool minor = v[scale] > 0.5f; const int root = (int) v[key] + 24, d = nearestDegree (root, minor, w.note) + move; shift = (float) (root + scaleStep (minor, d)) - w.note; } else if (kind > 0) shift = (float) move;
        const double rate = std::exp2 (juce::jlimit (-14.0f, 14.0f, shift) / 12.0f); const bool turned = dice (s, 6) < v[back] / 100.0f; auto* p = &play[0]; for (auto& q : play) if (q.left < p->left) p = &q;
        const int len = (int) std::min (piece / rate, gap * (v[cut] < 0.5f ? 1.9 : 0.96)); p->length = p->left = std::max (32, len); p->rate = turned ? -rate : rate; p->at = (double) w.at + (turned ? piece : 0); const double end = p->at + p->rate * p->length; if (! turned && end > (double) (time + p->length) - 8) p->at -= end - (double) (time + p->length) + 8;
        const float side = dice (s, 8) * 1.4f - 0.7f; p->pan[0] = std::min (1.0f, 1.0f - side); p->pan[1] = std::min (1.0f, 1.0f + side); p->gain = always ? 0.8f : forget; ++said;
    }
    Delay mem; VoicePitch pitch; Room rm; Envelope level; std::array<Word, kWords> words; std::array<Player, 4> play; juce::int64 time = 0, from = 0, last = -1; int count = 0, said = 0, turn = 0, notes = 0; bool speaking = false; float still = 0, peak = 0, heardNote = 60;
};
} // namespace msg::fx
