#pragma once
#include "fx/Parts.h"

namespace msg::fx
{
// Small, sweet instruments: toy piano, music box, kalimba, steel drum and friends.
class ToyBox : public Engine
{
public:
    enum { shine, toy, ring, wonky, knock, battery, octave, friends, wobble, echo, room };
    static constexpr int kVoices = 16, kParts = 7;

    static const Info& info()
    {
        static const Info i {
            "Toy Box", "Small sweet instruments: toy piano, music box, kalimba, steel drum and more. Perfect over hard drums.",
            {
                { "shine", "Shine", "Soft and round, or bright and sparkly.", 0, 100, 55, "%" },
                choice ("toy", "Toy", "The instrument you play.", { "Toy piano", "Music box", "Kalimba", "Steel drum", "Glockenspiel", "Marimba", "Wine glass", "Bottles" }, 1),
                { "ring", "Ring", "How long each note rings.", 0, 100, 50 },
                { "wonky", "Wonky", "Out of tune, like a toy from the attic.", 0, 100, 15 },
                { "knock", "Knock", "The sound of the little hammer or thumb.", 0, 100, 35 },
                { "battery", "Low battery", "Every note sinks, like a toy that is dying.", 0, 100, 0 },
                choice ("octave", "Octave", "Moves everything up or down.", { "2 down", "1 down", "Normal", "1 up", "2 up" }, 2),
                { "friends", "Friends", "Adds a quiet copy of each note, one octave up.", 0, 100, 0 },
                { "wobble", "Old tape", "The pitch wobbles like an old tape.", 0, 100, 10 },
                { "echo", "Echo", "A bouncing echo in time with your song.", 0, 100, 20 },
                { "room", "Bedroom", "The space around the toy.", 0, 100, 35 },
            },
            {
                { "Music Box", "A tiny dancer turns around.", { { "output", -2 } } },
                { "Toy Piano", "Clunky and cute.", { { "toy", 0 }, { "knock", 65 }, { "echo", 0 }, { "wonky", 30 } } },
                { "Island Drum", "Sunny steel drum.", { { "toy", 3 }, { "ring", 55 }, { "wobble", 0 }, { "room", 25 } } },
                { "Thumb Piano", "Warm kalimba.", { { "toy", 2 }, { "shine", 40 }, { "knock", 55 }, { "room", 20 } } },
                { "Dying Toy", "Creepy. The battery is nearly empty.", { { "toy", 0 }, { "battery", 70 }, { "wonky", 80 }, { "wobble", 65 }, { "room", 55 } } },
                { "Fairy Bells", "High and shiny.", { { "toy", 4 }, { "octave", 3 }, { "friends", 60 }, { "echo", 45 }, { "room", 60 }, { "output", -5 } } },
                { "Wood Bass", "Low marimba for a bouncy bass.", { { "toy", 5 }, { "octave", 1 }, { "echo", 0 }, { "room", 10 }, { "shine", 45 }, { "output", 1.5f } } },
                { "Glass Ghost", "Wet fingers on wine glasses.", { { "toy", 6 }, { "ring", 80 }, { "knock", 0 }, { "room", 75 }, { "wobble", 35 }, { "output", -4.5f } } },
            }, { "Controls" }, true, 0 };
        return i;
    }

    void prepare (double rate) override
    {
        for (auto& v : voices) v = {};
        for (int c = 0; c < 2; ++c) echoes[c].prepare ((int) (rate * 1.6));
        rm.prepare (rate); noise = {}; count = stamp = 0; drift = 0.0f; bend = 0.0f;
    }
    void noteOn (int note, float vel) override { if (count < 32) queue[count++] = { note, vel }; }
    void noteOff (int note) override { for (auto& v : voices) if (v.key == note) v.down = false; }
    void allNotesOff() override { for (auto& v : voices) v.down = false; }
    void pitchBend (float st) override { bend = st; }

    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        struct Toy { float at[kParts], loud[kParts], secs, fall, knockHz, knockQ; bool rub; };
        static const Toy toys[] = {
            { { 1, 2.76f, 5.4f, 8.93f, 3.02f, 11.2f, 0.5f }, { 1, 0.55f, 0.35f, 0.2f, 0.25f, 0.12f, 0.1f }, 0.9f, 0.55f, 1400, 2.0f, false },
            { { 1, 2.0f, 3.01f, 6.27f, 9.1f, 4.2f, 12.3f }, { 1, 0.3f, 0.4f, 0.3f, 0.2f, 0.15f, 0.1f }, 2.2f, 0.45f, 4200, 3.0f, false },
            { { 1, 5.8f, 2.0f, 10.4f, 3.1f, 14.0f, 0.5f }, { 1, 0.35f, 0.12f, 0.18f, 0.08f, 0.06f, 0.05f }, 1.1f, 1.2f, 700, 1.5f, false },
            { { 1, 2.0f, 3.0f, 4.02f, 5.97f, 8.1f, 1.51f }, { 1, 0.75f, 0.4f, 0.35f, 0.2f, 0.12f, 0.12f }, 0.9f, 0.6f, 900, 1.0f, false },
            { { 1, 2.76f, 5.4f, 8.9f, 13.3f, 2.0f, 4.0f }, { 1, 0.5f, 0.3f, 0.15f, 0.08f, 0.1f, 0.05f }, 2.6f, 0.35f, 6500, 3.0f, false },
            { { 1, 3.93f, 9.2f, 2.0f, 6.0f, 11.0f, 0.5f }, { 1, 0.35f, 0.15f, 0.06f, 0.05f, 0.04f, 0.1f }, 0.45f, 1.6f, 500, 1.2f, false },
            { { 1, 2.32f, 4.25f, 6.63f, 2.0f, 3.0f, 9.0f }, { 1, 0.15f, 0.08f, 0.05f, 0.2f, 0.08f, 0.02f }, 3.5f, 0.2f, 2500, 1.0f, true },
            { { 1, 1.0f, 2.95f, 5.1f, 2.0f, 7.2f, 0.5f }, { 1, 0.3f, 0.12f, 0.06f, 0.08f, 0.04f, 0.1f }, 0.7f, 0.9f, 500, 0.7f, false },
        };
        const auto& q = toys[(int) v[toy]];
        for (int k = 0; k < count; ++k) { start (queue[k].first, queue[k].second, false, v); if (v[friends] > 0.5f) start (queue[k].first, queue[k].second * v[friends] / 100.0f, true, v); }
        count = 0;
        const float dt = 1.0f / (float) sr; drift = wrapF (drift + 0.9f * dt * (float) n);
        const float tape = (std::sin (kTau * drift) + 0.4f * std::sin (kTau * drift * 5.0f)) * v[wobble] / 100.0f * 0.35f, bright = v[shine] / 100.0f, longer = std::pow (6.0f, v[ring] / 100.0f - 0.5f), sink = v[battery] / 100.0f;
        std::fill (l, l + n, 0.0f); std::fill (r, r + n, 0.0f);
        for (auto& x : voices)
        {
            if (x.key < 0) continue;
            const float hz = noteToHz ((float) x.note + 12.0f * (v[octave] - 2.0f) + bend + tape + x.off - sink * (1.2f * x.age + 6.0f * x.age * x.age * sink));
            float turn[kParts], keep[kParts], g[kParts];
            for (int k = 0; k < kParts; ++k)
            {
                const float f = hz * q.at[k] * (1.0f + (k == 0 ? 0.0f : x.odd[(size_t) k])); turn[k] = f * dt;
                const float secs = q.secs * longer / (1.0f + q.fall * (q.at[k] - 1.0f)) * std::pow (440.0f / std::max (80.0f, hz), 0.35f) * (x.down || ! q.rub ? 1.0f : 0.25f);
                keep[k] = std::exp (-dt / std::max (0.01f, secs * 0.35f)); g[k] = f > (float) sr * 0.45f ? 0.0f : q.loud[k] * (k == 0 ? 1.0f : std::pow (0.25f + 1.5f * bright, 1.3f));
            }
            x.hit.set (sr, std::min (q.knockHz * (1.0f + bright), (float) sr * 0.4f), q.knockQ);
            const float left = std::min (1.0f, 1.0f - x.pan), right = std::min (1.0f, 1.0f + x.pan), kn = v[knock] / 100.0f; float loudest = 0.0f;
            for (int i = 0; i < n; ++i)
            {
                const float nz = noise.next(); float s = 0.0f; const float in = q.rub ? clamp01 (x.age * 9.0f) : clamp01 (x.age * 2500.0f);
                for (size_t k = 0; k < kParts; ++k) { x.p[k] = wrapF (x.p[k] + turn[k]); s += std::sin (kTau * x.p[k]) * x.a[k] * g[k]; x.a[k] *= keep[k]; loudest = std::max (loudest, x.a[k]); }
                s = s * in + x.hit.bandpass (nz) * std::exp (-x.age * 140.0f) * kn * 2.6f;
                if (v[toy] > 6.5f) s += x.hit.bandpass (nz) * 0.3f * std::exp (-x.age * 5.0f) * in;        // air over the bottle
                x.age += dt; s *= x.vel * 0.42f; l[i] += s * left; r[i] += s * right;
            }
            if (loudest < 0.0004f) x.key = -1;
        }
        const float gap = (float) std::min (1.5 * sr, 0.75 / t.beatsPerSample), e = v[echo] / 100.0f, w = v[room] / 100.0f;
        for (int i = 0; i < n; ++i)
        {
            const float a = echoes[0].read (gap), b = echoes[1].read (gap); echoes[0].push (0.5f * (l[i] + r[i]) + b * 0.5f); echoes[1].push (a * 0.75f);
            const float x = l[i] + a * e * 0.6f, y = r[i] + b * e * 0.6f; float ra, rb; rm.process (x * w, y * w, 1.6f, 0.5f, 0.7f, ra, rb);
            l[i] = softCeiling (x + ra * 1.2f); r[i] = softCeiling (y + rb * 1.2f);
        }
    }

private:
    struct Voice { int key = -1, note = 60, stamp = 0; bool down = false; float vel = 1, age = 0, pan = 0, off = 0; std::array<float, kParts> p {}, a {}, odd {}; Filter hit; };
    void start (int key, float vel, bool high, const float* v)
    {
        auto* b = &voices[0]; for (auto& x : voices) { if (x.key < 0) { b = &x; break; } if (x.stamp < b->stamp) b = &x; }
        *b = {}; b->key = key; b->note = key + (high ? 12 : 0); b->vel = high ? vel * 0.7f : 0.3f + 0.7f * vel; b->stamp = ++stamp; b->down = true;
        // The same key is always wrong in the same way, like a real toy.
        Noise own; own.seed = (juce::uint32) (key * 7919 + 17); for (int k = 0; k < 4; ++k) own.next();
        const float w = v[wonky] / 100.0f; b->off = own.next() * w * w * 0.7f; b->pan = own.next() * 0.45f;
        for (size_t k = 0; k < kParts; ++k) { b->a[k] = 1.0f; b->odd[k] = own.next() * w * 0.03f; }
    }
    std::array<Voice, kVoices> voices; Delay echoes[2]; Room rm; Noise noise; std::pair<int, float> queue[32]; int count = 0, stamp = 0; float drift = 0.0f, bend = 0.0f;
};
} // namespace msg::fx
