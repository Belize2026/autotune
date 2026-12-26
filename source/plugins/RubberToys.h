#pragma once
#include "fx/Parts.h"

namespace msg::fx
{
// Bubbles, rubber, metal and slime. Percussion for hyperpop that no real drum can make.
class RubberToys : public Engine
{
public:
    enum { squish, thing, stretch, length, bounce, metal, squeak, dirt, mess, wide, room };
    static constexpr int kVoices = 12;

    static const Info& info()
    {
        static const Info i {
            "Rubber Toys", "Bubbles, stretchy rubber, bent metal and slime. Weird hits for hyperpop. Every key is a different note.",
            {
                { "squish", "Squish", "Turns every hit from hard and dry to soft and wet.", 0, 100, 45, "%" },
                choice ("thing", "Thing", "What you are hitting.", { "Bubble", "Rubber", "Metal bar", "Balloon", "Spring", "Zap", "Slime", "Plastic cup" }, 0),
                { "stretch", "Stretch", "How far the pitch bends. Left goes down, right goes up.", -100, 100, 55 },
                { "length", "Length", "Short pops, or long stretchy sounds.", 0, 100, 40 },
                { "bounce", "Bounce", "The hit bounces faster and faster, like a dropped ball.", 0, 100, 0 },
                { "metal", "Metal", "Adds clanging metal.", 0, 100, 10 },
                { "squeak", "Squeak", "Rubs it, like a finger on a balloon.", 0, 100, 0 },
                { "dirt", "Dirt", "Crushes it until it shines.", 0, 100, 25 },
                { "mess", "Never the same", "Every hit comes out a little different.", 0, 100, 25 },
                { "wide", "Wide", "Throws hits left and right.", 0, 100, 40 },
                { "room", "Room", "A small shiny space around it.", 0, 100, 12 },
            },
            {
                { "Bubble Pop", "Round, wet and happy.", {} },
                { "Latex", "Stretchy and shiny.", { { "thing", 1 }, { "stretch", 90 }, { "length", 65 }, { "squeak", 45 }, { "dirt", 40 } } },
                { "Car Factory", "Bent steel, very loud.", { { "thing", 2 }, { "metal", 85 }, { "dirt", 65 }, { "stretch", -30 }, { "room", 35 }, { "length", 55 } } },
                { "Balloon Animal", "Squeaks in pain.", { { "thing", 3 }, { "squeak", 85 }, { "length", 70 }, { "stretch", 70 }, { "output", -5.5f } } },
                { "Ping Pong Panic", "Drops and bounces away.", { { "thing", 7 }, { "bounce", 90 }, { "stretch", 20 }, { "room", 25 } } },
                { "Laser Gun", "Pew.", { { "thing", 5 }, { "stretch", -95 }, { "dirt", 35 }, { "length", 45 }, { "squish", 10 } } },
                { "Slime Bass", "Play low keys.", { { "thing", 6 }, { "length", 75 }, { "squish", 85 }, { "dirt", 50 } } },
                { "Doorstop", "Boioioing.", { { "thing", 4 }, { "length", 85 }, { "stretch", 40 }, { "metal", 35 }, { "output", -4 } } },
            }, { "Controls" }, true, 0 };
        return i;
    }

    void prepare (double rate) override { for (auto& v : voices) v = {}; os.prepare(); rm.prepare (rate); noise = {}; for (auto& d : dc) d.reset(); count = stamp = 0; bend = 0.0f; }
    int latency() const override { return os.latency(); }
    void noteOn (int note, float vel) override { if (count < 32) queue[count++] = { note, vel }; }
    void pitchBend (float st) override { bend = st; }

    void process (float* l, float* r, int n, const float* v, const Transport&) override
    {
        for (int k = 0; k < count; ++k) start (queue[k].first, queue[k].second, v[mess] / 100.0f);
        count = 0;
        const int kind = (int) v[thing]; const float dt = 1.0f / (float) sr, soft = v[squish] / 100.0f, st = v[stretch] / 100.0f, mt = v[metal] / 100.0f, sq = v[squeak] / 100.0f;
        static const float lens[] = { 0.09f, 0.16f, 0.35f, 0.14f, 0.4f, 0.12f, 0.22f, 0.07f };
        std::fill (l, l + n, 0.0f); std::fill (r, r + n, 0.0f);
        for (auto& x : voices)
        {
            if (! x.on) continue;
            const float len = lens[kind] * std::pow (9.0f, v[length] / 100.0f - 0.4f) * x.longer;
            x.f.set (sr, std::min ((float) sr * 0.4f, noteToHz ((float) x.note) * (2.0f + 9.0f * (1.0f - soft))), 1.0f + 5.0f * soft); x.g.set (sr, 2600.0f, 4.0f);
            const float gap = 0.34f * std::pow (0.72f, (float) x.hops), left = std::min (1.0f, 1.0f - x.pan * v[wide] / 100.0f), right = std::min (1.0f, 1.0f + x.pan * v[wide] / 100.0f);
            for (int i = 0; i < n; ++i)
            {
                // Bounces: the same hit again, sooner and quieter each time.
                if (v[bounce] > 1.0f && x.age > gap && gap > 0.022f) { x.age = 0.0f; ++x.hops; x.vel *= 0.55f + 0.42f * v[bounce] / 100.0f; break; }
                const float u = x.age / len, die = std::exp (-u * 2.2f), curve = 1.0f - std::exp (-u * 3.0f), nz = noise.next();
                const float hz = std::min ((float) sr * 0.42f, noteToHz ((float) x.note + bend + x.off + 24.0f * st * (kind == 5 ? curve - 1.0f + (st < 0.0f ? 2.0f * (1.0f - curve) : 0.0f) + 0.0f : curve))), inc = hz * dt;
                x.p = wrapF (x.p + inc); x.q = wrapF (x.q + inc * 1.414f); x.w = wrapF (x.w + inc * 2.756f); float s = 0.0f;
                const float a = std::sin (kTau * x.p);
                switch (kind)
                {
                    case 0: s = a * die * (1.0f + 0.4f * std::sin (kTau * x.p * 2.0f)) + x.f.bandpass (nz) * 0.25f * std::exp (-u * 12.0f); break;
                    case 1: s = std::sin (kTau * x.p + (2.5f - 1.8f * soft) * std::sin (kTau * x.p * 0.5f) * die) * die; s += x.f.bandpass (std::tanh (s * 3.0f)) * 0.5f; break;
                    case 2: s = (a + 0.8f * std::sin (kTau * x.q * 1.93f) + 0.6f * std::sin (kTau * x.w * 1.96f) * std::exp (-u * 2.0f)) * 0.55f * die + nz * std::exp (-x.age * 300.0f) * (1.0f - soft); break;
                    case 3: { const float flap = pulseWave (x.p, 0.18f + 0.2f * soft, inc); s = x.f.lowpass (flap) * (u < 1.2f ? 1.0f : std::exp (-(u - 1.2f) * 6.0f)) * 0.8f; break; }
                    case 4: s = std::sin (kTau * x.p + 6.0f * std::exp (-u) * std::sin (kTau * x.age * (28.0f + 26.0f * u))) * die * 0.9f; break;
                    case 5: s = lerp (sawWave (x.p, inc), a, soft) * die; break;
                    case 6: { const float blob = 0.5f + 0.5f * std::sin (kTau * x.age * (9.0f + 7.0f * u) + x.off); x.g.set (sr, 250.0f + 2300.0f * blob * (1.0f - 0.5f * soft), 4.0f); s = x.g.bandpass (sawWave (x.p, inc) + 0.5f * nz) * die * 1.6f + a * die * 0.5f; break; }
                    default: s = (std::sin (kTau * x.p * 1.0f) * std::exp (-u * 5.0f) + x.f.bandpass (nz) * std::exp (-u * 4.0f) * 1.4f) * 0.9f; break;
                }
                if (mt > 0.001f) s += mt * 0.35f * (pulseWave (x.q, 0.5f, inc * 1.414f) * pulseWave (x.w, 0.5f, inc * 2.756f)) * std::exp (-u * 1.6f);
                if (sq > 0.001f) { x.rub = wrapF (x.rub + dt * (55.0f + 160.0f * u + 30.0f * nz)); s += sq * 0.6f * std::sin (kTau * wrapF (x.p * 3.0f + 0.4f * a)) * (x.rub < 0.5f ? 1.0f : 0.15f) * std::exp (-u * 1.3f); }
                s *= x.vel * clamp01 (x.age * lerp (6000.0f, 500.0f, soft)); x.age += dt;
                l[i] += s * left; r[i] += s * right;
            }
            if (x.age > len * 6.0f && (v[bounce] <= 1.0f || gap <= 0.022f || x.vel < 0.001f)) x.on = false;
        }
        const float d = v[dirt] / 100.0f, drive = 1.0f + d * d * 22.0f, trim = 0.8f / std::pow (drive, 0.55f), w = v[room] / 100.0f;
        os.process (l, r, n, [=] (float s, int) { return std::tanh (std::sin (std::tanh (s * drive * 0.8f) * (1.2f + 1.5f * d)) * 1.3f) * trim * 1.25f; });
        for (int i = 0; i < n; ++i) { const float a = dc[0].process (l[i]), b = dc[1].process (r[i]); float ra, rb; rm.process (a * w, b * w, 0.7f, 0.15f, 0.9f, ra, rb); l[i] = softCeiling (a + ra * 1.6f); r[i] = softCeiling (b + rb * 1.6f); }
    }

private:
    struct Voice { bool on = false; int note = 60, stamp = 0, hops = 0; float vel = 1, age = 0, p = 0, q = 0, w = 0, rub = 0, off = 0, longer = 1, pan = 0; Filter f, g; };
    void start (int note, float vel, float m)
    {
        auto* b = &voices[0]; for (auto& x : voices) { if (! x.on) { b = &x; break; } if (x.stamp < b->stamp) b = &x; }
        *b = {}; b->on = true; b->note = note; b->vel = 0.35f + 0.65f * vel; b->stamp = ++stamp; b->off = noise.next() * m * 3.0f; b->longer = std::exp2 (noise.next() * m * 0.8f); b->pan = noise.next();
    }
    std::array<Voice, kVoices> voices; Oversampled os; Room rm; DcBlock dc[2]; Noise noise; std::pair<int, float> queue[32]; int count = 0, stamp = 0; float bend = 0.0f;
};
} // namespace msg::fx
