#pragma once
#include "fx/More.h"
#include "lab/SongFacts.h"
#include "plugins/HookMachine.h"

namespace msg::fx
{
// Drop in a loop. Every click makes a new song out of it.
class FlipIt : public Engine
{
public:
    enum { crazy, style, step, play, bars, pitch, repeat, stutter, back, holes, pump, tone, dirt, glue, echo, room };
    static constexpr int kCuts = 64;

    static const Info& info()
    {
        static const Info i {
            "Flip It", "Drop in a loop or a song. It cuts it up and plays it back as something new, in time with your song. Click Flip until you love it.",
            {
                { "crazy", "Crazy", "Left stays close to the first loop. Right goes wild.", 0, 100, 45, "%" },
                choice ("style", "Style", "How it cuts.", { "Hyperpop", "Dreamy", "Breakcore", "Trap soul", "Rave", "Garage" }, 0),
                choice ("step", "Cut size", "How long each piece is.", { "1 beat", "1/2 beat", "1/4 beat" }, 1),
                choice ("play", "Play", "When it plays. When your DAW is stopped, hold a key to try it.", { "With my DAW", "All the time", "While I hold a key" }, 0),
                choice ("bars", "New every", "How long before the pattern repeats.", { "1 bar", "2 bars", "4 bars", "8 bars" }, 1, 1),
                { "pitch", "Pitch", "Moves everything up or down.", -12, 12, 0, "st", {}, 1 },
                { "repeat", "Catchy", "How often it comes back to the same piece.", 0, 100, 55, "", {}, 1 },
                { "stutter", "Stutters", "How many pieces repeat very fast.", 0, 100, 30, "", {}, 1 },
                { "back", "Backwards", "How many pieces play in reverse.", 0, 100, 15, "", {}, 1 },
                { "holes", "Holes", "Leaves gaps, so your beat can breathe.", 0, 100, 15, "", {}, 1 },
                { "pump", "Pump", "Ducks on every beat, like there is a kick.", 0, 100, 0, "", {}, 1 },
                { "tone", "Filter", "Left is muffled, right is thin. The middle is off.", -100, 100, 0, "", {}, 1 },
                { "dirt", "Old sampler", "Gritty, like a 1990s sampler.", 0, 100, 0, "", {}, 1 },
                { "glue", "Smooth cuts", "Left has hard clicks. Right melts the pieces together.", 0, 100, 15, "", {}, 1 },
                { "echo", "Echo", "A bouncing echo in time with your song.", 0, 100, 10, "", {}, 1 },
                { "room", "Room", "Puts it in a space.", 0, 100, 10, "", {}, 1 },
            },
            {
                { "Fresh Flip", "Bouncy and bright.", { { "output", 4 } } },
                { "Slow Dream", "Long soft pieces with an echo.", { { "style", 1 }, { "step", 0 }, { "pitch", -3 }, { "glue", 90 }, { "room", 60 }, { "echo", 45 }, { "stutter", 0 }, { "tone", -25 } } },
                { "Total Mess", "Breakcore cuts.", { { "style", 2 }, { "crazy", 95 }, { "step", 2 }, { "stutter", 80 }, { "back", 40 }, { "dirt", 30 }, { "output", 4 } } },
                { "Trap Sample", "Pitched down with gaps.", { { "style", 3 }, { "pitch", -4 }, { "holes", 45 }, { "crazy", 30 }, { "tone", -20 }, { "dirt", 45 }, { "output", 7 } } },
                { "Rave Anthem", "Pumping and high.", { { "style", 4 }, { "pitch", 4 }, { "pump", 80 }, { "crazy", 35 }, { "tone", 12 }, { "output", 4.5f } } },
                { "Two Step", "Skips and jumps.", { { "style", 5 }, { "pitch", 3 }, { "step", 2 }, { "holes", 40 }, { "repeat", 75 }, { "output", 6 } } },
            }, { "Flip", "Sound" }, true, 0, 262, 0 };
        return i;
    }
    FlipIt() : crate ("Flip It", 90.0, first) { study(); }

    struct Facts { double beat = 22050, start = 0, bpm = 120; int beats = 8; };
    void prepare (double rate) override { cuts.fill (Cut {}); space.prepare (rate); last = -1; held = -1; keyBeat = 0; for (int c = 0; c < 2; ++c) { lo[c].reset(); hi[c].reset(); hold[c] = 0; } tick = 1; pumpGain = 1; now = -1; }
    void noteOn (int note, float) override { if (held < 0) { keyBeat = 0; last = -1; } held = note; }
    void noteOff (int note) override { if (note == held) held = -1; }
    void allNotesOff() override { held = -1; }

    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        const auto* s = crate.use(); const auto* f = facts.use(); if (s != playing) { playing = s; for (auto& c : cuts) c.on = false; }
        bpm.store (t.bpm, std::memory_order_relaxed); std::fill (l, l + n, 0.0f); std::fill (r, r + n, 0.0f); const int mode = (int) v[play]; const bool byKey = mode == 2 || (mode == 0 && ! t.playing), run = s != nullptr && f != nullptr && s->length() > 1000 && (mode == 1 || (byKey ? held >= 0 : true)); if (! run) { for (auto& c : cuts) c.closing = true; last = -1; }
        static const double sizes[] = { 1.0, 0.5, 0.25 }; const double size = sizes[(int) v[step]]; const juce::uint32 sd = (juce::uint32) seed.load();
        const float smooth = 0.0015f + 0.09f * std::pow (v[glue] / 100.0f, 2.0f), cr = v[dirt] / 100.0f, keep = cr < 0.01f ? 1.0f : std::min (1.0f, 44100.0f * std::pow (0.14f, cr) / (float) sr), steps = std::exp2 (14.0f - 8.0f * cr), tn = v[tone] / 100.0f, pu = v[pump] / 100.0f;
        for (int c = 0; c < 2; ++c) { lo[c].set (sr, 20000.0f * std::pow (0.012f, std::max (0.0f, -tn)), 0.9f); hi[c].set (sr, 20.0f * std::pow (90.0f, std::max (0.0f, tn)), 0.9f); }
        for (int i = 0; i < n; ++i)
        {
            const double beat = byKey ? keyBeat : t.ppq + t.beatsPerSample * i; if (byKey) keyBeat += t.beatsPerSample;
            if (run) if (const auto k = floorTo (beat / size); k != last) { last = k; next (*s, *f, k, size, beat - (double) k * size, sd, v, t); }
            float a = 0, b = 0;
            for (auto& c : cuts) if (c.on)
            {
                const float in = 1.0f / (float) (sr * smooth); c.gain = c.closing ? c.gain - in : std::min (1.0f, c.gain + in); if (c.gain <= 0) { c.on = false; continue; }
                a += s->read (0, c.pos) * c.gain * c.level; b += s->read (1, c.pos) * c.gain * c.level; c.pos += c.rate; if (--c.left <= 0) c.closing = true; if (c.loop > 0 && --c.loopLeft <= 0) { c.loopLeft = c.loop; c.pos = c.from; c.gain = std::min (c.gain, 0.2f); } if (c.pos < 2 || c.pos > s->length() - 4) c.on = false;
            }
            const float duck = 1.0f - pu * std::exp (-(float) wrap1 (beat) * 5.0f); pumpGain += (duck - pumpGain) * 0.01f; a *= pumpGain; b *= pumpGain; tick += keep; if (tick >= 1.0f) { tick = keep >= 1.0f ? 0.0f : tick - 1.0f; hold[0] = a; hold[1] = b; if (cr >= 0.01f) for (auto& h : hold) h = std::round (h * steps) / steps; }
            l[i] = hi[0].highpass (lo[0].lowpass (hold[0])) * 0.8f; r[i] = hi[1].highpass (lo[1].lowpass (hold[1])) * 0.8f;
        }
        space.process (l, r, n, v[echo] / 100.0f, v[room] / 100.0f, t); shown.store (now, std::memory_order_relaxed);
    }
    // Finds the speed and the first beat of the new sound.
    void study()
    {
        const auto s = crate.get(); if (s == nullptr) return; auto f = std::make_shared<Facts>();
        if (s->id.isEmpty()) { f->beat = Crate::kRate * 60.0 / 140.0; f->bpm = 140; } else if (s->length() > (int) (Crate::kRate * 3.0)) { const auto q = lab::findFacts (s->audio); f->bpm = q.bpm; f->beat = Crate::kRate * 60.0 / q.bpm; f->start = q.firstBeat * Crate::kRate; }
        else { const int beats = juce::nextPowerOfTwo (std::max (1, juce::roundToInt (s->length() / Crate::kRate * 2.3) - 1)); f->beat = (double) s->length() / beats; f->bpm = 60.0 * Crate::kRate / f->beat; }
        f->beats = std::max (1, (int) ((s->length() - f->start) / f->beat)); if (f->beats < 2) { f->start = 0; f->beats = std::max (1, (int) (s->length() / f->beat)); } facts.put (f);
    }
    std::shared_ptr<const Facts> known() const { return facts.get(); }
    void flip() { seed = juce::Random::getSystemRandom().nextInt (1000000) + 1; }
    void surprise (juce::Random& g) override { seed = g.nextInt (1000000) + 1; }
    void save (juce::ValueTree& t) override { crate.save (t); t.setProperty ("seed", seed.load(), nullptr); }
    void load (const juce::ValueTree& t) override { crate.load (t); study(); if (t.hasProperty ("seed")) seed = (int) t["seed"]; }
    std::unique_ptr<juce::Component> createExtra (FxProcessor& p) override { return std::make_unique<Panel> (*this, p); }
    static SoundPtr first() { static const SoundPtr s = [] { HookMachine h; auto m = std::make_shared<Sound>(); auto v = defaultsOf (HookMachine::info(), { { "play", 1 }, { "key", 9 } }); m->audio = renderEngine (h, v, 140.0, 16.0, Crate::kRate); m->audio.applyGain (0.8f / std::max (0.01f, m->audio.getMagnitude (0, m->audio.getNumSamples()))); m->name = "A loop from Hook Machine"; return m; }(); return s; }
    Crate crate; std::atomic<int> seed { 5 }; std::atomic<float> shown { -1 }; std::atomic<double> bpm { 120.0 };
private:
    struct Cut { bool on = false, closing = false; double pos = 0, rate = 1, from = 0; int left = 0, loop = 0, loopLeft = 0; float gain = 0, level = 1; };
    void next (const Sound& s, const Facts& f, juce::int64 k, double size, double late, juce::uint32 sd, const float* v, const Transport& t)
    {
        static const int lens[] = { 4, 8, 16, 32 }; const int st = (int) v[style], perBar = juce::roundToInt (4.0 / size), all = juce::roundToInt (lens[(int) v[bars]] / size); const auto q = (juce::uint32) modTo (k, all); const float wild = v[crazy] / 100.0f; auto roll = [&] (juce::uint32 z) { return dice (sd, q, z); };
        // The same place in every bar likes to use the same piece, which makes it catchy.
        const juce::uint32 slot = dice (sd, q, 9) * 100.0f < v[repeat] ? q % (juce::uint32) std::max (1, perBar / (st == 5 ? 1 : 2)) : q; const int pieces = std::max (1, (int) (f.beats / size)); const int home = (int) (dice (sd, 1, 12) * (float) std::max (1, f.beats / 16 + 1)) * juce::roundToInt (16.0 / size); int piece = (home + (int) q) % pieces; if (dice (sd, slot, 1) < wild * 1.15f) piece = (int) (dice (sd, slot, 2) * (float) pieces) % pieces; if (st == 2 && roll (3) < wild) piece = (int) (roll (4) * (float) pieces) % pieces;
        const bool off = q % 2 == 1; if (roll (5) * 100.0f < v[holes] * (st == 3 ? 1.3f : 1.0f) * (st == 5 && off ? 1.6f : 1.0f) && q != 0) { for (auto& c : cuts) c.closing = true; return; }
        for (auto& c : cuts) c.closing = true;
        auto* c = &cuts[0]; for (auto& x : cuts) if (! x.on) { c = &x; break; } float up = std::round (v[pitch]); static const float jumps[6][4] = { { 12, 7, 12, -12 }, { 0, -12, 12, 0 }, { 12, -12, 24, 7 }, { -12, 0, 0, 7 }, { 12, 0, 12, 0 }, { 12, 12, 7, 0 } }; if (roll (6) < wild * 0.45f) up += jumps[st][(int) (roll (7) * 4.0f) & 3];
        *c = {}; c->on = true; c->rate = std::exp2 (up / 12.0f) * Crate::kRate / sr; const double len = size / t.beatsPerSample; c->left = std::max (1, (int) (len * (1.0 - late / size))); const double a = f.start + piece * size * f.beat; const bool rev = roll (8) * 100.0f < v[back]; if (rev) { c->pos = std::min ((double) s.length() - 5, a + len * c->rate); c->rate = -c->rate; } else c->pos = a + 2 + late / t.beatsPerSample * c->rate;
        if (roll (10) * 100.0f < v[stutter]) { static const int cut[] = { 2, 3, 4, 8 }; c->loop = c->loopLeft = std::max (60, (int) (len / cut[(int) (roll (11) * (st == 2 ? 4.0f : 3.0f)) & 3])); c->from = c->pos; } c->level = 1.0f; now = (float) (a / s.length());
    }
    class Panel : public juce::Component, private juce::Timer
    {
    public:
        Panel (FlipIt& e, FxProcessor& p) : engine (e), proc (p), view (e.crate, p), wav ("Drag audio", "The flip as sound, 8 bars.", [this] { FlipIt copy; juce::ValueTree t ("t"); engine.save (t); copy.load (t); auto v = valuesOf (proc); v[play] = 1; return writeWavFile (renderEngine (copy, v, engine.bpm.load(), 32.0), 48000.0, dragFile ("Flip It " + juce::String (juce::roundToInt (engine.bpm.load())) + " bpm.wav")); })
        {
            view.hint = "Drop a loop or song here"; view.onNew = [this] { engine.study(); }; flip.setTooltip ("Makes a new pattern from the same sound."); flip.onClick = [this] { engine.flip(); }; first_.setTooltip ("Goes back to the loop it started with."); first_.onClick = [this] { engine.crate.startAgain(); engine.study(); }; for (auto* c : std::initializer_list<juce::Component*> { &view, &flip, &first_, &wav }) addAndMakeVisible (c); startTimerHz (25);
        }
        void resized() override { auto r = getLocalBounds().withTrimmedRight (4); layRow (r.removeFromBottom (40), { &flip, &wav, &first_ }, 10); r.removeFromBottom (8); view.setBounds (r); }
    private:
        void timerCallback() override { view.heads = { engine.shown.load() }; if (++ticks % 25 == 0) engine.crate.tidyUp(); if (const auto f = engine.known(); f != nullptr && ticks % 10 == 0) { view.hint = "I hear " + juce::String (juce::roundToInt (f->bpm)) + " BPM. Drop another here"; } view.repaint(); }
        FlipIt& engine; FxProcessor& proc; SoundView view; juce::TextButton flip { "Flip!" }, first_ { "First loop" }; DragButton wav; int ticks = 0;
    };
    Handoff<Facts> facts; std::array<Cut, 8> cuts; Space space; Filter lo[2], hi[2]; const Sound* playing = nullptr; juce::int64 last = -1; int held = -1; double keyBeat = 0; float hold[2] {}, tick = 1, pumpGain = 1, now = -1;
};
} // namespace msg::fx
