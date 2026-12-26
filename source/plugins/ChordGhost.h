#pragma once
#include "fx/Tools.h"

namespace msg::fx
{
// Tuned strings that ring along with whatever goes in. Turns drums and talking into chords.
class ChordGhost : public Engine
{
public:
    enum { amount, key, chord, moves, ring, bright, octave, spread, soft };
    static constexpr int kStrings = 10;

    static const Info& info()
    {
        static const Info i {
            "Chord Ghost", "Ghostly strings that ring in your key. Put it on drums, noise or talking and it starts to play chords.",
            {
                { "amount", "Ghost", "How loud the ringing chord is.", 0, 100, 60, "%" },
                choice ("key", "Key", "The key of your song.", keyNames(), 9),
                choice ("chord", "Chord", "Which chord rings.", { "Minor", "Major", "Dreamy (major 7)", "Sad (minor 9)", "Open (sus 2)", "Power (fifths)", "One note" }, 0),
                choice ("moves", "Chord moves", "Changes chord every bar by itself. Stay keeps one chord.",
                        { "Stay", "Pop (1 5 6 4)", "Sad (6 4 1 5)", "Hyperpop (4 5 6 1)", "Dark (1 6 7 1)" }, 0),
                { "ring", "Ring", "How long the strings ring.", 50, 8000, 1200, "ms" },
                { "bright", "Bright", "Low is soft like a harp, high is metal.", 0, 100, 55 },
                choice ("octave", "Octave", "How high the strings are.", { "Very low", "Low", "Middle", "High" }, 1),
                { "spread", "Spread", "Places the strings from left to right.", 0, 100, 80 },
                { "soft", "Soft start", "Blurs the hits, so it sounds like a pad.", 0, 100, 0 },
            },
            {
                { "Haunted Drums", "Put it on a drum loop.", {} },
                { "Talking Harp", "Speak and hear strings.", { { "ring", 2500 }, { "bright", 40 }, { "chord", 2 }, { "octave", 2 } } },
                { "Hyperpop Metal", "Short, bright and robotic.", { { "ring", 250 }, { "bright", 95 }, { "octave", 2 }, { "amount", 80 }, { "chord", 5 }, { "output", -3 } } },
                { "Noise to Pad", "Turns hiss or rain into a chord.", { { "soft", 85 }, { "ring", 6000 }, { "chord", 3 }, { "bright", 35 }, { "amount", 85 } } },
                { "Song Writer", "Moves through a pop chord pattern.", { { "moves", 1 }, { "chord", 1 }, { "key", 0 }, { "ring", 2000 }, { "output", -1.5f } } },
                { "Sub Ghost", "Low and scary.", { { "octave", 0 }, { "ring", 3000 }, { "bright", 25 }, { "chord", 5 }, { "output", -2 } } },
            }, { "Controls" }, false, 0 };
        return i;
    }

    // The notes of the chord for string k, for a chord built on "degree" of the key.
    static int noteFor (int k, int keyIndex, int kind, int octaveIndex, int shift, bool minorHere)
    {
        static const int sets[7][5] = { { 0, 3, 7, 12, 15 }, { 0, 4, 7, 12, 16 }, { 0, 4, 7, 11, 14 }, { 0, 3, 7, 10, 14 }, { 0, 2, 7, 12, 14 }, { 0, 7, 12, 19, 24 }, { 0, 12, 24, 0, 12 } };
        int s = sets[kind][k % 5];
        // Chords inside a progression become major or minor to fit the key.
        if (shift != 0 && kind < 4)
        {
            if (minorHere && (s % 12) == 4) --s;
            if (minorHere && (s % 12) == 11) --s;
            if (! minorHere && (s % 12) == 3) ++s;
        }
        return 24 + keyIndex + 12 * octaveIndex + shift + s + (k >= 5 ? 12 : 0);
    }

    void prepare (double rate) override
    {
        for (auto& s : str) { s.d.prepare ((int) (rate / 20.0)); s.z = 0.0f; s.len = -1.0f; }
        for (auto& f : hp) f.reset();
        env = 0.0f; softEnv.setup (rate, 1.0f, 200.0f); softEnv.reset();
    }

    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        struct Chord { int shift; bool minor; };
        static const Chord majorMoves[5][4] = { {}, { { 0, false }, { 7, false }, { 9, true }, { 5, false } }, { { 9, true }, { 5, false }, { 0, false }, { 7, false } },
                                                { { 5, false }, { 7, false }, { 9, true }, { 0, false } }, { { 0, false }, { 9, true }, { 10, false }, { 0, false } } };
        static const Chord minorMoves[5][4] = { {}, { { 0, true }, { 7, true }, { 8, false }, { 5, true } }, { { 8, false }, { 5, true }, { 0, true }, { 7, true } },
                                                { { 5, true }, { 7, true }, { 8, false }, { 0, true } }, { { 0, true }, { 8, false }, { 10, false }, { 0, true } } };
        const int kind = (int) v[chord], mv = (int) v[moves], bar = (int) (((juce::int64) std::floor (t.ppq / 4.0)) & 3);
        const Chord now = mv == 0 ? Chord { 0, false } : (kind == 0 || kind == 3 ? minorMoves : majorMoves)[mv][bar];
        const float seconds = v[ring] * 0.001f;
        const float dampHz = 900.0f * std::pow (18.0f, v[bright] / 100.0f), blur = v[soft] / 100.0f;
        for (auto& f : hp) f.set (sr, 70.0f);
        for (int k = 0; k < kStrings; ++k)
        {
            auto& s = str[k];
            const int note = noteFor (k, (int) v[key], kind, (int) v[octave], now.shift, now.minor);
            const float hz = noteToHz ((float) note + (k >= 5 ? 0.04f : -0.02f));
            const float a = std::exp (-kTau * std::min (dampHz, (float) sr * 0.4f) / (float) sr);
            // The damping filter adds a little delay, so take that off to stay in tune.
            const float want = (float) sr / hz - a / (1.0f - a);
            s.len = s.len < 0.0f ? want : s.len + (want - s.len) * 0.05f;
            s.a = a;
            s.fb = std::pow (0.001f, 1.0f / (hz * seconds));
            s.level = std::sqrt (1.0f - s.fb * s.fb) * (k >= 5 ? 0.55f : 0.8f);
            const float p = (0.5f + 0.5f * v[spread] / 100.0f * (((k * 7) % kStrings) / (float) (kStrings - 1) * 2.0f - 1.0f)) * kPi * 0.5f;
            s.l = std::cos (p); s.r = std::sin (p);
        }
        const float amt = v[amount] / 100.0f;
        for (int i = 0; i < n; ++i)
        {
            float x = hp[0].highpass (0.5f * (l[i] + r[i]));
            if (blur > 0.0f)
            {
                // Swap the hits for smooth noise that follows the loudness.
                const float e = softEnv.process (std::abs (x));
                env += (e - env) * (float) (1.0 / (sr * (0.002 + 0.12 * blur)));
                x = lerp (x, noise.next() * env * 0.8f, blur);
            }
            float oL = 0.0f, oR = 0.0f;
            for (auto& s : str)
            {
                const float y = s.d.read (s.len);
                s.z = y + s.a * (s.z - y);
                s.d.push (x + s.z * s.fb);
                oL += y * s.l * s.level; oR += y * s.r * s.level;
            }
            l[i] = l[i] * (1.0f - 0.6f * amt * amt) + softCeiling (oL * 1.1f) * amt;
            r[i] = r[i] * (1.0f - 0.6f * amt * amt) + softCeiling (oR * 1.1f) * amt;
        }
    }

private:
    struct String { Delay d; float z = 0, len = -1, a = 0, fb = 0, level = 0, l = 1, r = 1; };
    String str[kStrings];
    Filter hp[2];
    Envelope softEnv;
    Noise noise;
    float env = 0.0f;
};
} // namespace msg::fx
