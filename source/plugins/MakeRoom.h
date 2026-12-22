#pragma once
#include "fx/Parts.h"
#include "msg/Theme.h"

namespace msg::fx
{
// The music moves out of the way when the vocal sings. Put one copy on the vocal and one on the music.
class MakeRoom : public Engine
{
public:
    enum { amount, role, group, where, back, low, fast };
    static constexpr int kBands = 6, kSlots = 32;
    static float hzOf (int k) { static const float hz[] = { 220, 500, 1100, 2300, 4600, 9000 }; return hz[k]; }

    // The board every copy in your DAW can see.
    struct Slot { std::atomic<int> used { 0 }, group { -1 }; std::atomic<bool> singing { false }, always { false }; std::atomic<juce::uint32> when { 0 }; std::array<std::atomic<float>, kBands> level {}; };
    static std::array<Slot, kSlots>& board() { static std::array<Slot, kSlots> b; return b; }

    static const Info& info()
    {
        static const Info i {
            "Make Room", "Your music steps back when you sing and comes back when you stop. Put one copy on the vocal and one on the music. They find each other.",
            {
                { "amount", "Make room", "How far the music steps back. Turn this knob on the music copy.", 0, 100, 50, "%" },
                choice ("role", "I am on the", "Tell each copy where it is. The vocal copy does not change your vocal.", { "Music", "Vocal" }, 0),
                choice ("group", "Team", "Copies in the same team hear each other. Use a second team for a second pair.", { "Team 1", "Team 2", "Team 3", "Team 4" }, 0),
                choice ("where", "What moves", "Only the voice area sounds natural. Everything is more obvious.", { "Only what clashes", "The voice area", "Everything" }, 0),
                { "back", "Come back", "How slowly the music returns after you sing.", 40, 1500, 260, "ms" },
                { "low", "Keep the bass", "Leaves the kick and bass alone.", 0, 100, 80 },
                { "fast", "Step back speed", "Low is gentle. High is instant.", 0, 100, 60 },
            },
            {
                { "Natural", "You hear the vocal better, but not why.", {} },
                { "Clear Rap Vocal", "Strong and quick, for fast words.", { { "amount", 75 }, { "back", 120 }, { "fast", 85 } } },
                { "Radio Voice", "Everything drops when you talk.", { { "where", 2 }, { "amount", 85 }, { "back", 900 }, { "low", 0 } } },
                { "Barely There", "A tiny helping hand.", { { "amount", 25 }, { "where", 1 }, { "back", 400 } } },
                { "I Am The Vocal", "Choose this one on your vocal track.", { { "role", 1 } } },
            }, { "Controls" }, false, 0, 0, 0, false };
        return i;
    }

    MakeRoom() { for (int k = 0; k < kSlots; ++k) { int no = 0; if (board()[(size_t) k].used.compare_exchange_strong (no, 1)) { slot = k; auto& s = board()[(size_t) k]; s.group = -1; s.singing = false; s.always = false; for (auto& q : s.level) q = 0.0f; break; } } }
    ~MakeRoom() override { if (slot >= 0) { auto& s = board()[(size_t) slot]; s.group = -1; s.used = 0; } }

    void prepare (double rate) override { for (int k = 0; k < kBands; ++k) { hear[k].reset(); follow[k].setup (rate, 4.0f, 60.0f); follow[k].reset(); mine[k].setup (rate, 20.0f, 200.0f); mine[k].reset(); down[k] = 0.0f; for (int c = 0; c < 2; ++c) bell[c][k].reset(); own[k].reset(); } loud = 0.0f; }

    void process (float* l, float* r, int n, const float* v, const Transport&) override
    {
        const int team = (int) v[group]; const bool vocal = v[role] > 0.5f; const auto now = juce::Time::getMillisecondCounter();
        for (int k = 0; k < kBands; ++k) { hear[k].set (sr, hzOf (k), 0.9f); own[k].set (sr, hzOf (k), 0.9f); }
        if (slot >= 0) board()[(size_t) slot].group.store (vocal ? team : -1, std::memory_order_relaxed);
        if (vocal)
        {
            float e[kBands] {}; for (int i = 0; i < n; ++i) { const float m = 0.5f * (l[i] + r[i]); for (int k = 0; k < kBands; ++k) e[k] = follow[k].process (std::abs (hear[k].bandpass (m))); }
            if (slot >= 0) { auto& s = board()[(size_t) slot]; float all = 0.0f; for (int k = 0; k < kBands; ++k) { s.level[(size_t) k].store (e[k], std::memory_order_relaxed); all += e[k]; } s.when.store (now, std::memory_order_relaxed); state.store (all > 0.008f ? 3 : 2, std::memory_order_relaxed); }
            return;
        }
        float voice[kBands] {}, total = 0.0f; bool found = false;
        for (int s = 0; s < kSlots; ++s) { if (s == slot) continue; auto& o = board()[(size_t) s]; if (o.used.load (std::memory_order_relaxed) == 0 || o.group.load (std::memory_order_relaxed) != team) continue; found = true; if (! o.always.load (std::memory_order_relaxed) && now - o.when.load (std::memory_order_relaxed) > 700) continue; for (int k = 0; k < kBands; ++k) { const float q = o.level[(size_t) k].load (std::memory_order_relaxed); voice[k] = std::max (voice[k], q); } }
        for (float q : voice) total += q;
        const float a = v[amount] / 100.0f, in = glideFor (sr, 90.0 * std::pow (0.02, v[fast] / 100.0)), out = glideFor (sr, v[back]), singing = clamp01 ((gainToDb (total + 1.0e-6f) + 46.0f) / 16.0f), keep = v[low] / 100.0f; const int mode = (int) v[where]; state.store (! found ? 0 : singing > 0.1f ? 4 : 1, std::memory_order_relaxed); deep.store (down[3], std::memory_order_relaxed);
        for (int i = 0; i < n; ++i)
        {
            const float m = 0.5f * (l[i] + r[i]); float x[2] = { l[i], r[i] };
            for (int k = 0; k < kBands; ++k)
            {
                const float me = mine[k].process (std::abs (own[k].bandpass (m)));
                // Where the voice is strong and the music is too, the music steps back the most.
                const float clash = clamp01 (voice[k] / (total * 0.28f + 1.0e-6f)) * clamp01 (0.35f + 0.65f * me / (voice[k] + 0.004f)), area = k == 0 ? 0.35f : k == 5 ? 0.45f : 1.0f, want = singing * a * (mode == 0 ? 13.0f * clash : mode == 1 ? 8.0f * area : 11.0f) * (k == 0 ? 1.0f - 0.8f * keep : 1.0f);
                down[k] += (want - down[k]) * (want > down[k] ? in : out);
            }
            if ((i & 7) == 0) for (int k = 0; k < kBands; ++k) { g[k] = std::pow (10.0f, -down[k] * 0.05f); if (i == 0) for (int c = 0; c < 2; ++c) bell[c][k].set (sr, hzOf (k), 0.9f * std::sqrt (g[k]) + 0.05f); }
            const float all = mode == 2 ? singing * a * (1.0f - keep) * 6.0f : 0.0f; loud += (all - loud) * (all > loud ? in : out); const float ag = loud > 0.001f ? std::pow (10.0f, -loud * 0.05f) : 1.0f;
            for (int c = 0; c < 2; ++c) { for (int k = 0; k < kBands; ++k) x[c] = bell[c][k].bell (x[c], down[k] > 0.003f ? g[k] : 1.0f); x[c] *= ag; } l[i] = x[0]; r[i] = x[1];
        }
    }
    bool draw (juce::Graphics& g_, juce::Rectangle<float> r) override
    {
        static const char* words[] = { "I cannot find a vocal copy yet. Put Make Room on your vocal and choose Vocal.", "Vocal found. Waiting for you to sing.", "I am on the vocal. Waiting for you to sing.", "I hear you. The music copy will move.", "You are singing. The music steps back." }; const int s = state.load();
        g_.setColour (s == 0 ? colours::yellow : s >= 3 ? colours::pink : colours::teal); const auto d = r.removeFromTop (34.0f).withWidth (30.0f).withSizeKeepingCentre (26.0f, 26.0f); g_.fillEllipse (d); g_.setColour (colours::ink); g_.drawEllipse (d, 2.5f); g_.setFont (font (14.0f, true)); if (s == 1 || s == 4) g_.drawText (juce::String (deep.load(), 1) + " dB back", (int) d.getRight() + 10, (int) d.getY(), 140, 26, juce::Justification::centredLeft); g_.drawFittedText (words[s], r.toNearestInt(), juce::Justification::topLeft, 4, 1.0f); return true;
    }
private:
    int slot = -1; Filter hear[kBands], own[kBands], bell[2][kBands]; Envelope follow[kBands], mine[kBands]; float down[kBands] {}, g[kBands] {}, loud = 0.0f; std::atomic<int> state { 0 }; std::atomic<float> deep { 0.0f };
};
} // namespace msg::fx
