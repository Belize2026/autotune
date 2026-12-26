#pragma once
#include "fx/More.h"
#include "plugins/ToyBox.h"

namespace msg::fx
{
// One sound, all the keys. It finds the note of your sound and tunes it for you.
class AnythingKeys : public Engine
{
public:
    enum { punch, from, to, hold, tune, fine, attack, release, tone, open_, twins, glide, vibrato, dirt, echo, room };
    static constexpr int kVoices = 12;

    static const Info& info()
    {
        static const Info i {
            "Anything Keys", "Drop in one sound and play it like a piano. A door, a cat or your own voice. It finds the note and puts it in tune.",
            {
                { "punch", "Punch", "Makes the start of every note jump out.", 0, 100, 30, "%" },
                { "from", "Start", "Where the sound starts. You can also drag across the picture.", 0, 100, 0, "%" },
                { "to", "End", "Where the sound stops.", 0, 100, 100, "%" },
                choice ("hold", "While I hold", "Hold keeps the sound going for as long as you hold the key.", { "Play once", "Hold", "Forwards and back" }, 0),
                choice ("tune", "Tune", "Tune it for me is best for sounds with a note. As it is suits drums.", { "Tune it for me", "As it is" }, 0),
                { "fine", "Fine tune", "Moves the sound a little, if it is still off.", -100, 100, 0, "", {}, 1 },
                { "attack", "Fade in", "How softly each note starts.", 0, 2000, 0, "ms", {}, 1 },
                { "release", "Fade out", "How long it rings after you let go.", 5, 4000, 180, "ms", {}, 1 },
                { "tone", "Tone", "Dark or bright.", 0, 100, 100, "", {}, 1 },
                { "open", "Opens up", "Each note starts bright and gets darker, like a synth.", 0, 100, 0, "", {}, 1 },
                { "twins", "Twins", "Adds two copies, a bit out of tune, left and right.", 0, 100, 25, "", {}, 1 },
                { "glide", "Glide", "Slides from note to note.", 0, 500, 0, "ms", {}, 1 },
                { "vibrato", "Vibrato", "The pitch wobbles on long notes.", 0, 100, 0, "", {}, 1 },
                { "dirt", "Dirt", "Distorts it.", 0, 100, 0, "", {}, 1 },
                { "echo", "Echo", "A bouncing echo in time with your song.", 0, 100, 15, "", {}, 1 },
                { "room", "Room", "Puts it in a space.", 0, 100, 20, "", {}, 1 },
            },
            {
                { "Play Anything", "Your sound on every key.", {} },
                { "Long Notes", "Holds for as long as you like.", { { "hold", 1 }, { "attack", 40 }, { "release", 500 }, { "twins", 60 } } },
                { "Sample Pluck", "Short and dark at the end.", { { "open", 80 }, { "release", 120 }, { "tone", 45 }, { "punch", 60 }, { "echo", 35 }, { "output", -3 } } },
                { "Dream Pad", "Slow, wide and far away.", { { "hold", 2 }, { "attack", 700 }, { "release", 2000 }, { "twins", 90 }, { "tone", 65 }, { "room", 80 } } },
                { "Scene Lead", "Slides and screams.", { { "hold", 1 }, { "glide", 90 }, { "dirt", 75 }, { "vibrato", 50 }, { "twins", 50 } } },
                { "Dusty Record", "Soft and old.", { { "tone", 55 }, { "vibrato", 25 }, { "punch", 0 }, { "room", 35 }, { "twins", 10 } } },
            }, { "Sound", "Shape" }, true, 0, 262, 0 };
        return i;
    }
    AnythingKeys() : crate ("Anything Keys", 30.0, first) {}

    void prepare (double rate) override { for (auto& x : voices) x = {}; space.prepare (rate); os.prepare(); waiting = {}; stamp = 0; bend = 0; last = -1; findLoop = true; fast.setup (rate, 0.3f, 30.0f); slow.setup (rate, 18.0f, 60.0f); fast.reset(); slow.reset(); }
    int latency() const override { return os.latency(); }
    void noteOn (int note, float vel) override { waiting.add (note, vel); }
    void noteOff (int note) override { for (auto& x : voices) if (x.on && x.key == note) x.down = false; for (int k = 0; k < waiting.count; ++k) if (waiting.on[k].note == note) waiting.on[k].vel = -waiting.on[k].vel; }
    void allNotesOff() override { for (auto& x : voices) x.down = false; }
    void pitchBend (float st) override { bend = st; }

    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        const auto* s = crate.use(); if (s != playing) { playing = s; for (auto& x : voices) x.on = false; findLoop = true; }
        for (int k = 0; k < waiting.count; ++k) start (waiting.on[k].note, waiting.on[k].vel, v);
        waiting.count = 0; std::fill (l, l + n, 0.0f); std::fill (r, r + n, 0.0f); if (s == nullptr || s->length() < 100) return;
        const int len = s->length(), mode = (int) v[hold]; const double a = std::min ((double) len - 90.0, v[from] / 100.0 * len), b = std::max (a + 64.0, std::min ((double) len - 3.0, (double) v[to] / 100.0 * len)); const float dt = 1.0f / (float) sr, root = v[tune] < 0.5f && s->tuned ? s->note : 60.0f, in = v[attack] < 0.5f ? 1.0f : 1000.0f * dt / v[attack], out = fallFor (sr, v[release] * 0.00025), tw = v[twins] / 100.0f, go = v[glide] < 1 ? 1.0f : glideFor (sr, v[glide] * 0.35);
        ready -= n; if (mode == 1 && (findLoop || ready < 0) && (findLoop || std::abs (a - loopFor[0]) > 1 || std::abs (b - loopFor[1]) > 1)) { join (*s, a, b); loopFor[0] = a; loopFor[1] = b; findLoop = false; ready = (int) (sr * 0.03); }
        float place = -1;
        for (auto& x : voices)
        {
            if (! x.on) continue;
            const float bright = v[tone] / 100.0f, op = v[open_] / 100.0f; const float cut = 250.0f * std::pow (72.0f, clamp01 (bright * (1.0f - op) + op * std::exp (-x.age * 5.0f)));
            for (auto& f : x.lp) f.set (sr, cut, 0.7f + op * 0.9f);
            place = (float) (x.pos[0] / len);
            for (int i = 0; i < n; ++i)
            {
                x.pitch += (x.goal - x.pitch) * go; x.age += dt; x.env = std::min (1.0f, x.env + in); if (! x.down) x.gone *= out; const float vib = std::sin (kTau * 5.5f * x.age) * v[vibrato] / 100.0f * 0.6f * clamp01 ((x.age - 0.15f) * 4.0f), st = x.pitch + bend + v[fine] / 100.0f + vib - root; if (i == 0 || go < 1.0f) x.rate = std::exp2 (st / 12.0f) * (float) (Crate::kRate / sr);
                float y[2] {}; bool alive = false;
                for (int c = 0; c < 3; ++c)
                {
                    if (c > 0 && tw < 0.01f) break;
                    double& p = x.pos[c]; const float w = c == 0 ? 1.0f : tw * 0.75f; double at = p; float g = 1.0f, q0, q1;
                    if (mode == 0) { if (p >= b - 1) continue; g = std::min (1.0f, (float) (b - p) / 100.0f); q0 = s->read (0, at); q1 = s->read (1, at); }
                    else if (mode == 2) { const double span = b - a, m = std::fmod (p - a, span * 2); at = a + (m < span ? m : span * 2 - m); q0 = s->read (0, at); q1 = s->read (1, at); }
                    else { if (p >= loopEnd) p -= loopEnd - loopStart; at = p; q0 = s->read (0, at); q1 = s->read (1, at); const double left = loopEnd - at; if (left < fadeLen) { const float f = (float) (1.0 - left / fadeLen); const double o = at - (loopEnd - loopStart); q0 = lerp (q0, s->read (0, o), f); q1 = lerp (q1, s->read (1, o), f); } }
                    alive = true; y[0] += q0 * w * g * (c == 1 ? 1.3f : c == 2 ? 0.2f : 1.0f); y[1] += q1 * w * g * (c == 2 ? 1.3f : c == 1 ? 0.2f : 1.0f); p += x.rate * (c == 0 ? 1.0f : c == 1 ? 1.0f + 0.011f * tw : 1.0f - 0.010f * tw);
                }
                const float e = x.env * x.gone * x.vel; l[i] += x.lp[0].lowpass (y[0]) * e; r[i] += x.lp[1].lowpass (y[1]) * e; if (! alive || x.gone < 0.0004f) { x.on = false; break; }
            }
        }
        const float d = v[dirt] / 100.0f, drive = 1.0f + d * d * 24.0f, trim = 0.62f / std::pow (drive, 0.45f), hit = v[punch] / 100.0f; for (int i = 0; i < n; ++i) { const float big = std::max (std::abs (l[i]), std::abs (r[i])), up = 1.0f + hit * 1.6f * clamp01 ((fast.process (big) - slow.process (big)) * 5.0f); l[i] *= up; r[i] *= up; }
        os.process (l, r, n, [=] (float z, int) { return d < 0.005f ? z * 0.62f : std::tanh (z * drive) * trim; }); space.process (l, r, n, v[echo] / 100.0f, v[room] / 100.0f, t); shown.store (place, std::memory_order_relaxed);
    }
    void save (juce::ValueTree& t) override { crate.save (t); }
    void load (const juce::ValueTree& t) override { crate.load (t); }
    std::unique_ptr<juce::Component> createExtra (FxProcessor& p) override { return std::make_unique<Panel> (*this, p); }
    static SoundPtr first() { static const SoundPtr s = [] { ToyBox q; return madeWith (q, defaultsOf (ToyBox::info(), { { "toy", 7 }, { "wonky", 0 }, { "wobble", 0 }, { "echo", 0 }, { "room", 0 }, { "ring", 80 } }), { { 67, 0.0, 1.0 } }, 1.6, "A bottle"); }(); return s; }
    Crate crate; std::atomic<float> shown { -1.0f };
private:
    struct Voice { bool on = false, down = false; int key = 0, stamp = 0; double pos[3] {}; float vel = 1, env = 0, gone = 1, age = 0, pitch = 60, goal = 60, rate = 1; Filter lp[2]; };
    void start (int note, float vel, const float* v)
    {
        if (playing == nullptr) return;
        auto* b = &voices[0]; const bool slide = v[glide] >= 1 && last >= 0;
        for (auto& x : voices) { if (slide && x.on && x.down) { x.down = false; } }
        for (auto& x : voices) { if (! x.on) { b = &x; break; } if (x.stamp < b->stamp) b = &x; }
        *b = {}; b->on = true; b->down = vel > 0; b->key = note; b->stamp = ++stamp; b->vel = 0.35f + 0.65f * std::abs (vel); b->goal = (float) note; b->pitch = slide ? (float) last : (float) note; const double a = std::min ((double) playing->length() - 90.0, (double) v[from] / 100.0 * playing->length()); for (auto& p : b->pos) p = std::max (1.0, a); last = note;
    }
    // Looks for two places that sound the same, so a held note has no bump.
    void join (const Sound& s, double a, double b)
    {
        const int len = (int) (b - a); loopEnd = b; fadeLen = std::min (2000.0, len * 0.2); const int size = std::min (600, len / 6), end = (int) b - 4 - size; double best = -2; loopStart = a + len * 0.45; if (len < 400) { loopStart = a; fadeLen = std::min (fadeLen, 20.0); return; }
        const auto* z = s.audio.getReadPointer (0); const int from_ = (int) (a + std::max (fadeLen, len * 0.25)), to_ = (int) (a + len * 0.6), step = std::max (1, (to_ - from_) / 700);
        auto score = [&] (int c) { double x = 0, y = 1e-9, w = 1e-9; for (int i = 0; i < size; i += 3) { const double p = z[c + i], q = z[end + i]; x += p * q; y += p * p; w += q * q; } return x / std::sqrt (y * w); };
        int at = from_; for (int c = from_; c < to_; c += step) if (const double q = score (c); q > best) { best = q; at = c; } const int mid = at; for (int c = std::max (from_, mid - step); c <= std::min (to_, mid + step); ++c) if (const double q = score (c); q > best) { best = q; at = c; }
        loopStart = at; loopEnd = end;
    }
    class Panel : public juce::Component, private juce::Timer
    {
    public:
        Panel (AnythingKeys& e, FxProcessor& p) : engine (e), view (e.crate, p, "from", "to") { view.onNew = [&p] { setControl (p, "from", 0); setControl (p, "to", 100); }; for (auto* c : std::initializer_list<juce::Component*> { &view, &first_, &whole }) addAndMakeVisible (c); whole.setTooltip ("Uses the whole sound again."); whole.onClick = [&p] { setControl (p, "from", 0); setControl (p, "to", 100); }; first_.setTooltip ("Goes back to the sound it started with."); first_.onClick = [this] { engine.crate.startAgain(); }; startTimerHz (25); }
        void resized() override { auto r = getLocalBounds().withTrimmedRight (4); auto b = r.removeFromBottom (32); layRow (b.removeFromRight (380), { &whole, &first_ }); r.removeFromBottom (8); view.setBounds (r); }
    private:
        void timerCallback() override { view.heads = { engine.shown.load() }; if (++ticks % 25 == 0) engine.crate.tidyUp(); view.repaint(); }
        AnythingKeys& engine; SoundView view; juce::TextButton first_ { "First sound" }, whole { "Whole sound" }; int ticks = 0;
    };
    std::array<Voice, kVoices> voices; Space space; Oversampled os; Envelope fast, slow; Waiting waiting; const Sound* playing = nullptr; int stamp = 0, last = -1; float bend = 0; double loopStart = 0, loopEnd = 1, fadeLen = 1, loopFor[2] { -1, -1 }; bool findLoop = true; int ready = 0;
};
} // namespace msg::fx
