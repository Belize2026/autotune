#pragma once
#include "fx/More.h"

namespace msg::fx
{
// Sounds that sit behind a song: rain, records, wind, a crowd.
class RainyDay : public Engine
{
public:
    enum { amount, what, also, second, tone, wide, hide, moves, when };

    static const Info& info()
    {
        static const std::vector<const char*> sounds { "Rain", "Old record", "Tape hiss", "Wind", "Crowd", "Summer night", "Sea", "Fire", "Old computer", "Party next door" };
        static const Info i {
            "Rainy Day", "Puts a quiet world behind your song: rain, an old record, a crowd or a party next door. Every sound is made here, so nothing needs clearing.",
            {
                { "amount", "How loud", "How loud the background is.", 0, 100, 45, "%" },
                choice ("what", "Sound", "What you hear behind your song.", sounds, 0),
                choice ("also", "And also", "A second sound.", sounds, 1),
                { "second", "Second volume", "How loud the second sound is.", 0, 100, 30, "%" },
                { "tone", "Tone", "Far away and dark, or close and bright.", 0, 100, 60 },
                { "wide", "Wide", "In the middle, or all around you.", 0, 100, 80 },
                { "hide", "Hide", "Gets quiet when your music is loud, and comes back in the gaps.", 0, 100, 35 },
                { "moves", "Weather", "It grows and fades by itself.", 0, 100, 30 },
                choice ("when", "Plays", "When you hear it.", { "While the song plays", "Only with my sound", "All the time" }, 0),
            },
            {
                { "Rainy Day", "Rain on the window and an old record.", {} },
                { "Lofi Record", "Dust and hiss.", { { "what", 1 }, { "also", 2 }, { "second", 45 }, { "tone", 45 } } },
                { "Sad Beach", "Sea and wind.", { { "what", 6 }, { "also", 3 }, { "second", 40 } } },
                { "Live Show", "They came to see you.", { { "what", 4 }, { "second", 0 }, { "amount", 55 }, { "hide", 60 } } },
                { "Camp Fire", "Fire and crickets.", { { "what", 7 }, { "also", 5 }, { "second", 45 } } },
                { "2003 Bedroom", "The computer is still on.", { { "what", 8 }, { "also", 0 }, { "second", 40 } } },
                { "Party Next Door", "You were not invited.", { { "what", 9 }, { "also", 0 }, { "second", 25 }, { "tone", 30 } } },
            }, { "Controls" }, false, 0 };
        return i;
    }
    void prepare (double rate) override { for (int k = 0; k < 2; ++k) layers[k].prepare (rate, k * 977 + 13); for (auto& f : tones) f.reset(); follow.setup (rate, 8.0f, 350.0f); follow.reset(); gate = 0; wave = 0; held = 0; level = 0; }
    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        const int mode = (int) v[when]; const float bright = v[tone] / 100.0f, w = v[wide] / 100.0f, vol = 1.7f * std::pow (v[amount] / 100.0f, 1.7f), vol2 = 1.3f * std::pow (v[second] / 100.0f, 1.3f), cut = 500.0f * std::pow (40.0f, bright), go = glideFor (sr, 60.0); for (auto& f : tones) f.set (sr, std::min ((float) sr * 0.45f, cut), 0.6f); const int a = (int) v[what], b = (int) v[also]; const bool two = v[second] > 0.5f; layers[0].setUp (a, t); layers[1].setUp (b, t);
        for (int i = 0; i < n; ++i)
        {
            const float in = std::max (std::abs (l[i]), std::abs (r[i])), e = follow.process (in); held = in > 0.001f ? (int) (sr * 0.8) : held - 1; const bool on = mode == 2 || (mode == 0 ? t.playing : held > 0); gate += ((on ? 1.0f : 0.0f) - gate) * go; if (gate < 1.0e-5f) { level = 0; continue; }
            wave = wrapF (wave + 0.043f / (float) sr); const float mood = 1.0f - v[moves] / 100.0f * (0.4f + 0.35f * std::sin (kTau * wave) + 0.25f * std::sin (kTau * wrapF (wave * 3.0f))), g = gate * vol * mood * (1.0f - v[hide] / 100.0f * std::min (0.92f, e * 2.6f)); level += (g - level) * 0.004f;
            float x, y; layers[0].next (a, x, y); if (two) { float p, q; layers[1].next (b, p, q); x += p * vol2; y += q * vol2; } const float mid = 0.5f * (x + y), side = 0.5f * (x - y) * w * 1.3f; l[i] = l[i] + tones[0].lowpass (mid + side) * level; r[i] = r[i] + tones[1].lowpass (mid - side) * level;
        }
    }
private:
    struct Layer
    {
        void prepare (double rate, int seed) { sr = rate; dt = 1.0f / (float) rate; noise = {}; for (int k = 0; k < seed; ++k) noise.next(); for (auto& f : f_) f.reset(); for (auto& d : drops) d = {}; for (auto& p : people) p = {}; t0 = 0; wander = wander2 = 0.5f; dcA = dcB = 0; spin = 0; chirp = 0; hum = 0; bleep = 0; bleepHz = 0; beat = 0; wA = wB = 0; for (int k = 0; k < 14; ++k) { auto& p = people[k]; p.hz = (k & 1 ? 190.0f : 110.0f) * (0.8f + 0.5f * rnd()); p.pan = rnd(); p.speed = 2.5f + 2.5f * rnd(); p.at = rnd(); } }
        void setUp (int kind, const Transport& t)
        {
            beat = t.ppq; perSample = t.beatsPerSample; const float go = 0.0009f; wander += (rnd() * 1.6f - 0.3f - wander) * go * 6; wander2 += (rnd() * 1.6f - 0.3f - wander2) * go * 4; wander = clamp01 (wander); wander2 = clamp01 (wander2);
            switch (kind) { case 0: for (int c = 0; c < 2; ++c) { f_[c].set (sr, 900, 0.6f); f_[c + 2].set (sr, 6500, 0.6f); } break; case 1: for (int c = 0; c < 2; ++c) { f_[c].set (sr, 2600, 0.5f); f_[c + 2].set (sr, 60, 1.0f); } break; case 2: for (int c = 0; c < 2; ++c) { f_[c].set (sr, 1500, 0.5f); f_[c + 2].set (sr, 9000, 0.6f); } break;
                case 3: { const float a = 220.0f + 700.0f * wA, b = 260.0f + 620.0f * wB; wA += (clamp01 (wander * 3.0f - 1.0f) - wA) * 0.0012f; wB += (clamp01 (wander2 * 3.0f - 1.0f) - wB) * 0.0012f; f_[0].set (sr, a, 2.4f); f_[1].set (sr, b, 2.4f); break; }
                case 4: case 9: for (int c = 0; c < 2; ++c) { f_[c].set (sr, kind == 9 ? 260.0f : 420.0f, 0.7f); f_[c + 2].set (sr, kind == 9 ? 320.0f : 3200.0f, 0.6f); } f_[4].set (sr, 650, 2.5f); f_[5].set (sr, 1500, 3.0f); f_[6].set (sr, 650, 2.5f); f_[7].set (sr, 1500, 3.0f); break;
                case 5: for (int c = 0; c < 2; ++c) f_[c].set (sr, 700, 0.6f); break; case 6: for (int c = 0; c < 2; ++c) f_[c].set (sr, 300.0f + 2600.0f * swell (c), 0.5f); break; case 7: for (int c = 0; c < 2; ++c) { f_[c].set (sr, 140, 0.7f); f_[c + 2].set (sr, 1800, 0.6f); } break; default: for (int c = 0; c < 2; ++c) { f_[c].set (sr, 420, 0.7f); f_[c + 2].set (sr, 3000, 1.0f); } break; }
        }
        float rnd() { return 0.5f + 0.5f * noise.next(); }
        float swell (int c) const { const float p = wrapF (spin + 0.12f * (float) c); return p < 0.35f ? std::pow (p / 0.35f, 2.0f) : std::pow (1.0f - (p - 0.35f) / 0.65f, 1.6f); }
        void drop (float hz, float seconds, float vel, float pan) { auto& d = drops[(size_t) nextDrop]; nextDrop = (nextDrop + 1) % (int) drops.size(); d.p = 0; d.inc = hz * dt; d.e = vel; d.fall = fallFor (sr, seconds); d.pan = pan; }
        void next (int kind, float& a, float& b)
        {
            const float n1 = noise.next(), n2 = noise.next(); a = b = 0;
            switch (kind)
            {
                case 0: a = f_[2].lowpass (f_[0].highpass (n1)) * 0.19f; b = f_[3].lowpass (f_[1].highpass (n2)) * 0.19f; if (rnd() < 70.0f * dt) { const float v = rnd(); drop (1300.0f + 5200.0f * rnd(), 0.004f + 0.02f * rnd(), 0.5f * v * v, rnd()); } break;
                case 1: { spin = wrapF (spin + 0.5555f * dt); float c = 0, d = 0; if (rnd() < 14.0f * dt) { const float v = rnd(); c = (n1 > 0 ? 1.0f : -1.0f) * (0.5f + 7.0f * v * v * v * v); } if (rnd() < 14.0f * dt) { const float v = rnd(); d = (n2 > 0 ? 1.0f : -1.0f) * (0.5f + 7.0f * v * v * v * v); } if (spin < t0) c = d = 5.0f; t0 = spin; a = f_[0].bandpass (c) * 1.3f + f_[2].lowpass (n1) * 0.5f + n1 * 0.010f; b = f_[1].bandpass (d) * 1.3f + f_[3].lowpass (n1) * 0.5f + n2 * 0.010f; break; }
                case 2: a = f_[2].lowpass (f_[0].highpass (n1)) * 0.17f; b = f_[3].lowpass (f_[1].highpass (n2)) * 0.17f; break;
                case 3: a = f_[0].bandpass (n1) * (0.35f + 1.2f * wA); b = f_[1].bandpass (n2) * (0.35f + 1.2f * wB); break;
                case 4: case 9:
                {
                    float x = 0, y = 0; for (auto& p : people) { p.at += p.speed * dt; if (p.at >= 1) { p.at = 0; p.speed = 2.2f + 4.5f * rnd(); p.loud = rnd() < 0.3f ? 0.0f : 0.3f + 0.7f * rnd(); p.bend = 0.85f + 0.35f * rnd(); p.wow = rnd(); } p.ph = wrapF (p.ph + p.hz * p.bend * (1.1f - 0.2f * p.at) * dt); const float e = std::sin (kPi * p.at), s = (2.0f * p.ph - 1.0f + n1 * 0.4f) * e * e * p.loud; x += s * (1 - p.pan); y += s * p.pan; }
                    a = f_[4].bandpass (x) * 0.42f + f_[5].bandpass (x) * 0.34f; b = f_[6].bandpass (y) * 0.42f + f_[7].bandpass (y) * 0.34f; if (kind == 4) { a += f_[0].highpass (n1) * 0.030f; b += f_[1].highpass (n2) * 0.030f; if (rnd() < 5.0f * dt) drop (700.0f + 900.0f * rnd(), 0.05f, 0.05f, rnd()); }
                    else { const float p = (float) wrap1 (beat), k = std::sin (kTau * (46.0f * p * (float) (perSample > 0 ? dt / perSample : 0.5) + 1.6f * (1.0f - std::exp (-p * 22.0f)))) * std::exp (-p * 6.0f), bass = std::sin (kTau * wrapF ((float) wrap1 (beat * 0.25) * 4.0f * (float) (perSample > 0 ? dt / perSample : 0.5) * 55.0f)) * clamp01 ((p - 0.45f) * 20) * clamp01 ((0.95f - p) * 20); beat += perSample; const float m = k * 0.32f + bass * 0.12f; a = f_[0].lowpass (a * 0.8f + n1 * 0.02f) + m; b = f_[1].lowpass (b * 0.8f + n2 * 0.02f) + m; }
                    break;
                }
                case 5: { t0 += dt; if (t0 > 60.0f) t0 -= 60.0f; auto cricket = [&] (float at, float hz, float rate) { const float p = wrapF (at), trill = p < 0.42f ? std::max (0.0f, std::sin (kTau * wrapF (at * rate))) : 0.0f; return trill * trill * std::sin (kTau * wrapF (t0 * hz)) * 0.13f; }; const float c1 = cricket (t0 * 1.3f, 4300, 14), c2 = cricket (t0 * 1.1f + 0.4f, 4650, 16), c3 = cricket (t0 * 0.7f + 0.7f, 3900, 18) * 0.6f; a = c1 + c2 * 0.15f + c3 * 0.5f + f_[0].lowpass (n1) * 0.05f; b = c1 * 0.15f + c2 + c3 * 0.5f + f_[1].lowpass (n2) * 0.05f; break; }
                case 6: spin = wrapF (spin + 0.115f * dt); a = f_[0].lowpass (n1) * (0.08f + 0.75f * swell (0)); b = f_[1].lowpass (n2) * (0.08f + 0.75f * swell (1)); break;
                case 7: { float c = 0, d = 0; if (rnd() < 22.0f * dt) { const float v = rnd(); c = n1 > 0 ? 9.0f * v * v * v : 0.0f; d = n1 > 0 ? 0.0f : 9.0f * v * v * v; } a = f_[0].lowpass (n1) * (0.6f + 0.6f * wander) + f_[2].bandpass (c + d * 0.3f) * 1.6f; b = f_[1].lowpass (n2) * (0.6f + 0.6f * wander) + f_[3].bandpass (d + c * 0.3f) * 1.6f; break; }
                default: { hum = wrapF (hum + 118.0f * dt); const float h = std::sin (kTau * hum) + 0.5f * std::sin (kTau * wrapF (hum * 2)) + 0.25f * std::sin (kTau * wrapF (hum * 5)); if (rnd() < 9.0f * dt) busy = rnd() < 0.5f ? 0.0f : 1.0f; const float tick = busy > 0.5f && rnd() < 55.0f * dt ? 5.0f : 0.0f; if (rnd() < 0.35f * dt) drop (880.0f * (1.0f + std::floor (rnd() * 3.0f) * 0.5f), 0.06f, 0.10f, 0.4f); a = h * 0.05f + f_[0].lowpass (n1) * 0.30f + f_[2].bandpass (tick) * 0.8f; b = h * 0.05f + f_[1].lowpass (n2) * 0.30f + f_[3].bandpass (tick) * 0.6f; break; }
            }
            for (auto& d : drops) if (d.e > 0.0002f) { d.p = wrapF (d.p + d.inc); const float s = std::sin (kTau * d.p) * d.e; d.e *= d.fall; a += s * (1 - d.pan); b += s * d.pan; }
        }
        struct Drop { float p = 0, inc = 0, e = 0, fall = 0, pan = 0; }; struct Person { float hz = 120, pan = 0.5f, speed = 3, at = 0, loud = 0, bend = 1, wow = 0, ph = 0; };
        double sr = 44100, beat = 0, perSample = 0; float dt = 1, t0 = 0, wander = 0.5f, wander2 = 0.5f, dcA = 0, dcB = 0, spin = 0, chirp = 0, hum = 0, bleep = 0, bleepHz = 0, busy = 0, wA = 0, wB = 0; Noise noise; Filter f_[8]; std::array<Drop, 10> drops; int nextDrop = 0; Person people[14];
    };
    Layer layers[2]; Filter tones[2]; Envelope follow; float gate = 0, wave = 0, level = 0; int held = 0;
};
} // namespace msg::fx
