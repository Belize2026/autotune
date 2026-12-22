#pragma once
#include "fx/Parts.h"

namespace msg::fx
{
// Gives anything a mouth.
class SayAh : public Engine
{
public:
    enum { talk, says, move, speed, size, sharp, dirt, jaw, wide };
    static constexpr int kMouth = 4;

    static const Info& info()
    {
        static const Info i {
            "Say Ah", "Gives any sound a mouth. Synths say yeah, basses say wow and drums say oi, all in time with your song.",
            {
                { "talk", "Talk", "How much the sound turns into a mouth.", 0, 100, 80, "%" },
                choice ("says", "It says", "The word it repeats.", { "Ah oh", "Yeah", "Wow", "Yoi yoi", "Ee ah oo", "Uh", "Random" }, 1),
                choice ("move", "Moves", "What makes the mouth move.", { "In time", "When it gets loud", "Only the Jaw knob" }, 0),
                choice ("speed", "Speed", "How long one word takes.", { "1/16", "1/8", "1/4", "1/2", "1 bar" }, 2),
                { "size", "Mouth size", "Left is a giant, right is a mouse.", -100, 100, 0 },
                { "sharp", "Clear", "Low is a mumble, high is very clear.", 0, 100, 60 },
                { "dirt", "Dirt", "Gives the mouth more to chew on. Turn up for soft sounds.", 0, 100, 25 },
                { "jaw", "Jaw", "Moves the mouth by hand. Good to automate.", 0, 100, 0 },
                { "wide", "Two mouths", "Left and right speak at slightly different times.", 0, 100, 25 },
            },
            {
                { "Yeah Synth", "For leads and chords.", {} },
                { "Wow Bass", "A talking bass.", { { "says", 2 }, { "speed", 1 }, { "dirt", 60 }, { "size", -25 }, { "wide", 0 } } },
                { "Talking Drums", "Follows how loud you play.", { { "move", 1 }, { "says", 3 }, { "dirt", 40 }, { "sharp", 80 } } },
                { "Slow Alien Choir", "A pad that sings.", { { "says", 4 }, { "speed", 4 }, { "size", 30 }, { "wide", 90 }, { "sharp", 70 } } },
                { "Tiny Mouth", "Fast and squeaky.", { { "size", 90 }, { "speed", 0 }, { "says", 0 }, { "dirt", 50 } } },
                { "Lost Language", "New words all the time.", { { "says", 6 }, { "speed", 1 }, { "wide", 50 } } },
            } };
        return i;
    }

    void prepare (double rate) override { for (int c = 0; c < 2; ++c) { for (auto& f : f_[c]) f.reset(); for (int k = 0; k < kMouth; ++k) { hz[c][k] = mouths()[0].hz[k]; g[c][k] = mouths()[0].loud[k]; } } env.setup (rate, 4.0f, 90.0f); env.reset(); os.prepare(); in.setup (rate, 30.0f, 250.0f); out.setup (rate, 30.0f, 250.0f); in.reset(); out.reset(); gain = 1.0f; }
    int latency() const override { return os.latency(); }

    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        static const double lens[] = { 0.25, 0.5, 1.0, 2.0, 4.0 }; const float d = v[dirt] / 100.0f, drive = 1.0f + d * d * 30.0f, trim = 1.0f / std::pow (drive, 0.6f), deep = v[talk] / 100.0f; float dry[2][kChunk], before[kChunk];
        for (int i = 0; i < n; ++i) before[i] = 0.5f * (l[i] * l[i] + r[i] * r[i]);
        os.process (l, r, n, [=] (float s, int) { return d > 0.005f ? std::tanh (s * drive) * trim : s; });
        std::copy (l, l + n, dry[0]); std::copy (r, r + n, dry[1]);
        float level = 0.0f; for (int i = 0; i < n; ++i) level = env.process (std::max (std::abs (l[i]), std::abs (r[i])));
        const float small = std::exp2 (v[size] / 100.0f * 0.75f), q = 2.0f + 11.0f * v[sharp] / 100.0f;
        for (int c = 0; c < 2; ++c)
        {
            const double pos = t.ppq / lens[(int) v[speed]] - (c == 1 ? 0.22 * v[wide] / 100.0 : 0.0), whole = std::floor (pos); float x = (int) v[move] == 0 ? (float) (pos - whole) : (int) v[move] == 1 ? clamp01 (level * 2.6f - (c == 1 ? 0.1f * v[wide] / 100.0f : 0.0f)) : 0.0f; x = clamp01 (x + v[jaw] / 100.0f * (c == 1 ? 1.0f - 0.2f * v[wide] / 100.0f : 1.0f));
            const Mouth m = shape ((int) v[says], x, (juce::int64) whole);
            for (int k = 0; k < kMouth; ++k) { hz[c][k] += (m.hz[k] * small - hz[c][k]) * 0.12f; g[c][k] += (m.loud[k] - g[c][k]) * 0.12f; f_[c][k].set (sr, std::min ((float) sr * 0.42f, hz[c][k]), q * (k == 0 ? 0.7f : 1.0f)); }
        }
        float* io[2] = { l, r };
        for (int i = 0; i < n; ++i)
        {
            float y[2]; for (int c = 0; c < 2; ++c) { float s = 0.0f; for (int k = 0; k < kMouth; ++k) s += f_[c][k].bandpass (io[c][i]) * g[c][k]; y[c] = s * 1.6f + io[c][i] * 0.05f; }
            const float p = in.process (before[i]), o = out.process (0.5f * (y[0] * y[0] + y[1] * y[1])); gain += (juce::jlimit (0.3f, 5.0f, std::sqrt ((p + 1.0e-7f) / (o + 1.0e-7f))) - gain) * 0.0008f;
            for (int c = 0; c < 2; ++c) io[c][i] = softCeiling (lerp (dry[c][i], y[c] * gain, deep));
        }
    }
private:
    struct Mouth { float hz[kMouth], loud[kMouth]; };
    static const std::array<Mouth, 7>& mouths()
    {   // ah, oh, oo, ee, eh, uh, r
        static const std::array<Mouth, 7> m { { { { 760, 1200, 2700, 3700 }, { 1.0f, 0.8f, 0.4f, 0.2f } }, { { 500, 880, 2600, 3500 }, { 1.0f, 0.7f, 0.15f, 0.1f } }, { { 320, 780, 2300, 3300 }, { 1.0f, 0.4f, 0.08f, 0.05f } }, { { 290, 2350, 3050, 3800 }, { 1.0f, 0.8f, 0.6f, 0.3f } }, { { 560, 1850, 2600, 3700 }, { 1.0f, 0.8f, 0.45f, 0.2f } }, { { 620, 1050, 2500, 3500 }, { 1.0f, 0.6f, 0.2f, 0.1f } }, { { 420, 1200, 1650, 3300 }, { 1.0f, 0.7f, 0.5f, 0.1f } } } }; return m;
    }
    static Mouth shape (int word, float x, juce::int64 turn)
    {
        static const int words[6][4] = { { 0, 0, 1, 1 }, { 3, 4, 0, 5 }, { 2, 0, 0, 2 }, { 3, 1, 1, 3 }, { 3, 0, 0, 2 }, { 5, 5, 5, 1 } }; int w[4];
        if (word < 6) std::copy (words[word], words[word] + 4, w); else for (int k = 0; k < 4; ++k) { juce::uint32 d = (juce::uint32) (turn * 37 + k * 11 + 5) * 2654435761u; w[k] = (int) ((d >> 13) % 7u); }
        const float p = x * 3.0f; const int a = std::min (2, (int) p); const float f = p - (float) a; Mouth m; const auto &p0 = mouths()[(size_t) w[a]], &p1 = mouths()[(size_t) w[a + 1]]; for (int k = 0; k < kMouth; ++k) { m.hz[k] = p0.hz[k] * std::pow (p1.hz[k] / p0.hz[k], f); m.loud[k] = lerp (p0.loud[k], p1.loud[k], f); } return m;
    }
    Filter f_[2][kMouth]; Envelope env, in, out; Oversampled os; float hz[2][kMouth] {}, g[2][kMouth] {}, gain = 1.0f;
};
} // namespace msg::fx
