#pragma once
#include "fx/More.h"

namespace msg::fx
{
// Writes hi hats with rolls. The hardest part of a trap or rage beat, done.
class HatTrick : public Engine
{
public:
    enum { busy, rolls, play, speed, kit, tune, length, openLength, slide, move, swing, human, bright, dirt, room };
    static constexpr int kSteps = 32, kRows = 5;

    static const Info& info()
    {
        static const Info i {
            "Hat Trick", "Writes hi hats with rolls, open hats and pitch slides. Press New hats until it bounces, then drag them into your song.",
            {
                { "busy", "Busy", "How many hats it writes. It leaves your hats alone once you draw your own.", 0, 100, 60, "%" },
                { "rolls", "Rolls", "How many rolls it writes.", 0, 100, 40, "%" },
                choice ("play", "Play", "When they play. You can also play single hats with the keys.", { "With my DAW", "All the time", "Only my keys" }, 0),
                choice ("speed", "Steps", "How long one box is.", { "1/8", "1/16", "1/8 triplet" }, 1),
                choice ("kit", "Hat", "The kind of hat.", { "Clean", "Trap", "Metal", "Sizzle", "Shaker", "Glass", "Robot" }, 1, 0),
                { "tune", "Tune", "Moves the hats up or down.", -12, 12, 0, "st", {}, 1 },
                { "length", "Length", "How long a closed hat rings.", 0, 100, 35, "", {}, 1 },
                { "openlength", "Open length", "How long an open hat rings.", 0, 100, 50, "", {}, 1 },
                { "slide", "Roll slide", "Rolls climb up or fall down in pitch.", -12, 12, 0, "st", {}, 1 },
                { "move", "Around you", "The hats walk from left to right.", 0, 100, 25, "", {}, 1 },
                { "swing", "Swing", "Makes it bounce.", 0, 100, 0, "", {}, 1 },
                { "human", "Human", "Every hat is a little louder or softer.", 0, 100, 40, "", {}, 1 },
                { "bright", "Bright", "Dark or shiny.", 0, 100, 65, "", {}, 1 },
                { "dirt", "Dirt", "Crunchy hats.", 0, 100, 10, "", {}, 1 },
                { "room", "Room", "Puts the hats in a space.", 0, 100, 8, "", {}, 1 },
            },
            {
                { "Trap Rolls", "Two bars with rolls.", {} },
                { "Rage Hats", "Fast and nervous.", { { "busy", 95 }, { "rolls", 75 }, { "kit", 0 }, { "slide", 5 }, { "dirt", 30 } } },
                { "Rave Offbeat", "Open hats between the kicks.", { { "kit", 2 }, { "openlength", 65 }, { "busy", 40 }, { "rolls", 0 }, { "human", 15 } } },
                { "Glass Rain", "High and pretty.", { { "kit", 5 }, { "move", 90 }, { "room", 50 }, { "tune", 4 }, { "length", 60 } } },
                { "Shaker Groove", "Soft and swinging.", { { "kit", 4 }, { "swing", 60 }, { "human", 80 }, { "rolls", 10 }, { "busy", 90 } } },
                { "Broken Printer", "Robots.", { { "kit", 6 }, { "rolls", 100 }, { "slide", -12 }, { "dirt", 60 }, { "move", 70 } } },
            }, { "Hats", "Sound" }, true, 0, 230, 0 };
        return i;
    }
    HatTrick() { write (1, 0.6f, 0.4f, 0); }
    // row: how many times it hits. a: open. b: loud.
    std::array<Step, kSteps> steps; std::atomic<bool> drawn { false }; std::atomic<int> shown { -1 }; std::atomic<double> bpm { 120 };
    static int times (int row) { static const int n[] = { 1, 2, 3, 4, 6 }; return n[juce::jlimit (0, 4, row)]; }
    void write (juce::uint32 seed, float busy_, float rolls_, int kind)
    {
        seedNow = seed; kindNow = kind; busyNow = busy_; rollsNow = rolls_; drawn = false;
        for (int k = 0; k < kSteps; ++k)
        {
            auto& s = steps[(size_t) k]; const int in = k % 16; const float need = in % 4 == 0 ? 0.03f : in % 2 == 0 ? 0.25f : 0.62f; const int same = k >= 16 && in < 12 ? k - 16 : k; const auto q = (juce::uint32) same; const bool on = kind == 2 ? true : dice (seed, q, 1) < 1.0f - need + (busy_ - 0.5f) * 1.1f; s.row = on ? 0 : -1; s.a = false; s.b = in % 4 == 0;
            if (kind == 2) { s.a = in % 4 == 2; s.b = s.a.load(); if (in % 4 == 0 && busy_ < 0.5f) s.row = -1; continue; }
            if (on && dice (seed, (juce::uint32) k, 2) < rolls_ * (in >= 12 || in == 6 || in == 7 ? 0.55f : 0.14f)) s.row = 1 + (int) (dice (seed, (juce::uint32) k, 3) * 3.99f);
            if (on && s.row == 0 && in % 4 == 2 && dice (seed, q, 4) < 0.14f) s.a = true;
        }
    }
    void presetChosen (int k) override { static const float b[6][2] = { { 0.6f, 0.4f }, { 0.95f, 0.75f }, { 0.4f, 0 }, { 0.6f, 0.4f }, { 0.9f, 0.1f }, { 0.6f, 1.0f } }; const int q = juce::jlimit (0, 5, k); write ((juce::uint32) q * 31 + 1, b[q][0], b[q][1], q); }
    void surprise (juce::Random& g) override { write ((juce::uint32) g.nextInt (1000000), g.nextFloat(), g.nextFloat(), 0); }

    void prepare (double rate) override { os.prepare(); rm.prepare (rate); noise = {}; for (auto& h : hats) h = {}; last = -1; count = 0; waiting = {}; at = 0; queued = 0; for (auto& f : hp) f.reset(); stepNow = -1; walk = 0; }
    int latency() const override { return os.latency(); }
    void noteOn (int n, float vel) override { waiting.add (n, vel); }

    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        bpm.store (t.bpm, std::memory_order_relaxed); if (! drawn && (std::abs (v[busy] / 100.0f - busyNow) > 0.002f || std::abs (v[rolls] / 100.0f - rollsNow) > 0.002f)) write (seedNow, v[busy] / 100.0f, v[rolls] / 100.0f, kindNow); static const double sizes[] = { 0.5, 0.25, 1.0 / 3.0 }; const double size = sizes[(int) v[speed]]; const int mode = (int) v[play]; const bool run = mode == 1 || (mode == 0 && t.playing); if (! run) { last = -1; shown = -1; queued = 0; }
        for (int k = 0; k < waiting.count; ++k) hit (waiting.on[k].vel, (float) (waiting.on[k].note - 60), waiting.on[k].note % 12 == 10, v);
        waiting.count = 0;
        struct H { float base, tone, noise, fall, bell; }; static const H hs[] = { { 540, 0.45f, 0.75f, 0.035f, 0 }, { 420, 0.35f, 0.85f, 0.028f, 0 }, { 330, 0.95f, 0.35f, 0.060f, 0.2f }, { 480, 0.35f, 1.0f, 0.085f, 0 }, { 0, 0.0f, 1.0f, 0.045f, 0 }, { 2100, 0.9f, 0.12f, 0.130f, 1 }, { 180, 1.0f, 0.1f, 0.030f, 0.5f } }; const int kind = (int) v[kit]; const auto& q = hs[kind];
        const float dt = 1.0f / (float) sr, br = v[bright] / 100.0f, closed = q.fall * std::pow (9.0f, v[length] / 100.0f - 0.35f), open = 0.09f + 0.75f * std::pow (v[openLength] / 100.0f, 1.6f); static const float ratio[] = { 1, 1.342f, 1.2312f, 1.6532f, 1.9523f, 2.1523f }; for (auto& f : hp) f.set (sr, (kind == 4 ? 4200.0f : kind == 5 ? 1500.0f : kind == 6 ? 2500.0f : 5600.0f) * (0.6f + 0.8f * br), 0.8f);
        for (int i = 0; i < n; ++i)
        {
            if (run)
            {
                const double b = t.ppq + t.beatsPerSample * i, pos = b / size, pair = std::floor (pos * 0.5 + 1e-7) * 2, in = pos - pair, mid = 1.0 + 0.34 * v[swing] / 100.0; const auto k = (juce::int64) pair + (in >= mid ? 1 : 0);
                if (k != last) { last = k; const int s = modTo (k, kSteps); stepNow = s; shown.store (s, std::memory_order_relaxed); const auto& x = steps[(size_t) s]; if (x.row >= 0) { queued = many = times (x.row); gap = (int) (size / t.beatsPerSample / many); left = 0; isOpen = x.a; loud = x.b ? 1.0f : 0.68f; } else queued = 0; }
                if (queued > 0 && --left <= 0) { const int g = many - queued; --queued; left = gap; hit (loud * (many > 1 ? 0.72f + 0.28f * (float) g / (float) many : 1.0f) * (1.0f - 0.45f * v[human] / 100.0f * dice ((juce::uint32) stepNow, (juce::uint32) g, 8)), many > 1 ? v[slide] * (float) g / (float) (many - 1) : 0.0f, isOpen, v); }
            }
            float a = 0, b = 0; const float nz = noise.next();
            for (auto& h : hats) if (h.on)
            {
                const float len = h.open ? open : closed, e = std::exp (-h.age / len) * (h.cut ? h.gone : 1.0f); if (h.cut) h.gone *= 0.992f; float x = 0; const float f = q.base * h.pitch; if (q.tone > 0) for (int k = 0; k < 6; ++k) { h.p[k] = wrapF (h.p[k] + std::min (0.48f, f * ratio[k] * (q.bell > 0.9f ? 1.7f : 1.0f) * dt)); x += q.bell > 0.9f ? std::sin (kTau * h.p[k]) * std::exp (-h.age * 5.0f * (float) k) : h.p[k] < 0.5f ? 1.0f : -1.0f; }
                const float s = (x * q.tone * 0.22f + nz * q.noise * 0.8f + (h.age < 0.0012f ? nz * 0.8f : 0.0f)) * e * h.vel * (kind == 4 ? clamp01 (h.age * 160.0f) : 1.0f); a += s * std::min (1.0f, 1.0f - h.pan); b += s * std::min (1.0f, 1.0f + h.pan); h.age += dt; if (e < 0.0004f) h.on = false;
            }
            l[i] = hp[0].highpass (a); r[i] = hp[1].highpass (b);
        }
        const float d = v[dirt] / 100.0f, drive = 1.0f + 14.0f * d * d, trim = 0.75f / std::pow (drive, 0.4f), wet = v[room] / 100.0f; os.process (l, r, n, [=] (float x, int) { return std::tanh (x * drive) * trim; });
        for (int i = 0; i < n; ++i) { float ra, rb; rm.process (l[i] * wet, r[i] * wet, 1.0f, 0.4f, 0.9f, ra, rb); l[i] = softCeiling (l[i] + ra); r[i] = softCeiling (r[i] + rb); }
    }
    void save (juce::ValueTree& t) override { t.setProperty ("steps", writeSteps (steps), nullptr); t.setProperty ("drawn", drawn.load(), nullptr); t.setProperty ("seed", (int) seedNow.load(), nullptr); t.setProperty ("kind", kindNow.load(), nullptr); t.setProperty ("busy", busyNow.load(), nullptr); t.setProperty ("rolls", rollsNow.load(), nullptr); }
    void load (const juce::ValueTree& t) override { if (! t.hasProperty ("steps")) return; seedNow = (juce::uint32) (int) t["seed"]; kindNow = (int) t["kind"]; busyNow = (float) t["busy"]; rollsNow = (float) t["rolls"]; drawn = (bool) t["drawn"]; readSteps (steps, t["steps"].toString(), kRows); }
    juce::MidiFile midi (const std::vector<float>& v) const
    {
        static const double sizes[] = { 0.5, 0.25, 1.0 / 3.0 }; const double size = sizes[(int) v[speed]] * 960; juce::MidiMessageSequence s;
        for (int k = 0; k < kSteps; ++k) { const auto& x = steps[(size_t) k]; if (x.row < 0) continue; const int m = times (x.row); for (int g = 0; g < m; ++g) { const double at_ = (k + (k & 1 ? 0.34 * v[swing] / 100.0 : 0.0)) * size + g * size / m; s.addEvent (juce::MidiMessage::noteOn (1, x.a ? 46 : 42, (juce::uint8) (x.b ? 115 : 78)), at_); s.addEvent (juce::MidiMessage::noteOff (1, x.a ? 46 : 42), at_ + size / m * 0.8); } }
        s.addEvent (juce::MidiMessage::endOfTrack(), size * kSteps); s.updateMatchedPairs(); juce::MidiFile f; f.setTicksPerQuarterNote (960); f.addTrack (s); return f;
    }
    std::unique_ptr<juce::Component> createExtra (FxProcessor& p) override { return std::make_unique<Panel> (*this, p); }
private:
    struct Hat { bool on = false, open = false, cut = false; float age = 0, vel = 1, pitch = 1, pan = 0, gone = 1, p[6] {}; };
    void hit (float vel, float st, bool open, const float* v) { for (auto& h : hats) h.cut = true; auto& h = hats[(size_t) at]; at = (at + 1) % (int) hats.size(); h = {}; h.on = true; h.open = open; h.vel = vel; h.pitch = std::exp2 ((v[tune] + st) / 12.0f); ++count; h.pan = std::sin ((float) count * 0.7f) * v[move] / 100.0f; for (int k = 0; k < 6; ++k) h.p[k] = 0.13f * (float) k; }
    class Panel : public juce::Component
    {
    public:
        Panel (HatTrick& e, FxProcessor& p) : board (kSteps, kRows, e.shown),
            midiButton ("Drag MIDI", "The hats as notes. Works with every drum kit.", [&e, &p] { auto m = e.midi (valuesOf (p)); return writeMidiFile (m, dragFile ("Hat Trick.mid")); }),
            wavButton ("Drag audio", "The hats as sound.", [&e, &p] { HatTrick copy; juce::ValueTree t ("t"); e.save (t); copy.load (t); auto v = valuesOf (p); v[play] = 1; static const double len[] = { 16.0, 8.0, 32.0 / 3.0 }; return writeWavFile (renderEngine (copy, v, e.bpm.load(), len[(int) v[speed]]), 48000.0, dragFile ("Hat Trick " + juce::String (juce::roundToInt (e.bpm.load())) + " bpm.wav")); })
        {
            board.nameWidth = 70; board.get = [&e] (int k) { return e.steps[(size_t) k].row.load(); }; board.set = [&e] (int k, int q) { e.drawn = true; e.steps[(size_t) k].row = q; }; board.rowName = [] (int q) { return q == 0 ? juce::String ("One hat") : "Roll of " + juce::String (times (q)); };
            board.extras = { { "Open", [&e] (int k) { return e.steps[(size_t) k].a.load(); }, [&e] (int k) { e.drawn = true; e.steps[(size_t) k].a = ! e.steps[(size_t) k].a; } }, { "Loud", [&e] (int k) { return e.steps[(size_t) k].b.load(); }, [&e] (int k) { e.drawn = true; e.steps[(size_t) k].b = ! e.steps[(size_t) k].b; } } };
            fresh.setTooltip ("Writes new hats."); fresh.onClick = [&e, &p] { e.write ((juce::uint32) juce::Random::getSystemRandom().nextInt (1000000), getControl (p, "busy") / 100.0f, getControl (p, "rolls") / 100.0f, 0); }; for (auto* c : std::initializer_list<juce::Component*> { &board, &fresh, &midiButton, &wavButton }) addAndMakeVisible (c);
        }
        void resized() override { auto r = getLocalBounds().withTrimmedRight (4); layRow (r.removeFromBottom (34), { &fresh, &midiButton, &wavButton }, 10); r.removeFromBottom (6); board.setBounds (r); }
    private:
        StepBoard board; juce::TextButton fresh { "New hats" }; DragButton midiButton, wavButton;
    };
    std::atomic<juce::uint32> seedNow { 1 }; std::atomic<int> kindNow { 0 }; std::atomic<float> busyNow { 0.6f }, rollsNow { 0.4f };
    std::array<Hat, 8> hats; Oversampled os; Room rm; Noise noise; Filter hp[2]; Waiting waiting; juce::int64 last = -1; int count = 0, at = 0, queued = 0, many = 1, gap = 100, left = 0, stepNow = 0; bool isOpen = false; float loud = 1, walk = 0;
};
} // namespace msg::fx
