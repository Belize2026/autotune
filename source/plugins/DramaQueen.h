#pragma once
#include "fx/More.h"

namespace msg::fx
{
// A whole orchestra that takes everything personally.
class DramaQueen : public Engine
{
public:
    enum { drama, who, attack, release, players, vibrato, tremble, swell, low, tone, wide, hall };
    static constexpr int kVoices = 20, kSaws = 6;

    static const Info& info()
    {
        static const Info i {
            "Drama Queen", "An orchestra for sad intros and huge endings. The big knob goes from a whisper to the end of the world.",
            {
                { "drama", "Drama", "Quiet and soft, or loud and bright. Move it during your song.", 0, 100, 55, "%" },
                choice ("who", "Who plays", "The part of the orchestra.", { "Big strings", "Short strings", "Plucked strings", "Trumpets", "Dark horns", "Horror strings", "Giant drums", "Harp" }, 0),
                { "attack", "Fade in", "How slowly each note starts.", 0, 3000, 120, "ms" },
                { "release", "Fade out", "How long it stays after you let go.", 20, 6000, 500, "ms" },
                { "players", "Players", "A few friends or a hundred people.", 0, 100, 65 },
                { "vibrato", "Feeling", "How much the players shake their notes.", 0, 100, 45 },
                { "tremble", "Tremble", "Very fast bowing, for scary parts.", 0, 100, 0 },
                { "swell", "Swell", "Every long note grows louder by itself.", 0, 100, 25 },
                { "low", "Double basses", "Adds the same note one octave lower.", 0, 100, 20 },
                { "tone", "Tone", "Dark or bright.", 0, 100, 55 },
                { "wide", "Wide", "How big the stage is.", 0, 100, 75 },
                { "hall", "Hall", "How big the building is.", 0, 100, 45 },
            },
            {
                { "Sad Intro", "Soft strings. Bring a tissue.", { { "drama", 35 }, { "attack", 350 }, { "release", 1200 }, { "hall", 60 }, { "output", -2 } } },
                { "End Of The World", "Everybody, as loud as they can.", { { "drama", 100 }, { "players", 100 }, { "low", 80 }, { "hall", 55 }, { "output", -6 } } },
                { "Hyper Staccato", "Short and quick, for fast songs.", { { "who", 1 }, { "attack", 0 }, { "release", 80 }, { "drama", 70 }, { "hall", 30 }, { "swell", 0 } } },
                { "Pizzicato Prank", "Plucked and cheeky.", { { "who", 2 }, { "attack", 0 }, { "hall", 25 }, { "low", 0 }, { "swell", 0 } } },
                { "Royal Trumpets", "The queen has arrived.", { { "who", 3 }, { "attack", 30 }, { "drama", 75 }, { "release", 200 }, { "vibrato", 20 } } },
                { "Haunted House", "Something is behind you.", { { "who", 5 }, { "tremble", 80 }, { "attack", 600 }, { "drama", 60 }, { "hall", 80 }, { "output", -2.5f } } },
                { "Giant Drums", "Play low keys.", { { "who", 6 }, { "attack", 0 }, { "drama", 85 }, { "hall", 65 }, { "low", 0 }, { "output", -6 } } },
                { "Heaven Harp", "Run your fingers over the keys.", { { "who", 7 }, { "attack", 0 }, { "release", 2500 }, { "hall", 65 }, { "low", 0 }, { "output", -4 } } },
                { "Villain Horns", "Low and slow.", { { "who", 4 }, { "drama", 70 }, { "low", 60 }, { "attack", 90 } } },
            }, { "Controls" }, true, 0 };
        return i;
    }
    void prepare (double rate) override { for (auto& x : voices) x = {}; for (auto& b : body) for (auto& f : b) f.reset(); noise = {}; waiting = {}; stamp = 0; bend = 0; rm.prepare (rate); for (auto& f : lows) f.reset(); }
    void noteOn (int note, float vel) override { waiting.add (note, vel); }
    void noteOff (int note) override { for (auto& x : voices) if (x.on && x.from == note) x.down = false; for (int k = 0; k < waiting.count; ++k) if (waiting.on[k].note == note) waiting.on[k].vel = -std::abs (waiting.on[k].vel); }
    void allNotesOff() override { for (auto& x : voices) x.down = false; }
    void pitchBend (float st) override { bend = st; }

    void process (float* l, float* r, int n, const float* v, const Transport&) override
    {
        for (int k = 0; k < waiting.count; ++k) { const auto& w0 = waiting.on[k]; start (w0.note, w0.vel, false); if (v[low] > 0.5f && w0.note >= 24) start (w0.note, w0.vel, true); } waiting.count = 0; std::fill (l, l + n, 0.0f); std::fill (r, r + n, 0.0f);
        const int kind = (int) v[who]; const bool bowed = kind == 0 || kind == 5 || kind == 1, brass = kind == 3 || kind == 4, struck = kind == 2 || kind == 6 || kind == 7; const float dt = 1.0f / (float) sr, dr = v[drama] / 100.0f, ppl = v[players] / 100.0f, w = v[wide] / 100.0f, sw = v[swell] / 100.0f, tn = v[tone] / 100.0f, step = (float) n * dt;
        const float in = 1.0f - std::exp (-step / (0.004f + v[attack] * 0.0004f)), out = 1.0f - std::exp (-step / (v[release] * 0.0003f)); const int saws = 2 + (int) std::round (ppl * (float) (kSaws - 2));
        for (auto& x : voices)
        {
            if (! x.on) continue;
            const float hz0 = noteToHz ((float) x.key + bend), part = x.deep ? v[low] / 100.0f : 1.0f;
            if (struck)
            {
                static const float at[3][8] = { { 1, 2, 3, 4, 5, 6, 7, 8 }, { 1, 1.504f, 1.742f, 2.0f, 2.245f, 2.494f, 2.8f, 3.2f }, { 1, 2, 3, 4, 5, 6, 7, 9 } }, amt[3][8] = { { 1, 0.6f, 0.4f, 0.25f, 0.2f, 0.12f, 0.08f, 0.05f }, { 1, 0.8f, 0.5f, 0.55f, 0.35f, 0.3f, 0.25f, 0.2f }, { 1, 0.45f, 0.2f, 0.12f, 0.06f, 0.05f, 0.03f, 0.02f } }; const int m = kind == 2 ? 0 : kind == 6 ? 1 : 2;
                float hz = hz0; if (m == 1) while (hz > 160.0f) hz *= 0.5f; const float ring = (m == 0 ? 0.33f : m == 1 ? 1.1f : 2.2f) * std::pow (220.0f / std::max (60.0f, hz), 0.35f), bright = (0.35f + 0.9f * dr * x.vel) * (0.5f + tn); float g[8], keep[8], turn[8];
                for (int k = 0; k < 8; ++k) { turn[k] = hz * at[m][k] * dt; g[k] = turn[k] > 0.45f ? 0 : amt[m][k] * std::pow (bright, 0.35f * (float) k); keep[k] = std::exp (-dt / (ring / (1.0f + 0.55f * (float) k)) * (x.down || m == 1 ? 1.0f : 1.0f + 300.0f / v[release])); } const float side = x.pan * w, a = std::min (1.0f, 1.0f - side), b = std::min (1.0f, 1.0f + side); float loud = 0; x.hiss.set (sr, m == 1 ? 900.0f : std::min (9000.0f, hz * 6), 1.0f);
                for (int i = 0; i < n; ++i) { float s = 0; for (size_t k = 0; k < 8; ++k) { x.p[k] = wrapF (x.p[k] + turn[k] * (m == 1 ? 1.0f + 0.12f * std::exp (-x.age * 30.0f) : 1.0f)); s += std::sin (kTau * x.p[k]) * x.a[k] * g[k]; x.a[k] *= keep[k]; loud = std::max (loud, x.a[k]); } s = s * clamp01 (x.age * 700.0f) + x.hiss.bandpass (noise.next()) * std::exp (-x.age * (m == 1 ? 60.0f : 160.0f)) * (0.35f + 0.6f * dr); x.age += dt; s *= part * x.vel * (0.35f + 0.5f * dr) * (m == 1 ? 0.85f : 0.62f); l[i] += s * a; r[i] += s * b; } if (loud < 0.0004f) x.on = false; continue;
            }
            const float want = x.down ? 1.0f : 0.0f; if (kind == 1) { const float e = std::exp (-x.age * 9.0f); x.env += (e - x.env) * (x.age < 0.02f ? std::max (in, 0.25f) : 0.3f); if (x.age > 0.7f) x.on = false; } else { x.env += (want - x.env) * (x.down ? in : out); if (! x.down && x.env < 0.0005f) { x.on = false; continue; } }
            const float grow = lerp (1.0f, 0.25f + 0.9f * (1.0f - std::exp (-x.age * 0.55f)), sw), force = (0.18f + 0.82f * dr) * (0.55f + 0.45f * x.vel) * grow; const float cut = brass ? hz0 * (1.2f + (kind == 3 ? 13.0f : 5.0f) * std::pow (force, 1.2f) * (0.35f + 0.65f * x.env)) * (0.6f + 0.8f * tn) : 600.0f + (kind == 5 ? 5500.0f : 7500.0f) * std::pow (force, 1.1f) * (0.25f + 1.2f * tn); for (auto& f : x.lp) f.set (sr, std::max (200.0f, cut), brass ? 0.9f : 0.6f);
            const float level0 = x.last, level1 = x.env * force * part; x.last = level1; const float feel = v[vibrato] / 100.0f * clamp01 ((x.age - 0.25f) * 2.0f) * (brass ? 0.12f : 0.22f), tr = v[tremble] / 100.0f; float inc[kSaws], pa[kSaws], pb[kSaws];
            for (int k = 0; k < saws; ++k) { x.rate[k] = wrapF (x.rate[k] + step * (4.7f + 1.5f * dice ((juce::uint32) k, 11))); x.wander[k] += (noise.next() - x.wander[k]) * 0.02f; const float spread = kind == 5 ? 0.9f : 0.055f + 0.09f * ppl, off = (dice ((juce::uint32) k, (juce::uint32) x.key, 5) * 2 - 1) * spread + std::sin (kTau * x.rate[k]) * feel + x.wander[k] * 0.14f - (brass ? 0.7f * std::exp (-x.age * 26.0f) : 0.0f); inc[k] = std::min (0.45f, hz0 * std::exp2 (off / 12.0f) * dt); const float side = ((float) k / (float) (saws - 1) * 2 - 1) * ((x.key & 1) ? 1.0f : -1.0f) * w * 0.9f; pa[k] = std::min (1.0f, 1.0f - side); pb[k] = std::min (1.0f, 1.0f + side); }
            const float even = 0.75f / std::sqrt ((float) saws);
            for (int i = 0; i < n; ++i)
            {
                float a = 0, b = 0; for (size_t k = 0; k < (size_t) saws; ++k) { x.p[k] = wrapF (x.p[k] + inc[k]); const float s = brass ? pulseWave (x.p[k], 0.32f, inc[k]) * 0.4f + sawWave (x.p[k], inc[k]) * 0.6f : sawWave (x.p[k], inc[k]); a += s * pa[k]; b += s * pb[k]; }
                shake = wrapF (shake + 13.0f * dt / (float) kVoices); const float bow = bowed ? noise.next() * (0.10f + 0.5f * std::exp (-x.age * 18.0f)) : 0.0f, t = 1.0f - tr * 0.75f * (0.5f + 0.5f * std::sin (kTau * wrapF (x.age * 12.5f))), g = lerp (level0, level1, (float) (i + 1) / (float) n) * t; l[i] += x.lp[0].lowpass (a * even + bow) * g; r[i] += x.lp[1].lowpass (b * even + bow) * g; x.age += dt;
            }
        }
        // The wood of the instruments, the low section and the building.
        static const float woods[4] = { 290, 460, 1150, 2900 }, gains[4] = { 1.45f, 1.35f, 0.8f, 1.35f }; if (! struck) for (int c = 0; c < 2; ++c) { auto* z = c == 0 ? l : r; for (int k = 0; k < 4; ++k) { auto& f = body[c][k]; f.set (sr, woods[k] * (c == 0 ? 1.0f : 1.04f) * (brass ? 1.3f : 1.0f), 1.4f); for (int i = 0; i < n; ++i) z[i] = f.bell (z[i], gains[k]); } }
        const float h = v[hall] / 100.0f; for (int i = 0; i < n; ++i) { const float a = std::tanh (l[i] * 1.05f) * 0.85f, b = std::tanh (r[i] * 1.05f) * 0.85f; float ra, rb; rm.process (a * h, b * h, 1.4f + 2.4f * h, 0.9f, 0.45f, ra, rb); l[i] = softCeiling (a + ra * 1.4f); r[i] = softCeiling (b + rb * 1.4f); }
    }
private:
    struct Voice { bool on = false, down = false, deep = false; int key = 0, from = 0, stamp = 0; float vel = 1, env = 0, age = 0, pan = 0, last = 0, rate[kSaws] {}, wander[kSaws] {}; std::array<float, 8> p {}, a {}; Filter lp[2], hiss; };
    void start (int note, float vel, bool deep)
    {
        auto* b = &voices[0]; for (auto& x : voices) { if (! x.on) { b = &x; break; } if (x.stamp < b->stamp) b = &x; } *b = {}; b->on = true; b->down = vel > 0; b->from = note; b->deep = deep; const int key = b->key = deep ? note - 12 : note; b->stamp = ++stamp; b->vel = std::abs (vel); b->pan = juce::jlimit (-0.7f, 0.7f, (float) (key - 60) / 40.0f); b->a.fill (1.0f); for (size_t k = 0; k < 8; ++k) b->p[k] = dice ((juce::uint32) k, (juce::uint32) key, 2) * (float) (k < kSaws ? 1 : 0); for (int k = 0; k < kSaws; ++k) b->rate[k] = dice ((juce::uint32) k, 9);
    }
    std::array<Voice, kVoices> voices; Filter body[2][4]; Filter lows[2]; Room rm; Noise noise; Waiting waiting; int stamp = 0; float bend = 0, shake = 0;
};
} // namespace msg::fx
