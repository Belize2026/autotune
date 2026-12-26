#pragma once
#include "fx/Parts.h"

namespace msg::fx
{
// The famous rave sounds, ready to play.
class RaveBox : public Engine
{
public:
    enum { bright, sound, chord, length, punch, dive, octave, dirt, pump, wide, echo, room };
    static constexpr int kVoices = 16, kOsc = 8;

    static const Info& info()
    {
        static const Info i {
            "Rave Box", "The famous rave sounds in one box: donk, hoover, rave piano, organ bass and more. Pick a sound and play.",
            {
                { "bright", "Bright", "Opens the sound up. Low is under water, high is a laser show.", 0, 100, 65, "%" },
                choice ("sound", "Sound", "The rave sound you play.", { "Donk", "Hoover", "Rave piano", "Organ bass", "Hard stab", "Hardstyle lead", "Reverse bass", "Trance choir" }, 2),
                choice ("chord", "One key plays", "One note, or a ready made chord.", { "One note", "Octaves", "Sad chord", "Happy chord", "Sad and dreamy", "Power chord" }, 2),
                { "length", "Length", "Short and bouncy, or long.", 0, 100, 50 },
                { "punch", "Punch", "How hard the start of each note hits.", 0, 100, 50 },
                { "dive", "Dive", "The pitch falls into each note. Classic hoover move.", -100, 100, 0 },
                choice ("octave", "Octave", "Moves everything up or down.", { "2 down", "1 down", "Normal", "1 up" }, 2),
                { "dirt", "Dirt", "Overloads it, like a cheap mixing desk.", 0, 100, 20 },
                { "pump", "Pump", "Ducks on every beat, like it is under a kick.", 0, 100, 0 },
                { "wide", "Wide", "Spreads the sound left and right.", 0, 100, 60 },
                { "echo", "Echo", "A bouncing echo in time with your song.", 0, 100, 10 },
                { "room", "Warehouse", "The size of the party.", 0, 100, 25 },
            },
            {
                { "Piano Anthem", "Hands in the air.", {} },
                { "Put A Donk On It", "Bouncy. Play it between the kicks.", { { "sound", 0 }, { "chord", 0 }, { "length", 35 }, { "room", 10 }, { "octave", 1 }, { "echo", 0 }, { "punch", 80 } } },
                { "Hoover Time", "The angry vacuum cleaner.", { { "sound", 1 }, { "chord", 0 }, { "dive", 45 }, { "length", 80 }, { "dirt", 40 }, { "wide", 100 }, { "bright", 80 }, { "output", -1.5f } } },
                { "Organ Bass", "Round and bouncy, for garage and house.", { { "sound", 3 }, { "chord", 0 }, { "octave", 1 }, { "length", 30 }, { "room", 5 }, { "echo", 0 } } },
                { "Hardcore Stab", "One loud hit.", { { "sound", 4 }, { "length", 25 }, { "dirt", 65 }, { "punch", 80 }, { "room", 45 } } },
                { "Hardstyle Hero", "A screaming festival lead.", { { "sound", 5 }, { "chord", 1 }, { "length", 70 }, { "dirt", 60 }, { "bright", 85 }, { "echo", 30 }, { "room", 50 }, { "dive", 15 }, { "output", -2 } } },
                { "Reverse Bass", "Rolls in after every kick.", { { "sound", 6 }, { "chord", 0 }, { "octave", 0 }, { "pump", 100 }, { "dirt", 70 }, { "length", 80 }, { "room", 0 }, { "echo", 0 }, { "output", 1.5f } } },
                { "Trance Angels", "A dreamy choir pad.", { { "sound", 7 }, { "chord", 4 }, { "length", 90 }, { "punch", 5 }, { "room", 75 }, { "echo", 25 }, { "output", -4 } } },
            }, { "Controls" }, true, 0 };
        return i;
    }

    void prepare (double rate) override
    {
        for (auto& v : voices) v = {};
        for (int c = 0; c < 2; ++c) { echoes[c].prepare ((int) (rate * 1.6)); dc[c].reset(); echoLp[c].reset(); }
        os.prepare(); hall.prepare (rate); noise = {}; bend = 0.0f; pumpGain = 1.0f; stamp = 0; count = 0; drift = 0.0f;
    }
    int latency() const override { return os.latency(); }
    void noteOn (int note, float vel) override { if (count < 32) queue[count++] = { note, vel }; }
    void noteOff (int note) override { for (auto& v : voices) if (v.key == note) v.down = false; }
    void allNotesOff() override { for (auto& v : voices) v.down = false; }
    void pitchBend (float st) override { bend = st; }

    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        const int kind = (int) v[sound];
        for (int k = 0; k < count; ++k) start (queue[k].first, queue[k].second, (int) v[chord]);
        count = 0;
        std::fill (l, l + n, 0.0f); std::fill (r, r + n, 0.0f);
        const float open = v[bright] / 100.0f, len = v[length] / 100.0f, hit = v[punch] / 100.0f, w = v[wide] / 100.0f, fall = v[dive] / 100.0f, dt = 1.0f / (float) sr;
        drift = wrapF (drift + 5.2f * dt * (float) n);
        // Natural length of each sound in seconds, then how much of it stays while you hold the key.
        static const float rings[] = { 0.16f, 0.9f, 1.4f, 0.28f, 0.35f, 0.8f, 0.7f, 2.0f }, stays[] = { 0.0f, 0.85f, 0.0f, 0.25f, 0.1f, 0.8f, 0.9f, 1.0f }, slow[] = { 0.0008f, 0.004f, 0.001f, 0.002f, 0.001f, 0.003f, 0.008f, 0.14f }, letGo[] = { 0.05f, 0.09f, 0.14f, 0.05f, 0.08f, 0.09f, 0.05f, 0.6f };
        const float ring = rings[kind] * std::pow (6.0f, len - 0.5f) * 0.36f, hold = stays[kind] * clamp01 (len * 2.0f), up = 1.0f - std::exp (-dt / (slow[kind] * (1.4f - 1.2f * hit))), down = std::exp (-dt / ring), off = std::exp (-dt / (letGo[kind] * (0.4f + 1.2f * len)));
        for (auto& x : voices)
        {
            if (! x.on) continue;
            const float slide = fall * (kind == 1 ? 9.0f : 12.0f) * std::exp (-x.age * (kind == 1 ? 11.0f : 18.0f));
            const float hz = std::min ((float) sr * 0.4f, noteToHz ((float) x.note + 12.0f * (v[octave] - 2.0f) + bend + slide)), inc = hz * dt;
            const float hitNow = std::exp (-x.age * 45.0f) * hit;
            float cut = 200.0f, q = 0.8f;
            switch (kind)
            {
                case 0: cut = 500.0f + hz * (1.0f + 14.0f * open * std::exp (-x.age * 26.0f)); q = 1.6f; break;
                case 1: cut = 900.0f * std::exp2 (open * 4.0f); q = 0.9f; break;
                case 2: cut = 900.0f * std::exp2 (open * 4.0f - x.age * 0.8f + x.vel); q = 0.6f; break;
                case 3: cut = 500.0f * std::exp2 (open * 4.0f + hitNow * 1.5f); q = 0.7f; break;
                case 4: cut = 600.0f * std::exp2 (open * 4.2f * (0.35f + 0.65f * std::exp (-x.age * 7.0f))); q = 1.5f; break;
                case 5: cut = 1200.0f * std::exp2 (open * 3.8f); q = 1.1f; break;
                case 6: cut = 250.0f * std::exp2 (open * 3.8f); q = 1.3f; break;
                default: cut = 900.0f * std::exp2 (open * 3.2f); q = 0.6f; break;
            }
            for (int c = 0; c < 2; ++c) x.f[c].set (sr, std::min (cut, (float) sr * 0.42f), q);
            if (kind == 7) for (int c = 0; c < 2; ++c) { x.m1[c].set (sr, 720.0f, 5.0f); x.m2[c].set (sr, 1240.0f, 7.0f); }
            const float wob = std::sin (kTau * drift + (float) x.note);
            for (int i = 0; i < n; ++i)
            {
                if (x.rising) { x.env += (1.04f - x.env) * up; if (x.env >= 1.0f) { x.env = 1.0f; x.rising = false; } }
                else if (x.down || (kind == 0 || kind == 2)) x.env = x.down ? hold + (x.env - hold) * down : x.env * std::min (off, down);
                else x.env *= off;
                x.age += dt;
                float o[2]; make (x, kind, inc, hz, wob, o);
                const float g = x.env * x.vel * (1.0f + 1.2f * hitNow) * 0.4f, mid = 0.5f * (o[0] + o[1]);
                for (int c = 0; c < 2; ++c)
                {
                    float s = lerp (mid, o[c], w);
                    s = x.f[c].lowpass (s);
                    if (kind == 7) s = s * 0.25f + x.m1[c].bandpass (s) * 1.3f + x.m2[c].bandpass (s) * 1.0f;
                    (c == 0 ? l : r)[i] += s * g;
                }
            }
            if (! x.rising && x.env < 0.0004f && (! x.down || hold < 0.001f)) x.on = false;
        }
        const float dr = v[dirt] / 100.0f, drive = 1.0f + dr * dr * 24.0f, trim = 1.0f / std::pow (drive, 0.6f), lift = 0.12f * dr;
        os.process (l, r, n, [=] (float s, int) { return (std::tanh (s * drive + lift) - std::tanh (lift)) * trim; });
        const float gap = (float) std::min (1.5 * sr, 0.75 / t.beatsPerSample), e = v[echo] / 100.0f, rm = v[room] / 100.0f, pm = v[pump] / 100.0f;
        for (auto& f : echoLp) f.set (sr, 4500.0f);
        for (int i = 0; i < n; ++i)
        {
            float a = dc[0].process (l[i]), b = dc[1].process (r[i]);
            const float e0 = echoLp[0].lowpass (echoes[0].read (gap)), e1 = echoLp[1].lowpass (echoes[1].read (gap));
            echoes[0].push (0.5f * (a + b) + e1 * 0.45f); echoes[1].push (e0 * 0.8f);
            a += e0 * e * 0.7f; b += e1 * e * 0.7f;
            float ra, rb; hall.process (a * rm, b * rm, 1.0f + 2.2f * rm, 0.4f + 0.6f * rm, 0.6f, ra, rb);
            const float beat = (float) wrap1 (t.ppq + t.beatsPerSample * i), duck = 1.0f - pm * std::pow (1.0f - std::min (1.0f, beat * 1.7f), 1.4f);
            pumpGain += (duck - pumpGain) * 0.012f;
            l[i] = softCeiling ((a + ra * 1.3f) * pumpGain); r[i] = softCeiling ((b + rb * 1.3f) * pumpGain);
        }
    }

private:
    struct Voice { bool on = false, down = false, rising = true; int key = -1, note = 60, stamp = 0; float vel = 1, env = 0, age = 0, sub = 0; std::array<float, kOsc> p {}; Filter f[2], m1[2], m2[2]; };

    void make (Voice& x, int kind, float inc, float hz, float wob, float* o)
    {
        auto next = [&] (int k, float ratio) { auto& p = x.p[(size_t) k]; p = wrapF (p + inc * ratio); return p; };
        auto sn = [] (float p) { return std::sin (kTau * p); };
        switch (kind)
        {
            case 0:    // donk: a hollow FM pipe with a knock
            {
                const float knock = std::exp (-x.age * 60.0f), m = sn (next (1, 1.0f)) * (1.2f + 2.6f * knock);
                const float y = sn (next (0, 1.0f + 0.6f * knock) + m * 0.16f) * 1.2f + 0.5f * sn (next (2, 2.0f)) * std::exp (-x.age * 20.0f) + 0.3f * pulseWave (next (3, 1.0f), 0.5f, inc);
                o[0] = o[1] = y * 1.5f; break;
            }
            case 1:    // hoover: saws and moving squares, with a low one underneath
            {
                const float w1 = 0.5f + 0.38f * wob; float a = 0, b = 0;
                a += sawWave (next (0, 1.006f), inc) + pulseWave (next (1, 0.995f), w1, inc) * 0.7f + sawWave (next (2, 2.01f), inc * 2.0f) * 0.4f;
                b += sawWave (next (3, 0.994f), inc) + pulseWave (next (4, 1.005f), 1.0f - w1, inc) * 0.7f + sawWave (next (5, 1.99f), inc * 2.0f) * 0.4f;
                const float low = pulseWave (next (6, 0.5f), 0.5f, inc * 0.5f) * 0.7f;
                o[0] = (a + low) * 0.55f; o[1] = (b + low) * 0.55f; break;
            }
            case 2:    // rave piano: bright, a bit fake, with a hammer
            {
                const float top = clamp01 (2600.0f / hz), d1 = std::exp (-x.age * 5.0f), d2 = std::exp (-x.age * 13.0f);
                float a = 0, b = 0;
                a = sn (next (0, 1.001f) + 0.35f * d2 * top * sn (next (1, 1.0f))) + 0.55f * d1 * sn (next (2, 2.001f)) + 0.4f * d1 * top * sn (next (3, 3.004f)) + 0.25f * d2 * top * sn (next (4, 5.01f));
                b = sn (next (5, 0.999f) + 0.35f * d2 * top * sn (x.p[1])) + 0.55f * d1 * sn (next (6, 1.998f)) + 0.4f * d1 * top * sn (x.p[3] * 1.0f) + 0.25f * d2 * top * sn (next (7, 6.02f));
                const float ham = noise.next() * std::exp (-x.age * 220.0f) * 0.5f;
                o[0] = (a + ham) * 0.95f; o[1] = (b + ham) * 0.95f; break;
            }
            case 3:    // organ bass
            {
                const float click = std::exp (-x.age * 90.0f), y = sn (next (0, 1.0f)) + 0.75f * sn (next (1, 2.0f)) + 0.45f * sn (next (2, 3.0f)) + 0.3f * sn (next (3, 4.0f)) * (0.3f + click) + 0.5f * click * sn (next (4, 6.0f));
                o[0] = o[1] = y * 0.8f; break;
            }
            case 4:    // stab: a sampled chord feeling, slightly out of tune with noise
            {
                const float a = sawWave (next (0, 1.0f), inc) + sawWave (next (1, 1.012f), inc) + pulseWave (next (2, 0.501f), 0.4f, inc * 0.5f) * 0.6f, b = sawWave (next (3, 1.004f), inc) + sawWave (next (4, 0.988f), inc) + pulseWave (next (5, 0.499f), 0.4f, inc * 0.5f) * 0.6f, z = noise.next() * 0.25f * std::exp (-x.age * 15.0f);
                o[0] = (a + z) * 0.55f; o[1] = (b + z) * 0.55f; break;
            }
            case 5:    // hardstyle lead: screaming, folded saws
            {
                const float a = sawWave (next (0, 1.0f + 0.003f * wob), inc) + sawWave (next (1, 1.009f), inc), b = sawWave (next (2, 1.0f + 0.003f * wob), inc) + sawWave (next (3, 0.991f), inc), m = pulseWave (next (4, 1.0f), 0.5f, inc) * 0.6f;
                o[0] = std::sin (1.9f * (a * 0.6f + m)) * 0.8f; o[1] = std::sin (1.9f * (b * 0.6f + m)) * 0.8f; break;
            }
            case 6:    // reverse bass: a saw and a sub, pushed
            {
                const float y = sawWave (next (0, 1.0f), inc) * 0.8f + sn (next (1, 1.0f)) * 0.9f; const float z = sawWave (next (2, 1.004f), inc) * 0.3f;
                o[0] = std::tanh (y + z) * 1.1f; o[1] = std::tanh (y - z) * 1.1f; break;
            }
            default:   // choir
            {
                float a = 0, b = 0; static const float d[6] = { 1.0f, 1.007f, 0.993f, 1.013f, 0.988f, 1.003f };
                for (int k = 0; k < 6; ++k) (k & 1 ? b : a) += sawWave (next (k, d[k] + 0.0015f * wob), inc * d[k]);
                const float z = noise.next() * 0.12f; o[0] = a * 0.55f + z; o[1] = b * 0.55f + z; break;
            }
        }
    }

    void start (int key, float vel, int shape)
    {
        static const int shapes[6][4] = { { 0, 99, 99, 99 }, { 0, 12, 99, 99 }, { 0, 3, 7, 12 }, { 0, 4, 7, 12 }, { 0, 3, 7, 10 }, { 0, 7, 12, 99 } };
        for (int k = 0; k < 4; ++k)
        {
            const int st = shapes[shape][k]; if (st > 90) break;
            auto* b = &voices[0]; for (auto& v : voices) { if (! v.on) { b = &v; break; } if (v.stamp < b->stamp) b = &v; }
            const float keep = b->on ? std::min (0.15f, b->env) : 0.0f; *b = {}; b->on = b->down = true; b->key = key; b->note = key + st; b->vel = (0.35f + 0.65f * vel) * (k == 0 ? 1.0f : 0.8f) * (shape == 0 ? 1.15f : 0.85f); b->env = keep; b->stamp = ++stamp;
            for (size_t q = 0; q < kOsc; ++q) b->p[q] = noise.next01() * 0.999f;
        }
    }

    std::array<Voice, kVoices> voices; Oversampled os; Delay echoes[2]; Filter echoLp[2]; DcBlock dc[2]; Room hall; Noise noise;
    std::pair<int, float> queue[32]; int count = 0, stamp = 0; float bend = 0.0f, pumpGain = 1.0f, drift = 0.0f;
};
} // namespace msg::fx
