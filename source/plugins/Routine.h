#pragma once
#include "fx/Squash.h"

namespace msg::fx
{
// Holds a whole mix together, like the compressor in the middle of a big studio desk. It can learn how it moved in one bar and do the same in every bar.
class Routine : public Squeezer
{
public:
    enum { amount, rules, attack, release, bottom, same, match };
    static constexpr int kSlots = 128;
    static const Info& info()
    {
        static const Info i {
            "Routine", "Glues all your sounds together. Turn up Same every bar and it learns its movement, then does it the same way every time.",
            {
                { "amount", "Glue", "How much it holds. Two or three dB of movement is plenty for a whole song.", 0, 100, 40, "%" },
                choice ("rules", "Rules", "Gentle bends the rules. Strict does not.", { "Gentle 2:1", "Normal 4:1", "Strict 10:1" }, 1),
                { "attack", "Starts after", "Longer lets the drums punch through.", 0.1f, 30, 10, "ms" },
                { "release", "Lets go after", "Shorter pumps. Longer is smooth.", 50, 1200, 180, "ms" },
                { "bottom", "Ignore bass", "Stops the kick from pushing everything down.", 0, 100, 30 },
                { "same", "Same every bar", "It moves in the same way in every bar, even when the music changes.", 0, 100, 40 },
                onOff ("match", "Same loudness", "Keeps it as loud as before, so you can hear the real difference.", true),
            },
            {
                { "Whole Song Glue", "Everything feels like one song.", {} },
                { "Same Time Every Day", "The same pump in every bar.", { { "same", 100 }, { "amount", 60 }, { "release", 120 }, { "bottom", 0 } } },
                { "Drum Family", "All the drums hit together.", { { "amount", 60 }, { "attack", 30 }, { "release", 90 }, { "bottom", 10 } } },
                { "Very Strict", "Loud and flat.", { { "rules", 2 }, { "amount", 75 }, { "attack", 1 }, { "release", 100 } } },
                { "Rave Schedule", "Pumps with the kick.", { { "amount", 80 }, { "attack", 3 }, { "release", 230 }, { "bottom", 0 }, { "same", 80 } } },
                { "Soft Plan", "Only a little help.", { { "rules", 0 }, { "amount", 30 }, { "release", 500 }, { "same", 0 } } },
            }, { "Controls" }, false, 1, 190 };
        return i;
    }
    static float line (const float* v) { return -4.0f - 0.27f * v[amount]; }
    static float slope (const float* v) { static const float ratio[] = { 2, 4, 10 }; return slopeOf (ratio[(size_t) juce::jlimit (0, 2, (int) v[rules])]) * std::min (1.0f, v[amount] / 8.0f); }
    float shape (float db, const std::vector<float>& v) const override { return db - squash (db, line (v.data()), slope (v.data()), 6.0f); }
    void prepare (double rate) override { fair.prepare (rate); story.prepare (rate); gr = 0; for (auto& f : side) f.reset(); learned.fill (0); known.fill (false); slot = -1; trust = 0; sum = 0; count = 0; key.setup (rate, 1.0f, 25.0f); key.reset(); }
    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        const float at = line (v), sl = slope (v), up = glideFor (sr, v[attack]), down = glideFor (sr, v[release] * 0.6), s = v[same] / 100.0f; for (auto& f : side) f.set (sr, 20.0f * std::pow (15.0f, v[bottom] / 100.0f));
        const double place = wrap1 (t.ppq / 4.0) * kSlots; const int k = std::min (kSlots - 1, (int) place);
        if (k != slot) { if (slot >= 0 && count > 0) { const float a = sum / (float) count; auto& q = learned[(size_t) slot]; q = known[(size_t) slot] ? lerp (q, a, 0.35f) : a; known[(size_t) slot] = true; } slot = k; sum = 0; count = 0; }
        const auto q = (size_t) ((k + 1) % kSlots); const bool sure = known[(size_t) k] && known[q]; const float f = (float) (place - k), pattern = lerp (learned[(size_t) k], learned[q], f), per = (float) (t.beatsPerSample * kSlots / 4.0), climb = sure ? (learned[q] - learned[(size_t) k]) * per : 0.0f; trust += ((sure ? s : 0.0f) - trust) * 0.05f;
        for (int i = 0; i < n; ++i)
        {
            const float x[2] = { l[i], r[i] }; const float db = gainToDb (key.process (loudest (side[0].highpass (x[0]), side[1].highpass (x[1]))) + 1.0e-6f), want = squash (db, at, sl, 6.0f); gr += (want - gr) * (want > gr ? up : down); sum += gr; ++count;
            const float d = lerp (gr, pattern + climb * (float) i, trust), g = dbToGain (-d); const float m = fair.process (0.5f * (x[0] * x[0] + x[1] * x[1]), 0.5f * g * g * (x[0] * x[0] + x[1] * x[1]), v[match] > 0.5f); l[i] = softCeiling (x[0] * g * m); r[i] = softCeiling (x[1] * g * m); story.push (loudest (x[0], x[1]), loudest (l[i], r[i]), d);
        }
    }
private:
    Filter side[2]; Envelope key; std::array<float, kSlots> learned {}; std::array<bool, kSlots> known {}; int slot = -1, count = 0; float gr = 0, sum = 0, trust = 0;
};
} // namespace msg::fx
