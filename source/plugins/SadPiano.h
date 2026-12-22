#pragma once
#include "fx/Parts.h"

namespace msg::fx
{
// A soft piano, built from its strings.
class SadPiano : public Engine
{
public:
    enum { sad, kind, touch, old_, noise_, hold, octave, pad_, echo, room };
    static constexpr int kVoices = 16, kParts = 24;

    static const Info& info()
    {
        static const Info i {
            "Sad Piano", "A close, soft piano for intros and breakdowns. It can be warm, broken, or bright enough for a rave.",
            {
                { "sad", "Sad", "Low is bright and hopeful. High is soft, felt covered and sad.", 0, 100, 65, "%" },
                choice ("kind", "Piano", "The piano in the room.", { "Felt piano", "Grand piano", "Old upright", "Rave piano", "Electric piano" }, 0),
                { "touch", "Touch", "How much harder keys get louder and brighter.", 0, 100, 60 },
                { "old", "Out of tune", "Like a piano nobody has tuned for years.", 0, 100, 20 },
                { "noise", "Close microphone", "The sound of keys, felt and wood.", 0, 100, 35 },
                { "hold", "Ring", "How long notes ring after you let go.", 0, 100, 25 },
                choice ("octave", "Octave", "Moves everything up or down.", { "2 down", "1 down", "Normal", "1 up", "2 up" }, 2),
                { "pad", "Strings behind", "A soft pad that follows what you play.", 0, 100, 0 },
                { "echo", "Echo", "A quiet echo in time with your song.", 0, 100, 0 },
                { "room", "Room", "The space around the piano.", 0, 100, 35 },
            },
            {
                { "Crying In My Room", "Soft, close and warm.", {} },
                { "Big Stage", "A clear grand piano.", { { "kind", 1 }, { "sad", 25 }, { "noise", 10 }, { "old", 5 }, { "room", 50 } } },
                { "Haunted House", "Old, wrong and lovely.", { { "kind", 2 }, { "old", 85 }, { "noise", 70 }, { "room", 70 }, { "sad", 50 } } },
                { "Rave Piano", "Hands in the air.", { { "kind", 3 }, { "sad", 0 }, { "noise", 0 }, { "old", 10 }, { "hold", 5 }, { "room", 30 }, { "touch", 20 } } },
                { "Emo Outro", "Piano with strings behind it.", { { "pad", 60 }, { "echo", 30 }, { "room", 60 }, { "hold", 55 } } },
                { "Late Night Keys", "Smooth electric piano.", { { "kind", 4 }, { "sad", 45 }, { "echo", 20 }, { "noise", 15 } } },
            }, { "Controls" }, true, 0 };
        return i;
    }

    void prepare (double rate) override { for (auto& v : voices) v = {}; for (int c = 0; c < 2; ++c) { echoes[c].prepare ((int) (rate * 1.6)); padLow[c].reset(); wood[c].reset(); } rm.prepare (rate); noise = {}; count = stamp = 0; bend = 0.0f; drift = 0.0f; trem = 0.0f; }
    void noteOn (int note, float vel) override { if (count < 32) queue[count++] = { note, vel }; }
    void noteOff (int note) override { if (count < 32) queue[count++] = { note, -1.0f }; }
    void allNotesOff() override { for (auto& v : voices) v.down = false; }
    void pitchBend (float st) override { bend = st; }

    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        for (int k = 0; k < count; ++k) { if (queue[k].second >= 0.0f) start (queue[k].first, queue[k].second, v); else for (auto& x : voices) if (x.key == queue[k].first) x.down = false; } count = 0;
        std::fill (l, l + n, 0.0f); std::fill (r, r + n, 0.0f); const float turn = std::exp2 (bend / 12.0f), letGo = 0.05f * std::pow (60.0f, v[hold] / 100.0f), padG = v[pad_] / 100.0f; float pad[2][kChunk] {}; drift = wrapF (drift + 0.31f * (float) n / (float) sr);
        for (auto& x : voices)
        {
            if (x.key < 0) continue;
            float loud = 0.0f; const float fall = x.down ? 1.0f : fallFor (sr / n, letGo);
            for (int p = 0; p < x.parts; ++p)
            {
                auto& q = x.p[p]; const float w = q.step * turn; if (w > 2.9f) { q.fast = q.slow = 0.0f; continue; } const float co = std::cos (w), si = std::sin (w); float a = q.fast + q.slow; q.fast *= std::pow (q.fallFast, (float) n) * fall; q.slow *= std::pow (q.fallSlow, (float) n) * fall; const float d = (q.fast + q.slow - a) / (float) n; loud += a; float re = q.re, im = q.im;
                for (int i = 0; i < n; ++i) { const float s = re * co - im * si; im = re * si + im * co; re = s; const float y = im * a; a += d; l[i] += y * q.left; r[i] += y * q.right; }
                const float fix = 1.5f - 0.5f * (re * re + im * im); q.re = re * fix; q.im = im * fix;
            }
            x.age += (float) n / (float) sr;
            if (x.knock > 0.0005f) { const float g = x.knock; for (int i = 0; i < n; ++i) { const float z = x.body.bandpass (noise.next()) * g * std::exp (-(x.age * (float) sr + (float) i) / (0.012f * (float) sr)) * 1.6f; l[i] += z * x.p[0].left; r[i] += z * x.p[0].right; } x.knock *= fallFor (sr / n, 0.03); }
            if (padG > 0.003f || x.pad > 0.0005f) { x.pad += ((x.down ? 1.0f : 0.0f) - x.pad) * (1.0f - std::pow (x.down ? 0.99997f : 0.99993f, (float) n * 44100.0f / (float) sr)); const float hz = noteToHz ((float) x.note) * turn / (float) sr; for (int i = 0; i < n; ++i) for (int c = 0; c < 2; ++c) for (int q = 0; q < 2; ++q) { float& ph = x.sweep[c][q]; const float inc = hz * (1.0f + 0.003f * ((float) q * 2.0f - 1.0f) * (c == 0 ? 1.0f : -1.3f)); ph = wrapF (ph + inc); pad[c][i] += sawWave (ph, inc) * x.pad; } }
            if (loud < 0.00003f && x.pad < 0.001f && x.age > 0.1f) x.key = -1;
        }
        const float soft = 900.0f + 1800.0f * (1.0f - v[sad] / 100.0f), gap = (float) juce::jlimit (32.0, 1.5 * sr, 0.75 / t.beatsPerSample), e = v[echo] / 100.0f, w = v[room] / 100.0f; for (auto& f : padLow) f.set (sr, soft, 0.6f); const bool epiano = (int) v[kind] == 4;
        for (int i = 0; i < n; ++i)
        {
            float x[2] = { l[i] * 0.5f, r[i] * 0.5f }; if (epiano) { trem = wrapF (trem + 4.6f / (float) sr); const float s = 0.18f * std::sin (kTau * trem); x[0] = std::tanh (x[0] * 1.5f) / 1.3f * (1.0f + s); x[1] = std::tanh (x[1] * 1.5f) / 1.3f * (1.0f - s); }
            for (int c = 0; c < 2; ++c) x[c] += padLow[c].lowpass (pad[c][i]) * padG * 0.06f;
            const float a = echoes[0].read (gap), b = echoes[1].read (gap); echoes[0].push (x[0] * e + b * 0.4f * e); echoes[1].push (x[1] * e + a * 0.4f * e); x[0] += a * 0.6f; x[1] += b * 0.6f;
            float ra, rb; rm.process (x[0] * w, x[1] * w, 0.8f + 3.0f * w, 0.35f + 0.5f * w, 0.5f, ra, rb); l[i] = softCeiling (x[0] + ra * 1.1f); r[i] = softCeiling (x[1] + rb * 1.1f);
        }
    }

private:
    struct Part { float re = 1.0f, im = 0.0f, step = 0.0f, fast = 0.0f, slow = 0.0f, fallFast = 0.0f, fallSlow = 0.0f, left = 0.7f, right = 0.7f; };
    struct Voice { int key = -1, note = 60, parts = 0, order = 0; bool down = false; float age = 0.0f, knock = 0.0f, pad = 0.0f, sweep[2][2] { { 0.1f, 0.6f }, { 0.35f, 0.85f } }; Part p[kParts * 2]; Filter body; };
    void start (int key, float vel, const float* v)
    {
        Voice* x = &voices[0]; for (auto& q : voices) if (q.key == key && ! q.down) { x = &q; break; } else if (q.key < 0 && x->key >= 0) x = &q; else if (x->key >= 0 && q.order < x->order) x = &q;
        *x = {}; x->key = key; x->down = true; x->order = ++stamp; x->note = juce::jlimit (12, 115, key + 12 * ((int) v[octave] - 2)); const int kind_ = (int) v[kind];
        //                  brightness, stiffness, ring, hammer place, second strings, knock
        struct Kind { float bright, stiff, ring, spot, twin, knock; }; static const Kind kinds[] = { { 0.55f, 1.0f, 1.0f, 0.13f, 0.5f, 1.2f }, { 1.0f, 1.0f, 1.25f, 0.12f, 0.7f, 0.6f }, { 0.8f, 2.4f, 0.7f, 0.16f, 1.0f, 1.0f }, { 1.7f, 1.6f, 0.75f, 0.09f, 0.8f, 0.4f }, { 0.5f, 0.0f, 1.1f, 0.0f, 0.15f, 0.5f } }; const auto& k = kinds[kind_];
        const float hz = noteToHz ((float) x->note), up = ((float) x->note - 60.0f) / 12.0f, hard = lerp (0.7f, vel, v[touch] / 100.0f), glow = k.bright * (1.75f - 1.35f * v[sad] / 100.0f) * (0.45f + 0.9f * hard), stiff = 0.00035f * k.stiff * std::exp2 (up * 1.3f), pan = juce::jlimit (-0.45f, 0.45f, up * 0.16f), bad = v[old_] / 100.0f;
        juce::uint32 h = (juce::uint32) (x->note * 7919 + 17) * 2654435761u; auto luck = [&h] { h = h * 1664525u + 1013904223u; return (float) (h >> 8) / 8388608.0f - 1.0f; };          // each key is always wrong in its own way
        const float off = luck() * bad * 22.0f, split = (0.7f + bad * 14.0f * std::abs (luck())) * k.twin; float all = 0.0f; int m = 0;
        for (int q = 1; q <= kParts; ++q)
        {
            float f = (float) q * std::sqrt ((1.0f + stiff * (float) (q * q)) / (1.0f + stiff)); float a;
            if (kind_ == 4) { static const float at[] = { 1, 2, 3, 4, 14.2f, 7.1f }, g[] = { 1.0f, 0.28f, 0.07f, 0.05f, 0.09f, 0.05f }; if (q > 6) break; f = at[q - 1]; a = g[q - 1] * (q == 1 ? 1.0f : 0.5f + glow * 1.6f); }
            else a = std::pow ((float) q, -0.75f) * std::exp (-(float) (q - 1) * 0.42f / std::max (0.12f, glow) * std::exp2 (up * 0.35f)) * (0.25f + std::abs (std::sin (kPi * (float) q * k.spot)) * 1.4f) * (1.0f + 0.25f * luck());
            if (hz * f > (float) sr * 0.42f || hz * f > 15000.0f) break;
            if (a < 0.0006f) continue;
            const float secs = 5.5f * k.ring * std::exp2 (-up * 0.75f) / (1.0f + 0.16f * (float) q + 0.012f * (float) (q * q)) * (kind_ == 4 && q >= 5 ? 0.12f : 1.0f); const int twins = q <= 8 && k.twin > 0.1f ? 2 : 1;
            for (int s = 0; s < twins; ++s) { auto& p = x->p[m++]; const float cents = off + (twins == 2 ? (s ? split : -split) * (1.0f + 0.1f * luck()) : 0.0f); p.step = kTau * hz * f * std::exp2 (cents / 1200.0f) / (float) sr; const float ph = kPi * 0.5f * luck() * (q > 1 ? 1.0f : 0.2f); p.re = std::cos (ph); p.im = std::sin (ph) * 0.0f + std::sin (ph); const float g = a / (float) twins; p.fast = g * 0.72f; p.slow = g * 0.28f; p.fallFast = fallFor (sr, secs * 0.28); p.fallSlow = fallFor (sr, secs * 1.15); const float side = juce::jlimit (-0.8f, 0.8f, pan + 0.25f * luck() + (twins == 2 ? (s ? 0.12f : -0.12f) : 0.0f)); p.left = std::sqrt (0.5f * (1.0f - side)); p.right = std::sqrt (0.5f * (1.0f + side)); all += g * g; }
        }
        x->parts = m; const float level = 0.52f * (0.25f + 0.95f * hard * hard) / std::sqrt (all + 1.0e-6f) * std::exp2 (-up * 0.12f); for (int q = 0; q < m; ++q) { x->p[q].fast *= level; x->p[q].slow *= level; }
        x->knock = v[noise_] / 100.0f * k.knock * (0.2f + 0.8f * hard); x->body.set (sr, 180.0f + 260.0f * hard + 60.0f * std::max (0.0f, up), 0.9f);
        // A tiny fade in, softer for felt, so the note does not click.
        for (int q = 0; q < m; ++q) { auto& p = x->p[q]; p.im *= 0.25f; const float len = std::sqrt (p.re * p.re + p.im * p.im); p.re /= len; p.im /= len; }
    }
    Voice voices[kVoices]; Room rm; Delay echoes[2]; Filter padLow[2], wood[2]; Noise noise; std::pair<int, float> queue[32]; int count = 0, stamp = 0; float bend = 0.0f, drift = 0.0f, trem = 0.0f;
};
} // namespace msg::fx
