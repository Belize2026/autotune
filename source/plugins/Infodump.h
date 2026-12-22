#pragma once
#include "fx/Stretch.h"

namespace msg::fx
{
// Listens to a piece of your song, then says all of it again much faster, over and over.
class Infodump : public Engine
{
public:
    enum { speed, length, when, pitch, skip, layers };
    static const Info& info()
    {
        static const Info i {
            "Infodump", "So much to say and no time to breathe. It takes what you just said and pours it out again, super fast.",
            {
                { "speed", "Excited", "How fast it talks.", 0, 100, 45 },
                choice ("length", "It listens for", "How much it hears before it starts to talk.", { "1/2 beat", "1 beat", "2 beats", "1 bar", "2 bars" }, 2),
                choice ("when", "It talks", "The rest of the time you hear your own sound.", { "All the time", "Every other time", "Every fourth time" }, 1),
                { "pitch", "Voice goes up", "Faster also means higher, like a tape.", 0, 100, 0 },
                { "skip", "No breathing", "Cuts out the gaps between words.", 0, 100, 50 },
                { "layers", "Thoughts on top", "More trains of thought, left and right.", 0, 100, 20 },
            },
            {
                { "Fun Fact", "Fast, then normal, then fast.", {} },
                { "Did You Know", "A quick burst at the end of every four.", { { "when", 2 }, { "length", 1 }, { "speed", 60 } } },
                { "Can Not Stop", "It never lets you finish.", { { "when", 0 }, { "speed", 55 }, { "layers", 45 }, { "skip", 80 } } },
                { "Chipmunk Facts", "Small, fast and happy.", { { "pitch", 100 }, { "speed", 40 }, { "layers", 0 } } },
                { "Ten Things At Once", "Everyone in your head talks.", { { "layers", 100 }, { "speed", 75 }, { "when", 0 }, { "length", 3 }, { "skip", 100 } } },
                { "Glitch Fill", "Tiny and very fast. Good on drums.", { { "length", 0 }, { "speed", 100 }, { "when", 2 }, { "skip", 0 }, { "layers", 0 } } },
            } };
        return i;
    }
    void prepare (double rate) override { for (auto& d : mem) d.prepare ((int) (rate * 22.0)); for (auto& s : voice) s.prepare (rate); loud.setup (rate, 1.0f, 30.0f); loud.reset(); last = -1; talk = 0; levels.fill (0); part = -1; most = 0; order.fill (0); parts = kParts; ready = false; }
    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        static const double lens[] = { 0.5, 1, 2, 4, 8 }; const double beats = lens[(size_t) v[length]], span = beats / t.beatsPerSample, fast = std::pow (8.0, v[speed] / 100.0); const float up = (float) std::pow (fast, 0.6 * v[pitch] / 100.0), go = glideFor (sr, 3.0), more = v[layers] / 100.0f; static const int every[] = { 1, 2, 4 }; const int e = every[(size_t) v[when]];
        for (int i = 0; i < n; ++i)
        {
            mem[0].push (l[i]); mem[1].push (r[i]); const double b = (t.ppq + t.beatsPerSample * i) / beats; const auto k = floorTo (b); const double u = b - (double) k; const float big = loud.process (std::max (std::abs (l[i]), std::abs (r[i])));
            if (k != last) { ready = k == last + 1; last = k; listen (v[skip] / 100.0f); for (auto& s : voice) s.restart(); part = -1; levels.fill (0); }
            const auto q = (size_t) std::min (kParts - 1, (int) (u * kParts)); levels[q] = std::max (levels[q], big);
            const bool on = ready && modTo (k, e) == e - 1 && span * 2 < sr * 21.0; talk += ((on ? 1.0f : 0.0f) - talk) * go; float y[2] {};
            if (talk > 0.0005f) for (int c = 0; c < 3; ++c)
            {
                const float g = c == 0 ? 1.0f : more * 0.75f; if (g < 0.01f) break; const double far = wrap1 (u * fast + c * 0.37) * parts; const int w = std::min (parts - 1, (int) far); const double at = (order[(size_t) w] + far - w) / kParts; float a, z; voice[c].read (mem[0], mem[1], (u + 1.0 - at) * span, up * (c == 2 ? 0.75f : c == 1 ? 1.12f : 1.0f), a, z); y[0] += a * g * (c == 2 ? 0.25f : 1.0f); y[1] += z * g * (c == 1 ? 0.25f : 1.0f);
            }
            const float even = 1.0f / (1.0f + 0.35f * more); l[i] = softCeiling (lerp (l[i], y[0] * even, talk)); r[i] = softCeiling (lerp (r[i], y[1] * even, talk));
        }
    }
private:
    static constexpr int kParts = 32;
    // Finds the parts of the last piece with words in them.
    void listen (float much) { float top = 0; for (float q : levels) top = std::max (top, q); parts = 0; for (int q = 0; q < kParts; ++q) if (levels[(size_t) q] >= top * 0.35f * much) order[(size_t) parts++] = q; if (parts < 3) { parts = kParts; for (int q = 0; q < kParts; ++q) order[(size_t) q] = q; } }
    Delay mem[2]; Stretcher voice[3]; Envelope loud; std::array<float, kParts> levels {}; std::array<int, kParts> order {}; int parts = kParts, part = -1; juce::int64 last = -1; float talk = 0, most = 0; bool ready = false;
};
} // namespace msg::fx
