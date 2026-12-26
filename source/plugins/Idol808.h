#pragma once
#include "fx/Parts.h"

namespace msg::fx
{
// One big 808 that slides, growls and still works on a phone.
class Idol808 : public Engine
{
public:
    enum { length, punch, dirt, type, slide, phone, growl, tune, click, duck, wide, tight };

    static const Info& info()
    {
        static const Info i {
            "808 Idol", "One huge 808 bass you can play in tune. Overlap two notes and it slides between them.",
            {
                { "length", "Length", "How long it rings while you hold the key.", 0, 100, 60, "%" },
                { "punch", "Punch", "The kick drum at the start of each note.", 0, 100, 60 },
                { "dirt", "Dirt", "Distortion. The secret of loud rap and rage 808s.", 0, 100, 35 },
                choice ("type", "Dirt type", "How it breaks.", { "Warm", "Fuzzy", "Folded", "Blown speaker" }, 0),
                { "slide", "Slide time", "How long it takes to slide between overlapping notes.", 1, 500, 90, "ms" },
                { "phone", "Phone sound", "Adds higher notes, so you still hear the bass on a phone.", 0, 100, 30 },
                { "growl", "Growl", "Shakes the bass in time with your song.", 0, 100, 0 },
                { "tune", "Fine tune", "Matches it to a sample that is not quite in tune.", -100, 100, 0, "" },
                { "click", "Click", "A tiny tick at the start, so every note is clear.", 0, 100, 25 },
                { "duck", "Room for kick", "Fades each note in slightly later, to leave room for your own kick.", 0, 100, 0 },
                { "wide", "Wide top", "Spreads only the higher part. The deep part stays in the middle.", 0, 100, 25 },
                { "tight", "Stop fast", "How fast it stops when you let go.", 0, 100, 55 },
            },
            {
                { "Trap King", "Long, round and loud.", { { "output", -4.5f } } },
                { "Rage 808", "Broken in the best way.", { { "dirt", 80 }, { "type", 1 }, { "phone", 60 }, { "length", 50 }, { "punch", 75 }, { "output", -2.5f } } },
                { "Clean Sub", "Only the deep part.", { { "dirt", 0 }, { "phone", 0 }, { "click", 5 }, { "punch", 25 }, { "wide", 0 }, { "output", -1.5f } } },
                { "Slide Queen", "Slow slides for sad songs.", { { "slide", 300 }, { "length", 90 }, { "dirt", 20 }, { "output", -5.5f } } },
                { "Hyperpop Blast", "Folded and shiny.", { { "type", 2 }, { "dirt", 70 }, { "phone", 80 }, { "wide", 70 }, { "length", 35 }, { "output", -4.5f } } },
                { "Blown Speaker", "Like a car that is too loud.", { { "type", 3 }, { "dirt", 85 }, { "length", 45 }, { "growl", 25 } } },
                { "Monster Under The Bed", "Growls along with the beat.", { { "growl", 85 }, { "dirt", 60 }, { "type", 1 }, { "length", 100 }, { "output", -1.5f } } },
            }, { "Controls" }, true, 0 };
        return i;
    }

    void prepare (double rate) override { os.prepare(); for (int c = 0; c < 2; ++c) { dc[c].reset(); top[c].reset(); under[c].reset(); lp[c].reset(); side[c].prepare ((int) (rate * 0.02)); } env = age = phase = 0.0f; note = target = 36.0f; vel = 1.0f; held.fill (-1); count = 0; down = false; bend = 0.0f; age = 99.0f; carry = last = 0.0f; noise = {}; lfo = 1.0f; }
    int latency() const override { return os.latency(); }

    void noteOn (int n, float v) override
    {
        const bool slideIn = down && env > 0.02f;
        if (count < (int) held.size()) held[(size_t) count++] = n;
        target = (float) n;
        if (! slideIn) { note = target; carry += last; env = 1.0f; age = 0.0f; phase = 0.0f; vel = 0.5f + 0.5f * v; }
        down = true;
    }
    void noteOff (int n) override
    {
        int k = 0; for (int i = 0; i < count; ++i) if (held[(size_t) i] != n) held[(size_t) k++] = held[(size_t) i];
        count = k; if (count > 0) target = (float) held[(size_t) count - 1]; else down = false;
    }
    void allNotesOff() override { count = 0; down = false; }
    void pitchBend (float st) override { bend = st; }

    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        const float dt = 1.0f / (float) sr, ring = std::exp (-dt / (0.06f + 2.4f * std::pow (v[length] / 100.0f, 2.0f))), stop = std::exp (-dt / (0.008f + 0.35f * std::pow (1.0f - v[tight] / 100.0f, 2.0f))), go = glideFor (sr, v[slide] * 0.35), p = v[punch] / 100.0f, late = 0.09f * v[duck] / 100.0f;
        const float gr = v[growl] / 100.0f;
        for (int i = 0; i < n; ++i)
        {
            note += (target - note) * go;
            float pitch = note + bend + v[tune] / 100.0f; while (pitch > 54.0f) pitch -= 12.0f;     // keeps high keys useful as bass
            const float drop = p * (22.0f * std::exp (-age * 75.0f) + 9.0f * std::exp (-age * 22.0f)), hz = noteToHz (pitch + drop);
            phase = wrapF (phase + hz * dt);
            const float in = late > 0.001f ? clamp01 (age / late) : clamp01 (age * 1500.0f);
            const float beat = (float) wrap1 ((t.ppq + t.beatsPerSample * i) * 2.0);
            lfo += (1.0f - gr * (0.5f + 0.5f * std::sin (kTau * beat - kPi * 0.5f)) - lfo) * 0.01f;
            float s = std::sin (kTau * phase + 0.35f * p * std::exp (-age * 30.0f)) * env * vel * in * (0.35f + 0.65f * lfo);
            s += std::exp (-age * 900.0f) * v[click] / 100.0f * (0.55f + 0.45f * noise.next()) * vel * 0.8f;
            carry *= 0.98f; last = s; s += carry; if (std::abs (carry) < 1.0e-5f) carry = 0.0f;
            l[i] = s; r[i] = s;
            env *= down ? ring : std::min (ring, stop); age += dt;
        }
        const float d = v[dirt] / 100.0f, drive = 1.0f + d * d * 30.0f, trim = 1.0f / std::pow (drive, 0.42f), ph = v[phone] / 100.0f; const int kind = (int) v[type];
        os.process (l, r, n, [=] (float s, int)
        {
            float y;
            const float x = s * drive;
            if (kind == 0) y = std::tanh (x);
            else if (kind == 1) y = juce::jlimit (-0.9f, 0.7f, x * 1.6f);
            else if (kind == 2) y = std::sin (std::tanh (s) * (1.3f + 7.0f * d)) * (1.0f + d * 0.6f);
            else y = std::round (std::tanh (x * 1.4f) * (9.0f - 5.0f * d)) / (9.0f - 5.0f * d);
            y = lerp (s, y * trim * 1.15f, clamp01 (d * 6.0f));
            return y + ph * 0.55f * std::tanh (std::abs (s) * 5.0f) * std::tanh (s * 9.0f);       // the high copy that small speakers can play
        });
        for (int c = 0; c < 2; ++c) { top[c].set (sr, 260.0f); under[c].set (sr, 110.0f, 0.7f); lp[c].set (sr, 5200.0f + 6000.0f * d); }
        const float w = v[wide] / 100.0f;
        for (int i = 0; i < n; ++i)
        {
            const float x = lp[0].lowpass (dc[0].process (l[i])), hi = top[0].highpass (x);
            side[0].push (hi); const float wideBit = side[0].read (0.009f * (float) sr) * w * 0.8f;
            l[i] = softCeiling ((x + wideBit) * 0.7f); r[i] = softCeiling ((x - wideBit) * 0.7f);
        }
    }

private:
    Oversampled os; DcBlock dc[2]; Filter top[2], under[2], lp[2]; Delay side[2]; Noise noise;
    std::array<int, 16> held {}; int count = 0; bool down = false;
    float env = 0, age = 99, phase = 0, note = 36, target = 36, vel = 1, bend = 0, carry = 0, last = 0, lfo = 1;
};
} // namespace msg::fx
