#pragma once
#include "fx/More.h"
#include "plugins/ToyBox.h"

namespace msg::fx
{
// One sound becomes everything: the drums, the bass and the melody. Drop in anything you love.
class SpecialInterest : public Engine
{
public:
    enum { deep, style, play, key, scale, drums, bass, tune, bits, room };
    static const Info& info()
    {
        static const Info i {
            "Special Interest", "Drop in one sound you love. It makes a whole song out of that one sound: drums, bass, melody, everything.",
            {
                { "deep", "How deep you go", "Left is only a few parts. Right is every detail.", 0, 100, 55 },
                choice ("style", "Style", "What it turns into.", { "Hyperpop", "Rave", "Trap", "Lullaby" }, 0),
                choice ("play", "Play", "When it plays. When your DAW is stopped, hold a key to try it.", { "With my DAW", "All the time", "While I hold a key" }, 0),
                choice ("key", "Key", "The key of your song.", keyNames(), 9),
                choice ("scale", "Scale", "Major is happy, minor is sad.", scaleNames(), 1),
                { "drums", "Drums", "Your sound as a kick, a snare and a hat.", 0, 100, 80, "", {}, 1 },
                { "bass", "Bass", "Your sound, very low.", 0, 100, 70, "", {}, 1 },
                { "tune", "Melody", "Your sound plays the tune.", 0, 100, 70, "", {}, 1 },
                { "bits", "Tiny details", "Very small pieces of your sound, all over the place.", 0, 100, 35, "", {}, 1 },
                { "room", "Room", "Puts it in a space.", 0, 100, 25, "", {}, 1 },
            },
            {
                { "I Love This Sound", "A full song from one sound.", {} },
                { "Rave About It", "Fast and pumping.", { { "style", 1 }, { "deep", 75 }, { "drums", 95 } } },
                { "Trap Collection", "Slow drums and deep bass.", { { "style", 2 }, { "bass", 95 }, { "deep", 60 }, { "tune", 55 } } },
                { "Goodnight Facts", "A soft music box.", { { "style", 3 }, { "drums", 0 }, { "room", 70 }, { "deep", 40 }, { "bass", 40 }, { "bits", 20 } } },
                { "Only The Beat", "Only drums.", { { "bass", 0 }, { "tune", 0 }, { "bits", 15 }, { "drums", 100 } } },
                { "Every Detail", "Everything there is to know.", { { "deep", 100 }, { "bits", 90 } } },
            }, { "Song", "Parts" }, true, 0, 190 };
        return i;
    }
    SpecialInterest() : crate ("Special Interest", 12.0, first) { study(); }
    struct Facts { int hit = 0, ring = 0, from = 0, period = 401; float note = 60; };
    void prepare (double rate) override { space.prepare (rate); for (auto& p : part) p.on = false; for (auto& f : drumF) f.reset(); bassF.reset(); low = {}; newest = 0; last = -1; held = -1; keyBeat = 0; duck = 1; }
    void noteOn (int note, float) override { if (held < 0) { keyBeat = 0; last = -1; } held = note; }
    void noteOff (int note) override { if (note == held) held = -1; }
    void allNotesOff() override { held = -1; }
    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        const auto* s = crate.use(); const auto* f = facts.use(); if (s != playing) { playing = s; for (auto& p : part) p.on = false; low.on = false; low.gain = 0; } std::fill (l, l + n, 0.0f); std::fill (r, r + n, 0.0f); tempo.store (t.bpm, std::memory_order_relaxed);
        const int mode = (int) v[play]; const bool byKey = mode == 2 || (mode == 0 && ! t.playing), run = s != nullptr && f != nullptr && s->length() > 400 && f->hit + 8 < s->length() && (mode == 1 || (byKey ? held >= 0 : true)); if (! run) { last = -1; low.on = false; } if (s == nullptr || f == nullptr) return; const float dt = 1.0f / (float) sr;
        drumF[0].set (sr, 150.0f, 0.8f); drumF[1].set (sr, 1500.0f, 0.6f); drumF[2].set (sr, 7000.0f, 0.7f); drumF[3].set (sr, 2600.0f, 0.7f); bassF.set (sr, 420.0f + 700.0f * v[deep] / 100.0f, 0.8f); const float back = glideFor (sr, 90.0);
        for (int i = 0; i < n; ++i)
        {
            const double beat = byKey ? keyBeat : t.ppq + t.beatsPerSample * i; if (byKey) keyBeat += t.beatsPerSample; if (run) if (const auto k = floorTo (beat * 4.0); k != last) { last = k; step (*f, k, v, t); }
            float y[2] {}, d[4] {}; for (auto& p : part) if (p.on)
            {
                const float in = std::min (1.0f, p.t * 900.0f), e = in * std::exp (-p.t / p.fall) * clamp01 ((p.life - p.t) * 200.0f), rate = (float) (Crate::kRate / sr) * p.rate * (p.kind == 0 ? 1.0f + 5.0f * std::exp (-p.t * 38.0f) : 1.0f); const float a = s->read (0, p.pos), b = s->read (1, p.pos); p.pos += rate; p.t += dt;
                // A short sound goes round, so a melody can still ring.
                if (p.round && p.pos > f->ring + f->period * 8) p.pos -= f->period * 8.0;
                if (p.t >= p.life || p.pos > s->length() - 4) p.on = false;
                if (p.kind < 3) { const float m = 0.5f * (a + b) * e * p.gain; if (p.kind == 0) { p.ph = wrapF (p.ph + (46.0f + 130.0f * std::exp (-p.t * 30.0f)) * dt); d[0] += m; d[3] += 0.75f * std::sin (kTau * p.ph) * std::exp (-p.t * 9.0f) * in * p.gain; } else d[p.kind] += m; } else { y[0] += a * e * p.gain * std::min (1.0f, 1.0f - p.pan); y[1] += b * e * p.gain * std::min (1.0f, 1.0f + p.pan); }
            }
            const float kick = std::tanh (3.0f * drumF[0].lowpass (d[0])) * 0.55f + d[3], snare = std::tanh (2.5f * (drumF[1].highpass (d[1]) + 0.6f * drumF[3].bandpass (d[1]))) * 0.55f, hat = drumF[2].highpass (d[2]) * 1.9f; const float dm = v[drums] / 100.0f;
            low.gain += ((low.on ? 1.0f : 0.0f) - low.gain) * (low.on ? 0.01f : 0.0025f); float b = 0; if (low.gain > 0.0005f) { const double len = f->period; low.at += (double) low.hz * len * dt; while (low.at >= len) low.at -= len; const double x = low.at / len; const float w = (float) clamp01 ((float) ((x - 0.8) * 5.0)); const float a0 = one (*s, f->ring + low.at), a1 = one (*s, f->ring + low.at - len); low.sub = wrapF (low.sub + low.hz * dt); b = (std::tanh (2.2f * bassF.lowpass (lerp (a0, a1, w) * f_ (*f))) * 0.4f + 0.42f * std::sin (kTau * low.sub)) * low.gain; low.t += dt; if (low.t > low.life) low.on = false; }
            duck += ((1.0f - duck) * back); const float dk = lerp (1.0f, duck, dm > 0 ? 0.8f : 0.0f); b *= dk * v[bass] / 100.0f; l[i] = y[0] * (0.4f + 0.6f * dk) + b; r[i] = y[1] * (0.4f + 0.6f * dk) + b; dr[i] = (kick + snare + hat) * dm;
        }
        space.process (l, r, n, 0.35f * v[room] / 100.0f, v[room] / 100.0f, t); for (int i = 0; i < n; ++i) { l[i] = softCeiling (l[i] + dr[i] * 0.85f); r[i] = softCeiling (r[i] + dr[i] * 0.85f); } shown.store (run ? (float) part[(size_t) newest].pos / (float) std::max (1, s->length()) : -1.0f, std::memory_order_relaxed);
    }
    // Finds the loudest hit and a part that rings.
    void study()
    {
        const auto s = crate.get(); if (s == nullptr || s->length() < 64) return; auto f = std::make_shared<Facts>(); const int n = s->length(); auto m = [&] (int i) { return 0.5f * (s->audio.getSample (0, i) + s->audio.getSample (1, i)); }; float peak = 0; int at = 0; for (int i = 0; i < n; ++i) if (std::abs (m (i)) > peak) { peak = std::abs (m (i)); at = i; } int from = at; while (from > 2 && at - from < 3000 && std::max (std::abs (m (from)), std::abs (m (from - 1))) > peak * 0.05f) --from; f->hit = std::max (2, std::min (from, n - 16));
        f->note = s->tuned ? s->note : 57.0f; f->period = juce::jlimit (30, 1200, (int) std::round (Crate::kRate / (double) noteToHz (f->note))); f->ring = juce::jlimit (f->period + 4, std::max (f->period + 4, n - f->period * 9 - 8), at + 1200); if (f->ring + f->period * 9 + 8 > n) { f->period = std::max (8, (n - 16) / 11); f->ring = f->period + 4; }
        float loud = 1.0e-4f; for (int i = f->ring; i < std::min (n, f->ring + f->period); ++i) loud = std::max (loud, std::abs (m (i))); f->from = juce::jlimit (1, 60, juce::roundToInt (1.0f / loud)); facts.put (f);
    }
    void newIdea() { seed = juce::Random::getSystemRandom().nextInt (1000000) + 1; }
    void surprise (juce::Random& g) override { seed = g.nextInt (1000000) + 1; }
    void save (juce::ValueTree& t) override { crate.save (t); t.setProperty ("seed", seed.load(), nullptr); }
    void load (const juce::ValueTree& t) override { crate.load (t); study(); if (t.hasProperty ("seed")) seed = (int) t["seed"]; }
    std::unique_ptr<juce::Component> createExtra (FxProcessor& p) override { return std::make_unique<Panel> (*this, p); }
    static SoundPtr first() { static const SoundPtr s = [] { ToyBox q; return madeWith (q, defaultsOf (ToyBox::info(), { { "toy", 2 }, { "wonky", 0 }, { "wobble", 0 }, { "echo", 0 }, { "room", 0 }, { "ring", 60 } }), { { 69, 0.0, 0.8 } }, 1.2, "A toy"); }(); return s; }
    Crate crate; std::atomic<int> seed { 7 }; std::atomic<float> shown { -1 }; std::atomic<double> tempo { 120.0 };
private:
    struct Part { bool on = false, round = false; int kind = 3; double pos = 0; float rate = 1, t = 0, life = 1, fall = 0.2f, gain = 1, pan = 0, ph = 0; };
    static float one (const Sound& s, double at) { return 0.5f * (s.read (0, at) + s.read (1, at)); }
    static float f_ (const Facts& f) { return (float) f.from * 0.7f; }
    void hit (const Facts& f, int kind, float rate, float gain, float life, float fall, float pan = 0, double from = -1, bool round = false) { size_t k = 0; for (size_t q = 0; q < part.size(); ++q) { if (! part[q].on) { k = q; break; } if (part[q].t > part[k].t) k = q; } part[k] = { true, round, kind, from < 0 ? (double) f.hit : from, rate, 0, life, fall, gain, pan, 0 }; newest = (int) k; }
    void step (const Facts& f, juce::int64 k, const float* v, const Transport& t)
    {
        static const char* kicks[4][2] = { { "x.....x...x.....", "x..x..x...x...x." }, { "x...x...x...x...", "x...x...x...x.x." }, { "x.........x.....", "x..x......x..x.." }, { "x...............", "x.......x......." } }; static const char* snares[4] = { "....x.......x...", "....x.......x...", "........x.......", "........x......." }; static const char* hats[4][2] = { { "x.x.x.x.x.x.x.x.", "x.xxx.xxx.xxx.xx" }, { "..x...x...x...x.", "x.x.x.x.x.x.x.xx" }, { "x.x.x.x.x.x.x.x.", "xxx.x.xxxxx.x.xx" }, { "....x.......x...", "..x...x...x...x." } };
        const int st = (int) v[style], q = modTo (k, 16), bar = modTo (floorTo ((double) k / 16.0), 4); const float dp = v[deep] / 100.0f; const auto sd = (juce::uint32) seed.load(); auto roll = [&] (juce::uint32 z) { return dice (sd, (juce::uint32) (q + (bar & 1) * 16), z); }; const int busy = dp > 0.5f ? 1 : 0; const float sixteenth = (float) (0.25 / t.beatsPerSample / sr);
        if (v[drums] > 0.5f) { if (kicks[st][busy][q] == 'x' || (dp > 0.8f && q > 8 && roll (1) < 0.1f)) { hit (f, 0, 0.5f, 1.0f, 0.4f, 0.14f); duck = 0.15f; } if (snares[st][q] == 'x' || (bar == 3 && q > 11 && dp > 0.6f)) hit (f, 1, 1.35f, 1.0f, 0.22f, 0.07f, 0); if (hats[st][busy][q] == 'x') hit (f, 2, 2.6f, q % 4 == 2 ? 0.9f : 0.5f, 0.06f, roll (2) < 0.15f ? 0.05f : 0.016f); }
        // The chords go round in four bars. The melody uses the notes of the chord most of the time.
        static const int roads[4][4] = { { 0, 5, 2, 6 }, { 0, 3, 5, 4 }, { 0, 0, 5, 6 }, { 0, 4, 5, 3 } }; const int road = roads[(int) (dice (sd, 99) * 3.99f)][bar]; const bool minor = v[scale] > 0.5f; const int root = (int) v[key]; auto noteOf = [&] (int deg) { return (float) scaleStep (minor, deg); };
        const bool on = st == 1 ? q % 4 == 2 || (dp > 0.6f && q % 4 == 3) : kicks[st][busy][q] == 'x'; if (on && v[bass] > 0.5f) { const float n = (float) (root > 4 ? root + 24 : root + 36) + noteOf (road) - (road > 3 ? 12.0f : 0.0f); low.hz = noteToHz (n); low.on = true; low.t = 0; low.life = sixteenth * (st == 1 ? 1.4f : st == 2 ? 5.5f : 2.6f); }
        const float many = st == 3 ? 0.42f : 0.35f + 0.4f * dp; const bool strong = q % (st == 3 ? 4 : 2) == 0; if (v[tune] > 0.5f && (q == 0 || (strong ? dice (sd, (juce::uint32) (q + (bar == 3 ? 32 : 0)), 11) < many + 0.25f : dice (sd, (juce::uint32) q, 12) < many * 0.5f)))
        { static const int chord[] = { 0, 2, 4, 7, 9, 4 }; const float z = dice (sd, (juce::uint32) (q + (bar == 3 ? 32 : 0)), 13); const int deg = road + chord[(int) (z * 5.99f)]; float n = (float) (root + 60) + noteOf (deg); if (n > 84) n -= 12; const float up = std::exp2 ((n - f.note) / 12.0f), len = sixteenth * (st == 3 ? 6.0f : 2.2f); hit (f, 3, juce::jlimit (0.06f, 12.0f, up), 0.55f, len + 0.25f, 0.12f + len * 0.6f, (dice (sd, (juce::uint32) q, 14) - 0.5f) * 0.7f, -1, true); if (dp > 0.7f && strong) hit (f, 3, juce::jlimit (0.06f, 12.0f, up * 2.0f), 0.16f, len, 0.1f, 0.6f, -1, true); }
        if (v[bits] > 0.5f && roll (21) < v[bits] / 100.0f * (0.35f + 0.5f * dp)) { static const float ups[] = { 1, 2, 1.5f, 4, 3, 2 }; const float len = playing == nullptr ? 1000.0f : (float) playing->length(); hit (f, 3, ups[(int) (roll (22) * 5.99f)] * std::exp2 ((float) ((root + 60 - (int) f.note) % 12) / 12.0f), 0.32f, 0.03f + 0.06f * roll (23), 0.04f, roll (24) * 1.8f - 0.9f, std::max (2.0, (double) (roll (25) * len * 0.8f))); }
    }
    class Panel : public juce::Component, private juce::Timer
    {
    public:
        Panel (SpecialInterest& e, FxProcessor& p) : engine (e), proc (p), view (e.crate, p), wav ("Drag audio", "The whole song as sound, 8 bars.", [this] { SpecialInterest copy; juce::ValueTree t ("t"); engine.save (t); copy.load (t); auto v = valuesOf (proc); v[play] = 1; return writeWavFile (renderEngine (copy, v, engine.tempo.load(), 32.0), 48000.0, dragFile ("Special Interest " + juce::String (juce::roundToInt (engine.tempo.load())) + " bpm.wav")); })
        { view.hint = "Drop one sound you love"; view.onNew = [this] { engine.study(); }; idea.setTooltip ("A new song from the same sound."); idea.onClick = [this] { engine.newIdea(); }; back.setTooltip ("Goes back to the sound it started with."); back.onClick = [this] { engine.crate.startAgain(); engine.study(); }; for (auto* c : std::initializer_list<juce::Component*> { &view, &idea, &back, &wav }) addAndMakeVisible (c); startTimerHz (30); }
        void resized() override { auto r = getLocalBounds().withTrimmedRight (4); layRow (r.removeFromBottom (38), { &idea, &wav, &back }, 10); r.removeFromBottom (8); view.setBounds (r); }
    private:
        void timerCallback() override { view.heads = { engine.shown.load() }; if (++ticks % 25 == 0) engine.crate.tidyUp(); view.repaint(); }
        SpecialInterest& engine; FxProcessor& proc; SoundView view; juce::TextButton idea { "New idea" }, back { "First sound" }; DragButton wav; int ticks = 0;
    };
    struct Low { bool on = false; double at = 0; float hz = 55, gain = 0, t = 0, life = 1, sub = 0; } low; Handoff<Facts> facts; std::array<Part, 20> part; Space space; Filter drumF[4], bassF; const Sound* playing = nullptr; juce::int64 last = -1; int held = -1, newest = 0; double keyBeat = 0; float duck = 1, dr[kChunk] {};
};
} // namespace msg::fx
