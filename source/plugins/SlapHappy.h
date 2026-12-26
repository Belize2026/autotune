#pragma once
#include "fx/More.h"

namespace msg::fx
{
// A real sounding bass guitar.
class SlapHappy : public Engine
{
public:
    enum { snap, style, age_, mute, slide, squeeze, dirt, sub, tone, octaves, wide, room };
    static constexpr int kStrings = 4;

    static const Info& info()
    {
        static const Info i {
            "Slap Happy", "A bass guitar with real strings. Hit the keys harder and it snaps. Overlap two notes and it slides.",
            {
                { "snap", "Snap", "Soft fingers or a hard slap.", 0, 100, 50, "%" },
                choice ("style", "Style", "How it is played.", { "Fingers", "Pick", "Slap and pop", "No frets", "Scene clank", "Upright" }, 2),
                { "age", "New strings", "Old and dull, or new and bright.", 0, 100, 65 },
                { "mute", "Palm mute", "Short dead notes.", 0, 100, 0 },
                { "slide", "Slide", "How slowly it slides between notes that overlap.", 0, 400, 60, "ms" },
                { "squeeze", "Even", "Makes quiet and loud notes the same.", 0, 100, 50 },
                { "dirt", "Dirt", "Turns the amp up too far.", 0, 100, 10 },
                { "sub", "Sub", "A clean low note under the strings.", 0, 100, 25 },
                { "tone", "Tone", "More low, or more top.", -100, 100, 0 },
                choice ("octave", "Octave", "Moves it up or down.", { "2 down", "1 down", "Normal" }, 1),
                { "wide", "Chorus", "A shiny 1980s chorus on the top end.", 0, 100, 0 },
                { "room", "Room", "The space around the amp.", 0, 100, 8 },
            },
            {
                { "Slap Happy", "Thumb and pop.", {} },
                { "Indie Fingers", "Warm and round.", { { "style", 0 }, { "snap", 30 }, { "age", 45 }, { "tone", -15 }, { "output", -3 } } },
                { "Scene Clank", "Loud, angry and full of metal.", { { "style", 4 }, { "snap", 85 }, { "dirt", 65 }, { "age", 90 }, { "squeeze", 80 } } },
                { "Pop Punk Pick", "Fast eighth notes.", { { "style", 1 }, { "snap", 65 }, { "dirt", 35 }, { "squeeze", 70 }, { "output", -2 } } },
                { "Slidey", "No frets, lots of love.", { { "style", 3 }, { "slide", 160 }, { "wide", 45 }, { "room", 25 }, { "snap", 35 }, { "output", -3.5f } } },
                { "Jazz Cafe", "A big wooden bass.", { { "style", 5 }, { "snap", 40 }, { "age", 35 }, { "room", 35 }, { "sub", 10 }, { "output", -3 } } },
                { "Muted Bounce", "Short and tight, for garage.", { { "style", 0 }, { "mute", 65 }, { "sub", 60 }, { "snap", 55 } } },
            }, { "Controls" }, true, 0 };
        return i;
    }
    void prepare (double rate) override { for (auto& s : strings) { s = {}; s.d.prepare ((int) (rate / 18.0)); } os.prepare(); rm.prepare (rate); noise = {}; waiting = {}; stamp = 0; bend = 0; lead = -1; comp.setup (rate, 4.0f, 120.0f); comp.reset(); for (auto& f : eq) f.reset(); chorus.prepare ((int) (rate * 0.04)); turn = 0; dc.reset(); subs = 0; }
    int latency() const override { return os.latency(); }
    void noteOn (int note, float vel) override { waiting.add (note, vel); }
    void noteOff (int note) override { for (auto& s : strings) if (s.key == note) s.held = false; for (int k = 0; k < waiting.count; ++k) if (waiting.on[k].note == note) waiting.on[k].vel = -std::abs (waiting.on[k].vel); }
    void allNotesOff() override { for (auto& s : strings) s.held = false; }
    void pitchBend (float st) override { bend = st; }

    void process (float* l, float* r, int n, const float* v, const Transport&) override
    {
        for (int k = 0; k < waiting.count; ++k) pluck (waiting.on[k].note, waiting.on[k].vel, v);
        waiting.count = 0; const int st = (int) v[style]; const float dt = 1.0f / (float) sr, sn = v[snap] / 100.0f, up = 12.0f * (v[octaves] - 2.0f), go = v[slide] < 1 ? 1.0f : glideFor (sr, v[slide] * 0.4);
        const float buzzAt = st == 2 ? 0.34f - 0.16f * sn : st == 4 ? 0.24f - 0.12f * sn : 9.0f; static const float seat[] = { 0.21f, 0.12f, 0.17f, 0.24f, 0.10f, 0.30f };
        for (int i = 0; i < n; ++i)
        {
            float y = 0, low = 0;
            for (auto& s : strings)
            {
                if (s.key < 0) continue;
                s.note += (s.goal - s.note) * go; const float hz = noteToHz (std::max (16.0f, s.note + bend + up + (st == 3 ? 0.12f * std::sin (kTau * 4.8f * s.age) * clamp01 ((s.age - 0.3f) * 3) : 0.0f))), len = std::max (4.0f, (float) sr / hz - s.lag - 1.0f); float in = 0;
                if (s.pluck > 0) { const float ph = 1.0f - s.pluck; in = (noise.next() * (st == 1 || st == 4 ? 0.8f : 0.45f) + (ph < 0.5f ? 0.9f : -0.9f)); s.pluck -= 1.0f / len; s.soft += (in - s.soft) * s.edge; in = s.soft * s.vel * 0.75f; }
                float z = s.d.read (len); if (std::abs (z) > buzzAt && s.age < 0.6f) { const float over = std::abs (z) - buzzAt; z = std::copysign (buzzAt + over * 0.35f, z); s.clank += over * (0.7f + 0.8f * sn); }        // the string hits the metal frets
                s.damp += (z - s.damp) * s.bright; s.d.push (in + s.damp * (s.held ? s.keep : s.keep * 0.965f)); const float pick = z - s.d.read (std::max (3.0f, len * seat[st])) * 0.8f; const float tick = noise.next() * s.clank; s.clank *= 0.90f; y += pick * 0.8f + eq[0].highpass (tick) * 0.35f;
                s.sub = wrapF (s.sub + hz * dt); s.level += ((s.held ? 1.0f : 0.0f) - s.level) * (s.held ? 0.01f : 0.002f); s.env += (std::abs (z) - s.env) * 0.002f; low += std::sin (kTau * s.sub) * s.level * s.vel * std::min (1.0f, s.env * 7.0f); s.age += dt; if (s.age > 0.3f && s.env < 0.0003f) s.key = -1;
            }
            const float e = comp.process (std::abs (y)) + 0.02f, sq = v[squeeze] / 100.0f; y *= std::pow (std::min (5.0f, 0.28f / e), sq * 0.7f); l[i] = y; subsNow[i] = low;
        }
        const float tn = v[tone] / 100.0f, w = v[wide] / 100.0f, wet = v[room] / 100.0f, d = v[dirt] / 100.0f, drive = 1.0f + 18.0f * d * d, trim = 0.9f / std::pow (drive, 0.42f); eq[0].set (sr, 2200.0f, 0.7f); eq[1].set (sr, 85.0f, 0.8f); eq[2].set (sr, 750.0f, 0.8f); eq[3].set (sr, 2600.0f, 0.7f); eq[4].set (sr, st == 5 ? 160.0f : 60.0f, 1.0f); eq[5].set (sr, 6500.0f, 0.6f); eq[6].set (sr, 260.0f);
        for (int i = 0; i < n; ++i) { float y = l[i]; y = eq[1].bell (y, 1.35f * dbToGain (-tn * 5.0f)); y = eq[2].bell (y, st == 2 ? 0.55f : st == 5 ? 0.8f : st == 4 ? 1.25f : 0.95f); y = eq[3].bell (y, (st == 2 || st == 4 ? 1.7f : 1.1f) * dbToGain (tn * 7.0f)); y = eq[4].bell (y, 1.3f); l[i] = r[i] = y; }
        os.process (l, r, n, [=] (float x, int) { return std::tanh (x * drive) * trim; });
        for (int i = 0; i < n; ++i)
        {
            const float y = dc.process (eq[5].lowpass (l[i])) + subsNow[i] * v[sub] / 100.0f * 0.5f; chorus.push (eq[6].highpass (y)); turn = wrapF (turn + 0.7f * dt); const float a = chorus.read ((float) sr * (0.009f + 0.003f * std::sin (kTau * turn))), b = chorus.read ((float) sr * (0.011f + 0.003f * std::sin (kTau * wrapF (turn + 0.4f)))); float ra, rb; rm.process (y * wet, y * wet, 0.9f, 0.4f, 0.5f, ra, rb); l[i] = softCeiling (y + a * w * 0.7f + ra); r[i] = softCeiling (y + b * w * 0.7f + rb);
        }
    }
private:
    struct String { Delay d; int key = -1, stamp = 0; bool held = false; float note = 40, goal = 40, vel = 1, pluck = 0, soft = 0, edge = 0.5f, damp = 0, bright = 0.5f, keep = 0.999f, lag = 0, age = 0, env = 1, clank = 0, sub = 0, level = 0; };
    void pluck (int key, float velocity, const float* v)
    {
        const int st = (int) v[style]; const float vel = std::abs (velocity), sn = v[snap] / 100.0f, dull = v[mute] / 100.0f; String* from = nullptr; for (auto& s : strings) if (s.key >= 0 && s.held && s.age > 0.04f && (from == nullptr || s.stamp > from->stamp)) from = &s;
        auto tune = [&] (String& s) { const float hz = noteToHz (std::max (16.0f, (float) key + 12.0f * (v[octaves] - 2.0f))); s.keep = lerp (std::pow (10.0f, -3.0f / (hz * (st == 5 ? 2.2f : st == 3 ? 5.0f : 6.5f))), std::pow (10.0f, -3.0f / (hz * 0.22f)), std::pow (dull, 0.6f)); const float cut = std::min ((float) sr * 0.4f, (900.0f + 6500.0f * std::pow (v[age_] / 100.0f, 1.3f)) * (st == 5 ? 0.45f : st == 3 ? 0.7f : 1.0f) * (1.0f - 0.65f * dull)); s.bright = 1.0f - std::exp (-kTau * cut / (float) sr); s.lag = (1.0f - s.bright) / s.bright; };
        // Notes that overlap slide on the same string, with a small touch so you hear the new note.
        if (from != nullptr && v[slide] >= 1.0f && std::abs (from->key - key) <= 12) { from->key = key; from->goal = (float) key; from->held = velocity > 0; from->stamp = ++stamp; from->pluck = 1; from->soft = 0; from->edge = 0.15f; from->vel = vel * 0.35f; tune (*from); return; }
        for (auto& s : strings) if (s.key >= 0) { s.held = false; s.keep = std::min (s.keep, 0.96f); }
        auto* b = &strings[0];
        for (auto& s : strings) { if (s.key < 0) { b = &s; break; } if (s.stamp < b->stamp) b = &s; }
        static const float hard[] = { 0.10f, 0.32f, 0.42f, 0.09f, 0.65f, 0.06f }; auto& s = *b; s.d.reset(); s.key = key; s.stamp = ++stamp; s.held = velocity > 0; s.note = s.goal = (float) key; s.vel = 0.4f + 0.6f * vel; s.pluck = 1; s.soft = s.damp = 0; s.edge = std::min (0.95f, hard[st] * (0.35f + 1.6f * sn) * (0.55f + 0.7f * vel)); s.age = 0; s.env = 1; s.level = 0; s.sub = 0; s.clank = st == 2 || st == 4 ? (0.35f + 0.6f * sn) * vel : st == 1 ? 0.3f * sn : st == 5 ? 0.12f : 0.05f; tune (s);
    }
    std::array<String, kStrings> strings; Oversampled os; Room rm; Noise noise; Waiting waiting; Envelope comp; std::array<Filter, 7> eq; Delay chorus; DcBlock dc; std::array<float, kChunk> subsNow_ {}; float* subsNow = subsNow_.data(); int stamp = 0, lead = -1; float bend = 0, turn = 0, subs = 0;
};
} // namespace msg::fx
