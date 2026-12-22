#pragma once
#include "fx/Parts.h"

namespace msg::fx
{
// A vocoder that brings its own chords. Whatever goes in makes the chords talk.
class RobotChoir : public Engine
{
public:
    enum { amount, key, scale, chords, change, sound, size, octave, words, wide, hold };
    static constexpr int kBands = 20, kNotes = 5;

    static const Info& info()
    {
        static const Info i {
            "Robot Choir", "Makes a choir of robots sing chords with your words. You only need to talk. Works on drums too.",
            {
                { "amount", "Robot", "How much robot you hear instead of the real sound.", 0, 100, 100, "%" },
                choice ("key", "Key", "The key of your song.", keyNames(), 9),
                choice ("scale", "Scale", "Minor sounds darker, major sounds happier.", scaleNames(), 1),
                choice ("chords", "Chords", "What the robots sing.", { "Stay on one", "Sad loop", "Happy loop", "Hyperpop", "Two dark chords", "Rave", "Follow my voice" }, 3),
                choice ("change", "Change every", "How long each chord lasts.", { "1/2 bar", "1 bar", "2 bars" }, 1),
                choice ("sound", "Robot voice", "The sound that gets shaped by your words.", { "Bright saws", "Hollow squares", "Organ", "Noisy crowd" }, 0),
                { "size", "Robot size", "Left is big and deep, right is small and squeaky.", -100, 100, 0 },
                choice ("octave", "Octave", "Moves the chords up or down.", { "Low", "Normal", "High" }, 1),
                { "words", "Clear words", "Lets S and T sounds through, so people understand you.", 0, 100, 55 },
                { "wide", "Wide", "Spreads the chord left and right.", 0, 100, 70 },
                onOff ("hold", "Hold", "Freezes the mouth shape. Turn it on in the middle of a word and it becomes a pad."),
            },
            {
                { "Robot Pop", "Bright chords that say your words.", {} },
                { "Sad Android", "Slow minor chords.", { { "chords", 1 }, { "change", 2 }, { "sound", 2 }, { "wide", 90 } } },
                { "Tiny Robots", "Small and squeaky.", { { "octave", 2 }, { "size", 60 }, { "chords", 2 } } },
                { "Deep Machine", "One low voice from a factory.", { { "octave", 0 }, { "size", -45 }, { "chords", 4 }, { "sound", 1 } } },
                { "Follow Me", "Sings your own note as a chord.", { { "chords", 6 }, { "words", 65 } } },
                { "Rave Vocoder", "Off you go.", { { "chords", 5 }, { "change", 0 }, { "words", 40 } } },
                { "Behind The Voice", "Robots under your real voice.", { { "amount", 45 }, { "words", 20 }, { "wide", 100 } } },
            }, { "Controls" }, false, 2 };
        return i;
    }

    void prepare (double rate) override
    {
        for (int b = 0; b < kBands; ++b)
        {
            for (auto* f : { &m1[b], &m2[b] }) f->reset();
            for (int c = 0; c < 2; ++c) { c1[c][b].reset(); c2[c][b].reset(); }
            env[b].setup (rate, 3.0f, 32.0f); env[b].reset(); kept[b] = 0.0f;
        }
        for (int k = 0; k < kNotes; ++k) { phase[k] = 0.31f; phase2[k] = 0.77f; note[k] = 57.0f; }
        ess.reset(); gain = level = 0.0f;
        in.setup (rate, 20.0f, 150.0f); out.setup (rate, 20.0f, 150.0f); in.reset(); out.reset(); noise = {}; follow.prepare (rate); heard = 57.0f; lastSize = -999.0f;
    }

    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        static const int loops[6][4] = { { 0, 0, 0, 0 }, { 0, 5, 2, 6 }, { 0, 4, 5, 3 }, { 3, 4, 2, 5 }, { 0, 5, 0, 5 }, { 0, 0, 5, 6 } };
        static const double len[] = { 2.0, 4.0, 8.0 };
        const bool minor = v[scale] > 0.5f; const int mode = (int) v[chords], home = (int) v[key];
        int deg = 0;
        if (mode == 6) deg = nearestDegree (home, minor, heard) % 7;
        else deg = loops[mode][(int) std::floor (t.ppq / len[(int) v[change]] + 1.0e-6) & 3];
        deg = ((deg % 7) + 7) % 7;
        const float base = 36.0f + 12.0f * v[octave] + (float) home - (home > 6 ? 12.0f : 0.0f);
        for (int k = 0; k < kNotes; ++k)
        {
            static const int add[kNotes] = { 0, 2, 4, 7, 0 };
            float want = base + (float) scaleStep (minor, deg + add[k]) - (k == 4 ? 12.0f : 0.0f);
            while (k < 4 && want > base + 16.0f) want -= 12.0f;
            note[k] += (want - note[k]) * 0.2f;
        }
        const float top = (float) std::min (9000.0, sr * 0.42), shape = std::exp2 (v[size] / 100.0f * 0.7f);
        if (std::abs (lastSize - v[size]) > 0.01f)
        {
            lastSize = v[size];
            for (int b = 0; b < kBands; ++b)
            {
                const float hz = 110.0f * std::pow (top / 110.0f, (float) b / (float) (kBands - 1));
                m1[b].set (sr, hz, 5.5f); m2[b].set (sr, hz, 5.5f);
                for (int c = 0; c < 2; ++c) { c1[c][b].set (sr, std::min (hz * shape, top * 1.1f), 5.5f); c2[c][b].set (sr, std::min (hz * shape, top * 1.1f), 5.5f); }
            }
        }
        ess.set (sr, 5200.0f);
        const int kind = (int) v[sound]; const float spread = v[wide] / 100.0f; const bool freeze = v[hold] > 0.5f;
        float inc[kNotes]; for (int k = 0; k < kNotes; ++k) inc[k] = std::min (0.4f, noteToHz (note[k]) / (float) sr);
        for (int i = 0; i < n; ++i)
        {
            const float x = 0.5f * (l[i] + r[i]);
            if (follow.push (x) && follow.voiced && follow.since > 2) heard = follow.note();
            float car[2] {};
            for (int k = 0; k < kNotes; ++k)
            {
                phase[k] = wrapF (phase[k] + inc[k] * 1.0025f); phase2[k] = wrapF (phase2[k] + inc[k] * 0.9975f);
                float a, b;
                if (kind == 1) { a = pulseWave (phase[k], 0.5f, inc[k]); b = pulseWave (phase2[k], 0.42f, inc[k]); }
                else if (kind == 2) { a = std::sin (kTau * phase[k]) + 0.7f * std::sin (kTau * 2.0f * phase[k]) + 0.5f * std::sin (kTau * 3.0f * phase[k]) + 0.4f * std::sin (kTau * 6.0f * phase[k]) + 0.3f * std::sin (kTau * 8.0f * phase[k]); b = a; }
                else { a = sawWave (phase[k], inc[k]); b = sawWave (phase2[k], inc[k]); }
                if (k == 4) { a *= 0.5f; b *= 0.5f; }      // the low note stays out of the way of the chord
                const float p = (k == 0 || k == 4 ? 0.0f : k == 1 ? -0.8f : k == 2 ? 0.8f : 0.4f) * spread;
                car[0] += lerp (0.5f * (a + b), a, spread) * std::min (1.0f, 1.0f - p) * 0.3f; car[1] += lerp (0.5f * (a + b), b, spread) * std::min (1.0f, 1.0f + p) * 0.3f;
            }
            const float hiss = noise.next(), crowd = kind == 3 ? 0.55f : 0.05f;
            car[0] += hiss * crowd; car[1] += (spread > 0.01f ? lerp (hiss, noise.next(), spread) : hiss) * crowd;
            float y[2] {};
            for (int b = 0; b < kBands; ++b)
            {
                const float e = env[b].process (std::abs (m2[b].bandpass (m1[b].bandpass (x))));
                if (! freeze) kept[b] = e;
                for (int c = 0; c < 2; ++c) y[c] += c2[c][b].bandpass (c1[c][b].bandpass (car[c])) * kept[b];
            }
            const float a = in.process (x * x), o = out.process (0.5f * (y[0] * y[0] + y[1] * y[1]));
            // About as loud as what goes in. While frozen, it keeps the level it had.
            if (! freeze) level = juce::jlimit (0.0f, 80.0f, std::sqrt ((a + 1.0e-10f) / (o + 1.0e-9f)));
            gain += (level - gain) * 0.004f;
            const float s = ess.highpass (x) * v[words] / 100.0f * (freeze ? 0.0f : 1.3f);
            l[i] = softCeiling (y[0] * gain + s); r[i] = softCeiling (y[1] * gain + s);
        }
    }

private:
    Filter m1[kBands], m2[kBands], c1[2][kBands], c2[2][kBands], ess;
    Envelope env[kBands], in, out;
    VoicePitch follow; Noise noise;
    float kept[kBands] {}, phase[kNotes] {}, phase2[kNotes] {}, note[kNotes] {}, gain = 0.0f, level = 0.0f, heard = 57.0f, lastSize = -999.0f;
};
} // namespace msg::fx
