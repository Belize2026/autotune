#pragma once
#include "fx/More.h"

namespace msg::fx
{
// Makes a voice jump and flip between notes, on purpose.
class VoiceCrack : public Engine
{
public:
    enum { chance, kind, far, length, slide, speed, sense, tidy, crunch, twin };

    static const Info& info()
    {
        static const Info i {
            "Voice Crack", "The jumpy flips you hear in hyperpop. Your voice leaps to another note at the start of a word, in the middle or in a fast trill.",
            {
                { "chance", "How often", "How many of your words crack.", 0, 100, 70, "%" },
                choice ("kind", "Crack", "The kind of jump.", { "Flip in", "Yodel", "Fall down", "Trill", "Up the stairs", "Surprise" }, 0),
                { "far", "How far", "How many notes it jumps.", -24, 24, 12, "st" },
                { "length", "Length", "How long the crack lasts.", 20, 500, 110, "ms" },
                { "slide", "Slide", "Left snaps like a robot. Right slides like a real voice.", 0, 100, 8 },
                choice ("speed", "Trill speed", "For Trill and Up the stairs, in time with your song.", { "1/8", "1/16", "1/16 triplet", "1/32" }, 1),
                { "sense", "Listen harder", "Turn up if it misses words.", 0, 100, 60 },
                { "tidy", "Wait between", "The shortest time between two cracks.", 60, 1000, 160, "ms" },
                { "crunch", "Crunch", "Breaks up the sound while it cracks.", 0, 100, 0 },
                { "twin", "Keep me too", "Your normal voice stays under the crack.", 0, 100, 0 },
            },
            {
                { "Hyper Flip", "Every word starts high and snaps down.", {} },
                { "Emo Yodel", "Breaks in the middle of the word.", { { "kind", 1 }, { "far", 7 }, { "length", 140 }, { "slide", 45 }, { "chance", 85 } } },
                { "Glitch Trill", "Fast like a game.", { { "kind", 3 }, { "far", 12 }, { "speed", 1 }, { "length", 420 }, { "slide", 0 }, { "chance", 80 } } },
                { "Climbing", "Up the stairs in time.", { { "kind", 4 }, { "far", 12 }, { "length", 500 }, { "chance", 100 } } },
                { "Dive", "Falls into the word from far above.", { { "kind", 2 }, { "far", 19 }, { "length", 220 }, { "slide", 30 }, { "chance", 100 } } },
                { "Broken Robot", "You never know.", { { "kind", 5 }, { "chance", 100 }, { "crunch", 55 }, { "length", 170 }, { "slide", 0 } } },
            }, { "Controls" }, false, 1 };
        return i;
    }
    void prepare (double rate) override { for (auto& s : shift) s.prepare (rate, 42.0f); finder.prepare (rate); loud.setup (rate, 2.0f, 60.0f); loud.reset(); since = wait = 1.0e9f; count = 0; now = 0; on = false; low = true; wet = 0; hold[0] = hold[1] = 0; step = 0; pick = 0; }

    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        const float dt = 1000.0f / (float) sr, sl = v[slide] / 100.0f, go = glideFor (sr, 0.4 + 90.0 * sl * sl), cr = v[crunch] / 100.0f, keep = std::min (1.0f, 44100.0f * std::pow (0.09f, cr) / (float) sr), under = v[twin] / 100.0f; static const double sp[] = { 0.5, 0.25, 1.0 / 6.0, 0.125 }; const double gap = sp[(int) v[speed]];
        for (int i = 0; i < n; ++i)
        {
            const float x = 0.5f * (l[i] + r[i]), e = loud.process (std::abs (x)); since += dt; wait += dt;
            // A new word: a sudden sound, or sound after silence.
            bool word = finder.process (x, v[sense] / 100.0f, 60.0f); if (low && e > 0.02f) { word = true; low = false; } if (e < 0.008f) low = true;
            if (word && wait >= v[tidy]) { wait = 0; ++count; pick = (int) v[kind]; if (pick == 5) pick = (int) (dice (count, 7) * 5.0f); on = dice (count, 1) * 100.0f < v[chance]; since = 0; lucky = dice (count, 2); }
            float want = 0; const float len = v[length], far_ = (int) v[kind] == 5 ? std::round (v[far]) * (lucky < 0.3f ? -0.5f : lucky < 0.6f ? 0.583f : 1.0f) : std::round (v[far]);
            if (on)
            {
                const double beat = t.ppq + t.beatsPerSample * i; const int k = modTo (floorTo (beat / gap), 64);
                switch (pick) { case 0: want = since < len ? far_ : 0; break; case 1: want = since > 90.0f && since < 90.0f + len ? far_ : 0; break; case 2: want = since < len ? far_ * (1.0f - since / len) : 0; break; case 3: want = since < len && (k & 1) ? far_ : 0; break; default: { static const int st[] = { 0, 4, 7, 12 }; want = since < len ? (float) st[k & 3] * far_ / 12.0f : 0; } }
                if (since > len + 120.0f) on = false;
            }
            if (pick == 2 && since < 1.0f && on) now = want;
            now += (want - now) * go;
            const bool active = std::abs (now) > 0.02f; wet += ((active ? 1.0f : 0.0f) - wet) * 0.02f; const float ratio = std::exp2 (now / 12.0f);
            float o[2]; float* c[2] = { l, r }; step += keep; const bool tick = step >= 1.0f; if (tick) step -= 1.0f;
            for (int q = 0; q < 2; ++q) { const float y = shift[q].process (c[q][i], ratio); if (tick) hold[q] = std::round (y * 24.0f) / 24.0f; o[q] = lerp (y, hold[q], cr * wet) + c[q][i] * under * wet * 0.7f; c[q][i] = lerp (c[q][i], o[q], wet); }
        }
    }
private:
    QuickShifter shift[2]; HitFinder finder; Envelope loud; float since = 0, wait = 0, now = 0, wet = 0, hold[2] {}, step = 0, lucky = 0; juce::uint32 count = 0; bool on = false, low = true; int pick = 0;
};
} // namespace msg::fx
