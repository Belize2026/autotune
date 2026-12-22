#pragma once
#include "fx/Parts.h"

namespace msg::fx
{
// A made-up voice that sings little syllables. Instant vocal chops, no singer and no samples.
class FakeSinger : public Engine
{
public:
    enum { size, words, change, breath, vibrato, glide, robot, letters, chop, stack, octave, echo, room };
    static constexpr int kVoices = 8, kMouth = 5;

    static const Info& info()
    {
        static const Info i {
            "Fake Singer", "A made up voice that sings small words like oh, na and hey. Instant vocal chops with no singer and no samples to clear.",
            {
                { "size", "Voice size", "Left is a big deep voice, right is a tiny cartoon voice.", -100, 100, 30 },
                choice ("words", "Words", "What it sings. Each new note sings the next word.", { "Ah", "Ooh", "Na na na", "Hey hey oh", "Oh yeah", "La di da", "Doo bap", "Mmm", "Random" }, 3),
                { "change", "Word speed", "How fast the mouth moves inside each word.", 0, 100, 50 },
                { "breath", "Breath", "More air in the voice.", 0, 100, 20 },
                { "vibrato", "Vibrato", "The pitch wobbles after a moment, like a real singer.", 0, 100, 30 },
                { "glide", "Glide", "Slides into each note.", 0, 400, 25, "ms" },
                { "robot", "Autotuned", "Hard, bright and perfect, like heavy autotune.", 0, 100, 35 },
                { "letters", "Letters", "How strong sounds like H, N, D and B are.", 0, 100, 70 },
                { "chop", "Chop", "Cuts each note into a rhythm.", 0, 100, 0 },
                { "stack", "Copies", "More singers, left and right.", 0, 100, 40 },
                choice ("octave", "Octave", "Moves the voice up or down.", { "2 down", "1 down", "Normal", "1 up" }, 2),
                { "echo", "Echo", "A bouncing echo in time with your song.", 0, 100, 20 },
                { "room", "Room", "A dreamy space around the voice.", 0, 100, 25 },
            },
            {
                { "Pop Chops", "Hey hey oh.", {} },
                { "Tiny Idol", "A cartoon star.", { { "size", 85 }, { "words", 2 }, { "octave", 3 }, { "robot", 70 } } },
                { "Sad Ooh", "Soft and far away.", { { "words", 1 }, { "size", 0 }, { "breath", 55 }, { "room", 70 }, { "glide", 120 }, { "robot", 5 } } },
                { "Rave Diva", "Big and loud.", { { "words", 4 }, { "size", -5 }, { "vibrato", 65 }, { "stack", 70 }, { "room", 50 }, { "echo", 35 } } },
                { "Chopped Up", "Cut into 1/16 pieces.", { { "words", 0 }, { "chop", 90 }, { "robot", 80 }, { "size", 55 } } },
                { "Monk", "Very low humming.", { { "words", 7 }, { "size", -80 }, { "octave", 1 }, { "room", 80 }, { "glide", 150 } } },
                { "Doo Wop Alien", "Bouncy and strange.", { { "words", 6 }, { "size", 60 }, { "letters", 100 }, { "change", 75 } } },
                { "Makes Up Words", "A new language every time.", { { "words", 8 }, { "size", 40 }, { "stack", 60 } } },
            }, { "Controls" }, true, 0 };
        return i;
    }

    void prepare (double rate) override
    {
        for (auto& v : voices) v = {};
        for (int c = 0; c < 2; ++c) { echoes[c].prepare ((int) (rate * 1.6)); dc[c].reset(); }
        rm.prepare (rate); noise = {}; count = stamp = word = 0; lastNote = -1.0f; bend = 0.0f; dice = 77; gate = 1.0f;
    }
    void noteOn (int note, float vel) override { if (count < 32) queue[count++] = { note, vel }; }
    void noteOff (int note) override { for (auto& v : voices) if (v.key == note) v.down = false; for (int k = 0; k < count; ++k) if (queue[k].first == note) queue[k].second = -queue[k].second; }
    void allNotesOff() override { for (auto& v : voices) v.down = false; }
    void pitchBend (float st) override { bend = st; }

    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        for (int k = 0; k < count; ++k) start (queue[k].first, queue[k].second, v);
        count = 0;
        const float dt = 1.0f / (float) sr, small = std::exp2 (v[size] / 100.0f * 0.62f), tuned = v[robot] / 100.0f, air = v[breath] / 100.0f, go = v[glide] < 1.0f ? 1.0f : glideFor (sr, v[glide] * 0.35) , strong = v[letters] / 100.0f, st = v[stack] / 100.0f;
        const float walk = 1.0f - std::exp (-(float) n * dt / (0.075f * std::pow (0.2f, v[change] / 50.0f - 1.0f) * 0.55f));
        std::fill (l, l + n, 0.0f); std::fill (r, r + n, 0.0f);
        for (auto& x : voices)
        {
            if (! x.on) continue;
            // Which mouth shape now: starts on the letter, then the vowel, then sometimes a second vowel.
            const auto& w = kWords[(size_t) x.word]; const float t1 = 0.05f + 0.03f * (float) (w.letter == 'n' || w.letter == 'm' || w.letter == 'l'), t2 = lerp (0.5f, 0.1f, v[change] / 100.0f);
            const int shape = x.age > t1 + t2 && w.second >= 0 ? w.second : w.first;
            const bool hum = w.letter == 'm' && (w.first == 5 || x.age < t1), nasal = hum || ((w.letter == 'n') && x.age < t1);
            const float ease = x.age < t1 ? 0.5f : walk;
            for (int k = 0; k < kMouth; ++k)
            {
                const auto& m = kMouths[(size_t) (nasal ? 5 : shape)]; x.hz[k] += (m.hz[k] * small - x.hz[k]) * (x.age <= 0.0f ? 1.0f : ease); x.loud[k] += (m.loud[k] - x.loud[k]) * (x.age <= 0.0f ? 1.0f : ease);
                const float f = std::min ((float) sr * 0.42f, x.hz[k]), q = (k == 0 ? 7.0f : k == 1 ? 11.0f : 14.0f); for (int c = 0; c < 2; ++c) x.f[c][k].set (sr, f, q);
            }
            x.hiss.set (sr, std::min ((float) sr * 0.4f, (w.letter == 's' ? 6500.0f : w.letter == 'h' ? 1500.0f : 2800.0f) * std::sqrt (small)), 1.2f);
            const bool burst = w.letter == 'd' || w.letter == 'b';
            for (int i = 0; i < n; ++i)
            {
                x.pitch += (x.target - x.pitch) * (tuned > 0.9f ? std::max (go, 0.02f) : go);
                const float vib = std::sin (kTau * 5.7f * x.age + (float) x.key) * v[vibrato] / 100.0f * 0.55f * clamp01 ((x.age - 0.18f) * 4.0f) * (1.0f - 0.5f * tuned), rise = -(1.0f - tuned) * 0.8f * std::exp (-x.age * 28.0f);
                x.slow += (noise.next() - x.slow) * 0.002f; const float human = x.slow * 3.0f * (1.0f - tuned), note = x.pitch + vib + rise + human + 12.0f * (v[octave] - 2.0f) + bend;
                const float hz = std::min (2400.0f, noteToHz (note));
                float side[2] {};
                for (int c = 0; c < 3; ++c)
                {
                    if (c > 0 && st < 0.01f) break;
                    const float inc = hz * (c == 0 ? 1.0f : c == 1 ? 1.0f + 0.009f * st : 1.0f - 0.008f * st) * dt; x.p[c] = wrapF (x.p[c] + inc);
                    // The throat: opens slowly, snaps shut. The snap is what makes it bright.
                    const float open = 0.62f, u = x.p[c]; float y = u < open ? std::sin (kPi * u / open) * (u / open) : 0.0f; y = (y - 0.31f) * (1.0f - tuned * 0.55f) + 0.5f * tuned * sawWave (u, inc);
                    const float edge = y - x.was[c] * 0.96f; x.was[c] = y;
                    const float s = y * 0.35f + edge * juce::jlimit (0.6f, 14.0f, 0.09f / (inc + 0.0015f)) * 0.25f;
                    if (c == 0) { side[0] += s; side[1] += s; } else side[c - 1] += s * st * 0.9f;
                }
                const float nz = noise.next(), want = x.down ? 1.0f : 0.0f, closed = burst && x.age < 0.03f ? 0.0f : 1.0f;
                x.env += (want * closed - x.env) * (want > 0.5f ? (burst ? 0.02f : 0.004f) : 0.0012f * 48000.0f / (float) sr);
                const float letterAir = x.hiss.bandpass (nz) * strong * (w.letter == 'h' || w.letter == 's' ? 0.9f * std::exp (-x.age * 22.0f) : burst ? 1.4f * std::exp (-std::abs (x.age - 0.03f) * 190.0f) : w.letter == 'y' ? 0.2f * std::exp (-x.age * 30.0f) : 0.0f);
                float o[2];
                for (int c = 0; c < 2; ++c)
                {
                    const float in = side[c] * (1.0f - 0.5f * air) + nz * air * 0.35f * (0.4f + 0.6f * (x.p[0] < 0.6f ? 1.0f : 0.3f)); float y = 0.0f;
                    for (int k = 0; k < kMouth; ++k) y += x.f[c][k].bandpass (in) * x.loud[k];
                    o[c] = (y * 1.25f + in * 0.03f) * x.env * (nasal ? 0.55f + 0.45f * (1.0f - strong) : 1.0f);
                }
                l[i] += (o[0] + letterAir) * x.vel * 3.4f; r[i] += (o[1] + letterAir) * x.vel * 3.4f; x.age += dt;
            }
            if (! x.down && x.env < 0.0004f) x.on = false;
        }
        const float gap = (float) std::min (1.5 * sr, 0.75 / t.beatsPerSample), e = v[echo] / 100.0f, wet = v[room] / 100.0f, cut = v[chop] / 100.0f;
        for (int i = 0; i < n; ++i)
        {
            const float step = (float) wrap1 ((t.ppq + t.beatsPerSample * i) * 4.0), g = 1.0f - cut * (step < 0.52f ? 0.0f : 1.0f); gate += (g - gate) * 0.01f;
            float a = std::tanh (dc[0].process (l[i]) * gate), b = std::tanh (dc[1].process (r[i]) * gate);
            const float e0 = echoes[0].read (gap), e1 = echoes[1].read (gap); echoes[0].push (0.5f * (a + b) + e1 * 0.45f); echoes[1].push (e0 * 0.8f);
            a += e0 * e * 0.6f; b += e1 * e * 0.6f; float ra, rb; rm.process (a * wet, b * wet, 2.2f, 0.7f, 0.6f, ra, rb);
            l[i] = softCeiling (a + ra * 1.3f); r[i] = softCeiling (b + rb * 1.3f);
        }
    }

private:
    struct Mouth { float hz[kMouth], loud[kMouth]; };
    static constexpr std::array<Mouth, 7> kMouths { {
        { { 800, 1250, 2800, 3700, 4900 }, { 1.0f, 0.75f, 0.35f, 0.25f, 0.12f } },     // ah
        { { 330, 850, 2500, 3500, 4600 }, { 1.0f, 0.35f, 0.08f, 0.06f, 0.03f } },      // ooh
        { { 520, 900, 2600, 3500, 4600 }, { 1.0f, 0.6f, 0.15f, 0.12f, 0.06f } },       // oh
        { { 560, 1950, 2750, 3700, 4900 }, { 1.0f, 0.6f, 0.4f, 0.25f, 0.12f } },       // eh
        { { 310, 2450, 3200, 3900, 5000 }, { 1.0f, 0.45f, 0.45f, 0.3f, 0.12f } },      // ee
        { { 260, 1100, 2300, 3300, 4400 }, { 1.0f, 0.12f, 0.06f, 0.03f, 0.01f } },     // mm
        { { 700, 1750, 2600, 3600, 4800 }, { 1.0f, 0.7f, 0.4f, 0.25f, 0.12f } },       // a as in cat
    } };
    struct Word { char letter; int first, second; };
    static constexpr std::array<Word, 13> kWords { { { 0, 0, -1 }, { 0, 1, -1 }, { 'n', 0, -1 }, { 'h', 3, 4 }, { 0, 2, -1 }, { 'y', 3, 0 }, { 'l', 0, -1 }, { 'd', 4, -1 }, { 'd', 0, -1 }, { 'd', 1, -1 }, { 'b', 6, -1 }, { 'm', 5, -1 }, { 's', 2, 1 } } };

    struct Voice { bool on = false, down = false; int key = -1, word = 0, stamp = 0; float vel = 1, env = 0, age = 0, pitch = 60, target = 60, slow = 0, p[3] {}, was[3] {}, hz[kMouth] {}, loud[kMouth] {}; Filter f[2][kMouth], hiss; };

    void start (int key, float vel, const float* v)
    {
        static const std::array<int, 4> lines[] = { { 0, 0, 0, 0 }, { 1, 1, 1, 1 }, { 2, 2, 2, 2 }, { 3, 3, 4, 4 }, { 4, 5, 4, 5 }, { 6, 7, 8, 8 }, { 9, 10, 9, 10 }, { 11, 11, 11, 11 } };
        const bool gone = vel < 0.0f; vel = std::abs (vel);
        auto* b = &voices[0]; for (auto& x : voices) { if (! x.on) { b = &x; break; } if (x.stamp < b->stamp) b = &x; }
        int next; if (v[words] > 7.5f) { dice = dice * 1103515245u + 12345u; next = (int) ((dice >> 16) % kWords.size()); } else next = lines[(int) v[words]][(size_t) (word & 3)];
        ++word;
        // Notes pressed together are a chord: they all sing the same word.
        for (auto& x : voices) if (x.on && x.down && x.age < 0.03f) { next = x.word; --word; break; }
        *b = {}; b->on = true; b->down = ! gone; b->key = key; b->word = next; b->vel = 0.35f + 0.65f * vel; b->target = (float) key; b->pitch = v[glide] >= 1.0f && lastNote > 0.0f ? juce::jlimit ((float) key - 12.0f, (float) key + 12.0f, lastNote) : (float) key; b->stamp = ++stamp; lastNote = (float) key;
        for (int k = 0; k < 3; ++k) b->p[k] = 0.3f * (float) k;
    }

    std::array<Voice, kVoices> voices; Delay echoes[2]; Room rm; DcBlock dc[2]; Noise noise; std::pair<int, float> queue[32]; int count = 0, stamp = 0, word = 0; juce::uint32 dice = 77; float lastNote = -1.0f, bend = 0.0f, gate = 1.0f;
};
} // namespace msg::fx
