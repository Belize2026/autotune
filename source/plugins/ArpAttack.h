#pragma once
#include "fx/More.h"

namespace msg::fx
{
// Hold a chord and it runs. You draw how it runs.
class ArpAttack : public Engine
{
public:
    enum { bright, chords, key, speed, sound, length, swing, octaves, latch, bounce, detune, bite, fall, pump, echo, room };
    static constexpr int kSteps = 16, kRows = 8, kVoices = 16;

    static const Info& info()
    {
        static const Info i {
            "Arp Attack", "Turns a chord into a fast running pattern. You draw the pattern. No chord ready? It can play one of mine.",
            {
                { "bright", "Bright", "Turn it slowly while it plays. That is the trance trick.", 0, 100, 55, "%" },
                choice ("chords", "Chords", "Hold your own keys, or let it play four chords that always work, one for each bar.", { "The keys I hold", "Sad (Am F C G)", "Hopeful (F G Am C)", "Dark (Am Am F E)", "Happy (C G Am F)", "Anime (F G Em Am)" }, 1),
                choice ("key", "Key", "The key of your song, for the chords above.", keyNames(), 9),
                choice ("speed", "Speed", "How fast the steps go.", { "1/8", "1/16", "1/16 triplet", "1/32" }, 1),
                choice ("sound", "Sound", "What plays it.", { "Trance saw", "Game console", "Glass bell", "Rubber", "Organ", "Harp", "Hoover" }, 0, 1),
                { "length", "Length", "Short and tight, or long and smooth.", 5, 100, 45, "%", {}, 1 },
                { "swing", "Swing", "Makes it bounce.", 0, 100, 0, "", {}, 1 },
                choice ("octaves", "Octave", "Moves everything up or down.", { "2 down", "1 down", "Normal", "1 up" }, 2, 1),
                onOff ("latch", "Keep going", "Carries on after you let go of the keys.", false, 1),
                { "bounce", "Accents", "Some notes are louder than others.", 0, 100, 40, "", {}, 1 },
                { "detune", "Fat", "Copies that are a little out of tune.", 0, 100, 45, "", {}, 1 },
                { "bite", "Bite", "The filter whistles.", 0, 100, 25, "", {}, 1 },
                { "fall", "Pluck", "How quickly each note gets dark.", 0, 100, 55, "", {}, 1 },
                { "pump", "Pump", "Ducks on every beat, like there is a kick.", 0, 100, 25, "", {}, 1 },
                { "echo", "Echo", "A bouncing echo in time with your song.", 0, 100, 40, "", {}, 1 },
                { "room", "Room", "Puts it in a space.", 0, 100, 30, "", {}, 1 },
            },
            {
                { "Trance Runner", "Up and down for ever.", {} },
                { "Level One", "An old game console.", { { "sound", 1 }, { "speed", 3 }, { "detune", 0 }, { "length", 90 }, { "room", 5 }, { "echo", 20 }, { "pump", 0 }, { "bright", 100 } } },
                { "Glass Stairs", "Bells that climb.", { { "sound", 2 }, { "octaves", 3 }, { "length", 70 }, { "room", 65 }, { "pump", 0 }, { "output", -1.5f } } },
                { "Rubber Ball", "Bouncy and silly.", { { "sound", 3 }, { "swing", 55 }, { "chords", 4 }, { "length", 35 }, { "output", 3.5f } } },
                { "Rave Hoover", "Nasty.", { { "sound", 6 }, { "octaves", 1 }, { "chords", 3 }, { "bite", 45 }, { "length", 80 }, { "speed", 0 } } },
                { "Anime Harp", "Runs up like magic.", { { "sound", 5 }, { "chords", 5 }, { "speed", 1 }, { "octaves", 3 }, { "length", 100 }, { "room", 60 }, { "pump", 0 } } },
                { "Hyper Organ", "Fast and full.", { { "sound", 4 }, { "speed", 3 }, { "chords", 2 }, { "length", 60 }, { "bright", 75 } } },
            }, { "Pattern", "Sound" }, true, 0, 262, 0 };
        return i;
    }
    ArpAttack() { fill (0); }
    std::array<Step, kSteps> steps; std::atomic<int> shown { -1 }; std::atomic<double> bpm { 120 };
    // a: loud. b: joins the next step.
    void fill (int k)
    {
        static const int lines[8][kSteps] = { { 0, 2, 1, 3, 2, 4, 3, 5, 4, 3, 5, 2, 4, 1, 3, 2 }, { 0, 1, 2, 3, 0, 1, 2, 3, 0, 1, 2, 3, 0, 1, 2, 3 }, { 0, 1, 2, 3, 4, 5, 6, 7, -1, 7, -1, 5, -1, 4, -1, 2 }, { 0, -1, 3, 0, -1, 2, -1, 4, 0, -1, 3, 0, 5, -1, 4, 2 }, { 0, 0, 3, 0, 0, 3, 0, 2, 0, 0, 3, 0, 4, 3, 2, 1 }, { 0, 1, 2, 3, 4, 5, 6, 7, 6, 5, 4, 3, 2, 1, 2, 1 }, { 3, 2, 1, 0, 4, 2, 1, 0, 5, 2, 1, 0, 6, 5, 4, 3 }, { 0, 3, 0, 4, 0, 5, 0, 4, 0, 3, 0, 4, 0, 5, 6, 7 } };
        for (int q = 0; q < kSteps; ++q) { auto& s = steps[(size_t) q]; s.row = lines[k & 7][q]; s.a = q % 4 == 0 || (k == 3 && q == 12); s.b = false; }
    }
    void presetChosen (int k) override { fill (k); }
    void surprise (juce::Random& g) override { const int shape_ = g.nextInt (8); fill (shape_); for (auto& s : steps) { if (g.nextFloat() < 0.35f) s.row = g.nextInt (kRows + 1) - 1; s.a = g.nextFloat() < 0.3f; s.b = g.nextFloat() < 0.12f; } }

    void prepare (double rate) override { for (auto& x : voices) x = {}; space.prepare (rate); os.prepare(); held.fill (0); kept.fill (0); order = 0; last = -1; keyBeat = 0; bend = 0; duck = 1; noise = {}; down = 0; stamp = 0; }
    int latency() const override { return os.latency(); }
    void noteOn (int note, float) override { if (down++ == 0) { kept.fill (0); keyBeat = 0; last = -1; } held[(size_t) (note & 127)] = kept[(size_t) (note & 127)] = 1; }
    void noteOff (int note) override { if (held[(size_t) (note & 127)] != 0) { held[(size_t) (note & 127)] = 0; down = std::max (0, down - 1); } }
    void allNotesOff() override { held.fill (0); down = 0; }
    void pitchBend (float st) override { bend = st; }

    static int chordOf (int set, int bar, int key_, int* out)
    {
        static const int roots[5][4] = { { 0, 5, 2, 6 }, { 5, 6, 0, 2 }, { 0, 0, 5, 4 }, { 2, 6, 0, 5 }, { 5, 6, 4, 0 } }; const int d = roots[set][bar & 3]; int base = 48 + (key_ + 3) % 12 - 3; for (int k = 0; k < 3; ++k) out[k] = base + scaleStep (true, d + k * 2); if (set == 2 && (bar & 3) == 3) out[1] += 1; while (out[0] > 55) for (int k = 0; k < 3; ++k) out[k] -= 12; std::sort (out, out + 3); return 3;
    }
    static int noteAt (const int* c, int n, int row) { return c[row % n] + 12 * (row / n); }

    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        bpm.store (t.bpm, std::memory_order_relaxed); static const double sizes[] = { 0.5, 0.25, 1.0 / 6.0, 0.125 }; const double size = sizes[(int) v[speed]]; const int set = (int) v[chords]; const bool mine = set == 0, free_ = ! t.playing; if (v[latch] < 0.5f && down == 0) kept.fill (0);
        const auto& pool = v[latch] > 0.5f ? kept : held; int chord[12], count = 0; if (mine) { for (int k = 0; k < 128 && count < 12; ++k) if (pool[(size_t) k]) chord[count++] = k; } const bool run = mine ? count > 0 : (! free_ || down > 0); if (! run) { last = -1; shown = -1; for (auto& x : voices) x.left = std::min (x.left, 1); }
        std::fill (l, l + n, 0.0f); std::fill (r, r + n, 0.0f); const float pu = v[pump] / 100.0f;
        for (int i = 0; i < n; ++i)
        {
            const double b = free_ ? keyBeat : t.ppq + t.beatsPerSample * i; if (free_) keyBeat += t.beatsPerSample; if (! run) continue;
            const double pair = std::floor (b / (size * 2) + 1e-7) * 2, in = b / size - pair, mid = 1.0 + 0.34 * v[swing] / 100.0; const auto now = (juce::int64) pair + (in >= mid ? 1 : 0); if (now == last) continue; last = now; const int k = modTo (now, kSteps); shown.store (k, std::memory_order_relaxed); if (! mine) count = chordOf (set - 1, modTo (floorTo (b / 4 + 0.001), 4), (int) v[key], chord);
            const auto& s = steps[(size_t) k]; if (s.row < 0) continue; const bool tied = steps[(size_t) ((k + kSteps - 1) % kSteps)].b && steps[(size_t) ((k + kSteps - 1) % kSteps)].row == s.row; const double len = size / t.beatsPerSample; if (tied && newest != nullptr) { newest->left = (int) (len * (s.b ? 1.05 : v[length] / 100.0)); continue; }
            start (noteAt (chord, count, s.row) + 12 * ((int) v[octaves] - 2), lerp (0.75f, s.a ? 1.0f : 0.42f, v[bounce] / 100.0f), (int) (len * (s.b ? 1.05 : v[length] / 100.0)), v);
        }
        const int kind = (int) v[sound]; const float dt = 1.0f / (float) sr, fat = v[detune] / 100.0f, res = 0.7f + 7.0f * std::pow (v[bite] / 100.0f, 1.6f), open = v[bright] / 100.0f, quick = 0.03f * std::pow (22.0f, 1.0f - v[fall] / 100.0f);
        for (auto& x : voices)
        {
            if (! x.on) continue;
            const bool bell = kind == 2 || kind == 5; const float env = std::exp (-x.age / quick), cut = 180.0f * std::pow (90.0f, clamp01 (open * (0.45f + 0.75f * env * x.vel) + (bell ? 0.3f : 0.0f)));
            for (auto& f : x.lp) f.set (sr, cut, bell ? 0.7f : res);
            const float hz = noteToHz ((float) x.note + bend), inc = std::min (0.45f, hz * dt), ring = bell ? std::exp (-dt * (kind == 2 ? 3.0f : 4.5f) * std::pow (hz / 440.0f, 0.4f)) : 1.0f;
            for (int i = 0; i < n; ++i)
            {
                --x.left; const float want = x.left > 0 ? 1.0f : 0.0f; x.env += (want - x.env) * (want > 0.5f ? 0.03f : bell ? 0.0008f : 0.004f); x.ring *= ring; float a = 0, b = 0; const float bub = kind == 3 ? inc * (1.0f + 0.9f * std::exp (-x.age * 55.0f)) : inc;
                auto osc = [&] (int c, float mul) { float& p = x.p[c]; const float q = bub * mul; p = wrapF (p + q); switch (kind) { case 0: return sawWave (p, q); case 1: return pulseWave (p, 0.25f, q) * 0.7f; case 2: return (std::sin (kTau * p) + 0.5f * std::sin (kTau * wrapF (p * 4.0f)) * x.ring + 0.3f * std::sin (kTau * wrapF (p * 9.0f)) * x.ring * x.ring) * x.ring * 1.1f; case 3: return std::sin (kTau * p + 1.2f * std::sin (kTau * p) * env) * 1.1f; case 4: return (std::sin (kTau * p) + 0.7f * std::sin (kTau * wrapF (p * 2)) + 0.6f * std::sin (kTau * wrapF (p * 3)) + 0.3f * std::sin (kTau * wrapF (p * 6))) * 0.6f; case 5: return (sawWave (p, q) * 0.5f + std::sin (kTau * p) * 0.8f) * x.ring; default: return pulseWave (p, 0.5f + 0.35f * std::sin (x.age * 9.0f + (float) c), q) * 0.6f + sawWave (p, q) * 0.5f; } };
                const float m = osc (0, 1); a = b = m; if (fat > 0.01f) { const float d = 0.004f + 0.014f * fat; a += osc (1, 1 + d) * fat; b += osc (2, 1 - d) * fat; a += osc (3, 1 - d * 0.6f) * fat * 0.7f; b += osc (4, 1 + d * 0.6f) * fat * 0.7f; } if (kind == 6) { const float s = osc (5, 0.5f); a += s * 0.7f; b += s * 0.7f; }
                const float g = x.env * x.vel / (1.0f + fat); l[i] += x.lp[0].lowpass (a) * g; r[i] += x.lp[1].lowpass (b) * g; x.age += dt;
            }
            if (x.left <= 0 && x.env < 0.0004f) x.on = false;
        }
        for (int i = 0; i < n; ++i) { const double b = free_ ? keyBeat : t.ppq + t.beatsPerSample * i; const float d = 1.0f - pu * std::exp (-(float) wrap1 (b) * 5.0f); duck += (d - duck) * 0.01f; l[i] *= duck * 0.5f; r[i] *= duck * 0.5f; }
        os.process (l, r, n, [] (float x, int) { return std::tanh (x * 1.1f); }); space.process (l, r, n, v[echo] / 100.0f, v[room] / 100.0f, t);
    }
    void save (juce::ValueTree& t) override { t.setProperty ("steps", writeSteps (steps), nullptr); }
    void load (const juce::ValueTree& t) override { readSteps (steps, t["steps"].toString(), kRows); }
    juce::MidiFile midi (const std::vector<float>& v) const
    {
        static const double sizes[] = { 0.5, 0.25, 1.0 / 6.0, 0.125 }; const double size = sizes[(int) v[speed]]; juce::MidiMessageSequence s; const int set = std::max (1, (int) v[chords]); const int all = juce::roundToInt (16.0 / size);
        for (int k = 0; k < all; ++k) { const auto& q = steps[(size_t) (k % kSteps)]; if (q.row < 0) continue; int c[3]; chordOf (set - 1, (int) (k * size / 4 + 1e-6), (int) v[key], c); const int note = juce::jlimit (0, 127, noteAt (c, 3, q.row) + 12 * ((int) v[octaves] - 2)); const double at = (k + (k & 1 ? 0.34 * v[swing] / 100.0 : 0.0)) * size * 960; s.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8) (q.a ? 115 : 80)), at); s.addEvent (juce::MidiMessage::noteOff (1, note), at + size * 960 * (q.b ? 1.0 : std::max (0.1, v[length] / 100.0 * 0.95))); }
        s.addEvent (juce::MidiMessage::endOfTrack(), 16 * 960); s.updateMatchedPairs(); juce::MidiFile f; f.setTicksPerQuarterNote (960); f.addTrack (s); return f;
    }
    std::unique_ptr<juce::Component> createExtra (FxProcessor& p) override { return std::make_unique<Panel> (*this, p); }
private:
    struct Voice { bool on = false; int note = 60, left = 0, stamp = 0; float vel = 1, env = 0, age = 0, ring = 1, p[6] {}; Filter lp[2]; };
    void start (int note, float vel, int len, const float*) { auto* b = &voices[0]; for (auto& x : voices) { if (! x.on) { b = &x; break; } if (x.stamp < b->stamp) b = &x; } *b = {}; b->on = true; b->note = juce::jlimit (12, 120, note); b->vel = vel; b->left = std::max (32, len); b->stamp = ++stamp; for (int k = 0; k < 6; ++k) b->p[k] = 0.17f * (float) k; newest = b; }
    class Panel : public juce::Component
    {
    public:
        Panel (ArpAttack& e, FxProcessor& p) : board (kSteps, kRows, e.shown),
            midiButton ("Drag MIDI", "Four bars as notes.", [&e, &p] { auto m = e.midi (valuesOf (p)); return writeMidiFile (m, dragFile ("Arp Attack.mid")); }),
            wavButton ("Drag audio", "Four bars as sound.", [&e, &p] { ArpAttack copy; juce::ValueTree t ("t"); e.save (t); copy.load (t); auto v = valuesOf (p); if (v[chords] < 0.5f) v[chords] = 1; return writeWavFile (renderEngine (copy, v, e.bpm.load(), 16.0), 48000.0, dragFile ("Arp Attack " + juce::String (juce::roundToInt (e.bpm.load())) + " bpm.wav")); })
        {
            board.get = [&e] (int k) { return e.steps[(size_t) k].row.load(); }; board.set = [&e] (int k, int q) { e.steps[(size_t) k].row = q; }; board.rowName = [] (int q) { return "Note " + juce::String (q + 1); }; board.width = [&e] (int k) { return e.steps[(size_t) k].b ? 1.2f : 1.0f; };
            board.extras = { { "Loud", [&e] (int k) { return e.steps[(size_t) k].a.load(); }, [&e] (int k) { e.steps[(size_t) k].a = ! e.steps[(size_t) k].a; } }, { "Join", [&e] (int k) { return e.steps[(size_t) k].b.load(); }, [&e] (int k) { e.steps[(size_t) k].b = ! e.steps[(size_t) k].b; } } };
            fresh.setTooltip ("Draws a new pattern."); fresh.onClick = [&e] { e.surprise (juce::Random::getSystemRandom()); }; for (auto* c : std::initializer_list<juce::Component*> { &board, &fresh, &midiButton, &wavButton }) addAndMakeVisible (c);
        }
        void resized() override { auto r = getLocalBounds().withTrimmedRight (4); layRow (r.removeFromBottom (34), { &fresh, &midiButton, &wavButton }, 10); r.removeFromBottom (6); board.setBounds (r); }
    private:
        StepBoard board; juce::TextButton fresh { "New pattern" }; DragButton midiButton, wavButton;
    };
    std::array<Voice, kVoices> voices; Voice* newest = nullptr; Space space; Oversampled os; Noise noise; std::array<char, 128> held {}, kept {}; int down = 0, order = 0, stamp = 0; juce::int64 last = -1; double keyBeat = 0; float bend = 0, duck = 1;
};
} // namespace msg::fx
