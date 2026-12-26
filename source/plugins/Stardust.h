#pragma once
#include "fx/More.h"
#include "plugins/FakeSinger.h"

namespace msg::fx
{
// Turns any sound into a cloud of tiny pieces that you can play.
class Stardust : public Engine
{
public:
    enum { cloud, place, drift, spray, grain, sparkle, back, detune, attack, release, tone, tune, room, echo };
    static constexpr int kKeys = 8, kGrains = 96;

    static const Info& info()
    {
        static const Info i {
            "Stardust", "Drop in any sound and it turns into a cloud you can play. A voice becomes a choir, a guitar becomes the sky.",
            {
                { "cloud", "Thick", "Left you hear single pieces. Right they melt together.", 0, 100, 70, "%" },
                { "place", "Place", "Which part of the sound you hear. You can also click on the picture.", 0, 100, 30, "%" },
                { "drift", "Moving", "The place walks through the sound by itself. Left walks backwards.", -100, 100, 15 },
                { "spray", "Spread", "How far around the place the pieces come from.", 0, 100, 15 },
                { "grain", "Piece size", "Tiny pieces buzz. Big pieces sound like the real thing.", 10, 500, 160, "ms", {}, 1 },
                { "sparkle", "Sparkle", "Some pieces play one octave higher.", 0, 100, 25, "", {}, 1 },
                { "back", "Backwards", "How many pieces play in reverse.", 0, 100, 30, "", {}, 1 },
                { "detune", "Out of tune", "Every piece is a little off, like a big choir.", 0, 100, 20, "", {}, 1 },
                { "attack", "Fade in", "How slowly each note starts.", 2, 4000, 250, "ms", {}, 1 },
                { "release", "Fade out", "How long it stays after you let go.", 20, 8000, 1500, "ms", {}, 1 },
                { "tone", "Tone", "Dark or bright.", 0, 100, 75, "", {}, 1 },
                onOff ("tune", "Tune it for me", "Listens to your sound and makes it fit the keys. Turn off for drums and noise.", true),
                { "room", "Space", "How big the sky is.", 0, 100, 50, "", {}, 1 },
                { "echo", "Echo", "A bouncing echo in time with your song.", 0, 100, 15, "", {}, 1 },
            },
            {
                { "Choir Of Dust", "Soft and slow.", {} },
                { "Frozen Moment", "One moment held for ever.", { { "drift", 0 }, { "spray", 3 }, { "cloud", 90 }, { "sparkle", 10 }, { "back", 50 } } },
                { "Broken Radio", "Small pieces with holes.", { { "cloud", 20 }, { "grain", 45 }, { "spray", 100 }, { "back", 60 }, { "detune", 50 }, { "attack", 5 }, { "release", 400 }, { "echo", 45 } } },
                { "Angel Machine", "High and shiny.", { { "sparkle", 90 }, { "tone", 100 }, { "room", 85 }, { "grain", 260 } } },
                { "Buzzing Swarm", "Tiny pieces make their own tone.", { { "grain", 14 }, { "cloud", 100 }, { "spray", 40 }, { "attack", 10 }, { "room", 20 }, { "drift", 40 }, { "output", 3 } } },
                { "Rewind Dream", "Walks backwards through your sound.", { { "drift", -60 }, { "back", 100 }, { "grain", 300 }, { "place", 80 } } },
            }, { "Sound", "Cloud" }, true, 0, 262, 0 };
        return i;
    }
    Stardust() : crate ("Stardust", 60.0, first) {}

    void prepare (double rate) override { for (auto& k : keys) k = {}; for (auto& g : grains) g.on = false; space.prepare (rate); noise = {}; waiting = {}; count = 0; bend = 0; lp[0].reset(); lp[1].reset(); head = -1; }
    void noteOn (int note, float vel) override { waiting.add (note, vel); }
    void noteOff (int note) override { for (auto& k : keys) if (k.note == note) k.down = false; for (int k = 0; k < waiting.count; ++k) if (waiting.on[k].note == note) waiting.on[k].vel = 0; }
    void allNotesOff() override { for (auto& k : keys) k.down = false; }
    void pitchBend (float st) override { bend = st; }

    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        const auto* s = crate.use(); if (s != playing) { playing = s; for (auto& g : grains) g.on = false; }
        for (int k = 0; k < waiting.count; ++k) if (waiting.on[k].vel > 0) { auto* b = &keys[0]; for (auto& q : keys) { if (q.note == waiting.on[k].note) { b = &q; break; } if (q.note < 0 || q.gain < b->gain) b = &q; } const float g = b->note == waiting.on[k].note ? b->gain : 0; *b = {}; b->note = waiting.on[k].note; b->down = true; b->vel = 0.4f + 0.6f * waiting.on[k].vel; b->gain = g; }
        waiting.count = 0; std::fill (l, l + n, 0.0f); std::fill (r, r + n, 0.0f); const int len = s != nullptr ? s->length() : 0; const float dt = 1.0f / (float) sr, thick = v[cloud] / 100.0f, over = 1.0f + 15.0f * thick * thick, size = v[grain] * 0.001f, every = size / over, root = v[tune] > 0.5f && s != nullptr && s->tuned ? s->note : 60.0f;
        const float up = 1.0f - std::exp (-(float) n * dt / (v[attack] * 0.0004f)), down = 1.0f - std::exp (-(float) n * dt / (v[release] * 0.00035f)), even = 0.95f / std::pow (over, 0.52f);
        for (auto& k : keys)
        {
            if (k.note < 0) continue;
            k.gain += ((k.down ? 1.0f : 0.0f) - k.gain) * (k.down ? up : down); if (! k.down && k.gain < 0.0005f) { k.note = -1; continue; }
            k.walk += v[drift] / 100.0f * std::abs (v[drift] / 100.0f) * (float) n * dt * 1.5f; k.next -= (float) n * dt;
            if (k.next <= 0 && len > 200)
            {
                k.next += every * (0.7f + 0.6f * noise.next01()); if (k.next < 0) k.next = 0;
                for (auto& g : grains) if (! g.on)
                {
                    const float st = (float) k.note + bend - root + noise.next() * v[detune] / 100.0f * 0.5f + (noise.next01() * 100.0f < v[sparkle] ? 12.0f : 0.0f); g.rate = Crate::kRate / sr * std::exp2 (st / 12.0f); g.left = g.all = std::max (32, (int) (size * (0.8f + 0.4f * noise.next01()) * (float) sr));
                    const double span = g.rate * g.all, at = wrapF (v[place] / 100.0f + k.walk + noise.next() * v[spray] / 100.0f * 0.5f) * std::max (1.0, (double) len - span); g.back = noise.next01() * 100.0f < v[back]; if (g.back) g.rate = -g.rate; g.pos = g.back ? std::min ((double) len - 3, at + span) : at + 1; g.pan = noise.next() * 0.8f; g.key = &k; g.gain = k.vel * even; g.on = true; head = (float) (at / len); break;
                }
            }
        }
        for (auto& g : grains)
        {
            if (! g.on || s == nullptr) continue;
            const float level = g.gain * (g.key->note >= 0 ? g.key->gain : 0.0f), a = level * std::min (1.0f, 1.0f - g.pan), b = level * std::min (1.0f, 1.0f + g.pan); if (g.was < 0) g.was = 1;
            for (int i = 0; i < n; ++i) { const float w = std::sin (kPi * (float) g.left / (float) g.all), q = w * w; l[i] += s->read (0, g.pos) * a * q; r[i] += s->read (1, g.pos) * b * q; g.pos += g.rate; if (--g.left <= 0) { g.on = false; break; } }
        }
        for (int c = 0; c < 2; ++c) lp[c].set (sr, 300.0f * std::pow (60.0f, v[tone] / 100.0f), 0.6f);
        for (int i = 0; i < n; ++i) { l[i] = lp[0].lowpass (l[i]); r[i] = lp[1].lowpass (r[i]); } space.process (l, r, n, v[echo] / 100.0f, v[room] / 100.0f, t, 4.0f); shown.store (head, std::memory_order_relaxed);
    }
    void save (juce::ValueTree& t) override { crate.save (t); }
    void load (const juce::ValueTree& t) override { crate.load (t); }
    std::unique_ptr<juce::Component> createExtra (FxProcessor& p) override { return std::make_unique<Panel> (*this, p); }
    static SoundPtr first() { static const SoundPtr s = [] { FakeSinger f; auto m = madeWith (f, defaultsOf (FakeSinger::info(), { { "words", 4 }, { "echo", 0 }, { "room", 0 }, { "robot", 10 }, { "stack", 25 }, { "vibrato", 35 } }), { { 57, 0.0, 2.4 }, { 57, 2.5, 2.2 } }, 5.0, "Oh yeah"); m->note = 57; m->tuned = true; return m; }(); return s; }
    Crate crate; std::atomic<float> shown { -1.0f };
private:
    struct Key { int note = -1; bool down = false; float vel = 1, gain = 0, walk = 0, next = 0; };
    struct Grain { bool on = false, back = false; double pos = 0, rate = 1; int left = 0, all = 1; float pan = 0, gain = 1, was = 0; const Key* key = nullptr; };
    class Panel : public juce::Component, private juce::Timer
    {
    public:
        Panel (Stardust& e, FxProcessor& p) : engine (e), view (e.crate, p, "place") { addAndMakeVisible (view); addAndMakeVisible (first_); first_.setTooltip ("Goes back to the sound it started with."); first_.onClick = [this] { engine.crate.startAgain(); }; startTimerHz (25); }
        void resized() override { auto r = getLocalBounds().withTrimmedRight (4); first_.setBounds (r.removeFromBottom (32).removeFromRight (180)); r.removeFromBottom (8); view.setBounds (r); }
    private:
        void timerCallback() override { view.heads = { engine.shown.load() }; if (++ticks % 25 == 0) engine.crate.tidyUp(); view.repaint(); }
        Stardust& engine; SoundView view; juce::TextButton first_ { "First sound" }; int ticks = 0;
    };
    std::array<Key, kKeys> keys; std::array<Grain, kGrains> grains; Space space; Noise noise; Waiting waiting; Filter lp[2]; const Sound* playing = nullptr; int count = 0; float bend = 0, head = -1;
};
} // namespace msg::fx
