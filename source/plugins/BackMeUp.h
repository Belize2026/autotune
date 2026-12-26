#pragma once
#include "fx/More.h"

namespace msg::fx
{
// Sing. It finds chords that fit and plays a band behind you.
class BackMeUp : public Engine
{
public:
    enum { band, me, loop, key, scale, chordsLike, bassLike, beatLike, chordVol, bassVol, beatVol, bright, duck, room };
    static constexpr int kBars = 8;

    static const Info& info()
    {
        static const Info i {
            "Back Me Up", "Sing with no music. It listens, finds chords that fit your melody, and plays chords, bass and a beat behind you.",
            {
                { "band", "Band", "How loud the whole band is.", 0, 100, 65, "%" },
                { "me", "My voice", "How loud you are.", 0, 100, 100, "%" },
                choice ("loop", "Loop", "How many bars before the chords start again.", { "2 bars", "4 bars", "8 bars" }, 1),
                choice ("key", "Key", "It finds this for you when you sing.", keyNames(), 9),
                choice ("scale", "Mood", "Major is happy, minor is sad.", scaleNames(), 1),
                choice ("chordslike", "Chords", "What plays the chords.", { "Soft pad", "Super saws", "Bouncy keys", "Organ", "Nothing" }, 1, 1),
                choice ("basslike", "Bass", "How the bass plays.", { "Long notes", "Bounce", "Between the kicks", "Nothing" }, 1, 1),
                choice ("beatlike", "Beat", "What the drums play.", { "Hyperpop", "Trap", "Rave", "Jersey", "Rock", "Nothing" }, 0, 1),
                { "chordvol", "Chords volume", "How loud the chords are.", 0, 100, 60, "", {}, 1 },
                { "bassvol", "Bass volume", "How loud the bass is.", 0, 100, 65, "", {}, 1 },
                { "beatvol", "Beat volume", "How loud the drums are.", 0, 100, 70, "", {}, 1 },
                { "bright", "Bright", "Dark or shiny chords.", 0, 100, 55, "", {}, 1 },
                { "duck", "Make room for me", "The band gets quieter when you sing.", 0, 100, 35, "", {}, 1 },
                { "room", "Room", "Puts the band in a space.", 0, 100, 25, "", {}, 1 },
            },
            {
                { "Hyperpop Band", "Super saws and a bouncy beat.", {} },
                { "Bedroom Demo", "Soft pad, no drums.", { { "chordslike", 0 }, { "basslike", 0 }, { "beatlike", 5 }, { "room", 50 }, { "chordvol", 32 } } },
                { "Trap Sad", "Slow and dark.", { { "chordslike", 2 }, { "basslike", 0 }, { "beatlike", 1 }, { "bright", 35 } } },
                { "Rave Night", "Kick on every beat.", { { "basslike", 2 }, { "beatlike", 2 }, { "bright", 80 } } },
                { "Jersey Bounce", "Club kicks.", { { "chordslike", 2 }, { "beatlike", 3 }, { "bright", 65 } } },
                { "Scene Band", "Organ and rock drums.", { { "chordslike", 3 }, { "basslike", 1 }, { "beatlike", 4 } } },
            }, { "Chords", "Band" }, false, 0, 216, 0, false };
        return i;
    }
    BackMeUp() { static const int d[] = { 0, 5, 2, 6 }; for (int k = 0; k < kBars; ++k) degrees[(size_t) k] = d[k % 4]; }
    bool belongsToSong (const juce::String& id) const override { return id == "key" || id == "scale" || id == "loop" || id == "me"; }
    std::array<std::atomic<int>, kBars> degrees; std::atomic<bool> learning { false }, forget { false }; std::atomic<int> nowBar { -1 }; std::atomic<double> bpm { 120 }, sungBars { 0 }; std::array<std::atomic<float>, kBars * 12> sung {};
    static int loopOf (float v) { return 2 << (int) v; }
    static bool minorOf (float v) { return v > 0.5f; }

    // What fits best? Looks at every chord in every bar, and at how nicely each one leads to the next.
    struct Guess { bool ok = false; int key = 9; bool minor = true; std::array<int, kBars> degrees {}; };
    Guess think (int bars) const
    {
        static const float major[12] = { 6.35f, 2.23f, 3.48f, 2.33f, 4.38f, 4.09f, 2.52f, 5.19f, 2.39f, 3.66f, 2.29f, 2.88f }, minor_[12] = { 6.33f, 2.68f, 3.52f, 5.38f, 2.60f, 3.53f, 2.54f, 4.75f, 3.98f, 2.69f, 3.34f, 3.17f };
        Guess g; float h[12] {}, sum = 0; for (int b = 0; b < bars; ++b) for (int k = 0; k < 12; ++k) { const float x = sung[(size_t) (b * 12 + k)].load(); h[k] += x; sum += x; } if (sum < 0.8f) return g; g.ok = true; float best = -9; for (int m = 0; m < 2; ++m) for (int q = 0; q < 12; ++q) { const auto* p = m ? minor_ : major; float mp = 0, mh = sum / 12, xy = 0, xx = 0, yy = 0; for (int k = 0; k < 12; ++k) mp += p[k] / 12; for (int k = 0; k < 12; ++k) { const float x = h[(k + q) % 12] - mh, y = p[k] - mp; xy += x * y; xx += x * x; yy += y * y; } const float c = xy / std::sqrt (std::max (1.0e-9f, xx * yy)); if (c > best) { best = c; g.key = q; g.minor = m == 1; } }
        auto score = [&] (int b, int d) { float all = 0, in = 0; for (int k = 0; k < 12; ++k) all += sung[(size_t) (b * 12 + k)].load(); for (int q = 0; q < 3; ++q) in += sung[(size_t) (b * 12 + (g.key + scaleStep (g.minor, d + q * 2)) % 12)].load() * (q == 0 ? 1.1f : 1.0f); static const float like[2][7] = { { 0.10f, -0.05f, -0.10f, 0.08f, 0.08f, 0.08f, -0.8f }, { 0.10f, -0.8f, 0.06f, 0.02f, 0.0f, 0.10f, 0.08f } }; float s = all > 0.05f ? in / all : 0.3f; s += like[g.minor ? 1 : 0][d]; if (b == 0 && d == 0) s += 0.12f; return s; };
        auto lead = [] (int a, int b) { const int m = ((b - a) % 7 + 7) % 7; return m == 0 ? -0.22f : m == 3 || m == 4 ? 0.05f : 0.0f; };
        float at[kBars][7] {}; int from[kBars][7] {}; for (int d = 0; d < 7; ++d) at[0][d] = score (0, d); for (int b = 1; b < bars; ++b) for (int d = 0; d < 7; ++d) { float m = -99; for (int p = 0; p < 7; ++p) { const float s = at[b - 1][p] + lead (p, d); if (s > m) { m = s; from[b][d] = p; } } at[b][d] = m + score (b, d); } int d = 0; for (int q = 1; q < 7; ++q) if (at[bars - 1][q] > at[bars - 1][d]) d = q; for (int b = bars - 1; b >= 0; --b) { g.degrees[(size_t) b] = d; d = from[b][d]; } for (int b = bars; b < kBars; ++b) g.degrees[(size_t) b] = g.degrees[(size_t) (b % bars)]; return g;
    }
    // One chord in every key sounds broken in pop. A close friend takes its place.
    static int nice (bool minor, int d) { return minor ? (d == 1 ? 3 : d) : (d == 6 ? 4 : d); }
    static juce::String chordName (int key_, bool minor, int d) { d = nice (minor, d); const int r = scaleStep (minor, d), third = scaleStep (minor, d + 2) - r, fifth = scaleStep (minor, d + 4) - r; return juce::String (keyNames()[(size_t) ((key_ + r) % 12)]) + (fifth == 6 ? " dim" : third == 3 ? "m" : ""); }
    static void notesOf (int key_, bool minor, int d, int* out) { d = nice (minor, d); for (int k = 0; k < 3; ++k) { int n = 48 + key_ + scaleStep (minor, d + k * 2); while (n > 67) n -= 12; while (n < 56) n += 12; out[k] = n; } std::sort (out, out + 3); }

    void prepare (double rate) override { ears.prepare (rate); for (auto& x : saws) x = {}; bassSm = 0; bassAge = 0; for (auto& f : lp) f.reset(); follow.setup (rate, 10, 250); follow.reset(); rm.prepare (rate); noise = {}; kick = snare = hat = 9; kickP = snareP = bassP = 0; bassEnv = 0; bassNote = 33; lastStep = -1; lastBar = -1; gate = 0; chordEnv = 0; pluck = 0; for (auto& f : hats) f.reset(); bassLp.reset(); lev = 1; }
    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        bpm.store (t.bpm, std::memory_order_relaxed); if (forget.exchange (false)) { for (auto& s : sung) s.store (0, std::memory_order_relaxed); sungBars = 0; } const int bars = loopOf (v[loop]), kind = (int) v[chordsLike], bs = (int) v[bassLike], bt = (int) v[beatLike]; const bool mi = minorOf (v[scale]), on = t.playing; const float dt = 1.0f / (float) sr, my = v[me] / 100.0f; if (! on) nowBar.store (-1, std::memory_order_relaxed);
        static const char* K[] = { "1000001000100000", "1000000000100100", "1000100010001000", "1000100010010010", "1000000010100000" }; static const char* H[] = { "1010101010111010", "1010101110101011", "0010001000100010", "0010101000101010", "1010101010101010" }; static const char* N[] = { "0000100000001001", "0000000010000000", "0000100000001000", "0000100000001000", "0000100000001000" }; static const char* B[] = { "1000000000000000", "1001001010010010", "0111011101110111" };
        const float br = v[bright] / 100.0f, cut = 300.0f * std::pow (40.0f, br * (kind == 2 ? 0.35f + 0.65f * pluck : 1.0f)); for (auto& f : lp) f.set (sr, cut, 0.8f); for (auto& f : hats) f.set (sr, 7000, 0.8f); bassLp.set (sr, 700, 0.7f); static const float chordGain[] = { 0.17f, 0.17f, 0.24f, 0.13f, 0 }; const float cg = chordGain[kind] * v[chordVol] / 60.0f, bg = 0.30f * v[bassVol] / 65.0f, dg = 0.55f * v[beatVol] / 70.0f, vol = std::pow (v[band] / 65.0f, 1.5f), wet = v[room] / 100.0f;
        for (int i = 0; i < n; ++i)
        {
            const float in = 0.5f * (l[i] + r[i]), e = follow.process (std::abs (in)); const double b = t.ppq + t.beatsPerSample * i; const auto bar64 = floorTo (b / 4.0); const int bar = modTo (bar64, bars);
            if (ears.push (in) && learning.load (std::memory_order_relaxed) && on) { if (ears.voiced && ears.since > 2) { const auto at = (size_t) (bar * 12 + modTo (juce::roundToInt (ears.note()), 12)); sung[at].store (sung[at].load (std::memory_order_relaxed) + 0.01f * std::min (1.0f, 0.4f + e * 3), std::memory_order_relaxed); } }
            gate += ((on && ! learning.load (std::memory_order_relaxed) ? 1.0f : 0.0f) - gate) * 0.002f; if (on)
            {
                if (learning.load (std::memory_order_relaxed) && lastBar != bar64) sungBars.store (sungBars.load (std::memory_order_relaxed) + 1, std::memory_order_relaxed);
                lastBar = bar64;
                const auto s64 = floorTo (b * 4.0); if (s64 != lastStep) { lastStep = s64; const int s = modTo (s64, 16), d = nice (mi, degrees[(size_t) bar].load (std::memory_order_relaxed)), ky = (int) v[key]; nowBar.store (bar, std::memory_order_relaxed); if (bt < 5) { if (K[bt][s] == '1') { kick = 0; kickP = 0; } if (N[bt][s] == '1') { snare = 0; snareP = 0; } if (H[bt][s] == '1') { hat = 0; hatLoud = s % 4 == 2 ? 1.0f : 0.6f; } } int c[3]; notesOf (ky, mi, d, c); if (s == 0 || (kind == 2 && (s == 3 || s == 6 || s == 10 || s == 12))) pluck = 1; for (int k = 0; k < 3; ++k) want[k] = (float) c[k]; int root = 24 + ky + scaleStep (mi, d); while (root > 40) root -= 12; while (root < 29) root += 12; bassWant = (float) root; if (bs < 3 && B[bs][s] == '1') { bassEnv = 1; bassAge = 0; } }
            }
            if (gate < 1.0e-5f) { l[i] *= my; r[i] *= my; continue; }
            // Chords. Three notes, each a small stack of waves.
            float a = 0, q = 0; pluck *= 1.0f - 5.5f * dt; if (kind < 4) for (int k = 0; k < 3; ++k) { auto& x = saws[k]; if (x.note < 1) x.note = want[k]; x.note += (want[k] - x.note) * 0.02f; if (k == 0 && (i & 7) == 0) for (auto& y : saws) y.inc = noteToHz (y.note) * dt; const float f = x.inc; static const float off[] = { 1.0f, 1.0065f, 0.9935f, 1.012f, 0.988f }; for (int u = 0; u < 5; ++u) { if (kind == 3 && u > 2) break; const float h = kind == 3 ? f * (float) (1 << u) : f * off[u]; x.p[u] = wrapF (x.p[u] + h); const float w = kind == 3 ? std::sin (kTau * x.p[u]) * 1.1f : kind == 0 ? (4.0f * std::abs (x.p[u] - 0.5f) - 1.0f) : sawWave (x.p[u], h) * 0.6f; a += w * (u & 1 ? 1.0f : 0.45f); q += w * (u & 1 ? 0.45f : 1.0f); } } if (kind == 2) { const float g = pluck * pluck; a *= g; q *= g; }
            a = lp[0].lowpass (a) * cg; q = lp[1].lowpass (q) * cg; const float kd = std::exp (-kick * 9.0f); const float pump = bt < 5 ? 1.0f - 0.55f * kd : 1.0f; a *= pump; q *= pump;
            bassNote += (bassWant - bassNote) * 0.01f; bassAge += dt; if (bs != 0) bassEnv *= 1.0f - (bs == 1 ? 5.0f : 9.0f) * dt; bassSm += ((bs < 3 ? bassEnv : 0.0f) - bassSm) * 0.01f; if ((i & 7) == 0) bassInc = noteToHz (bassNote) * dt; bassP = wrapF (bassP + bassInc); const float bass = (std::sin (kTau * bassP) * 0.9f + bassLp.lowpass (sawWave (bassP, bassInc)) * 0.45f) * bassSm * bg * pump;
            float dr = 0, hl = 0; if (kick < 0.6f) { kickP = wrapF (kickP + (48.0f + 210.0f * std::exp (-kick * 38.0f)) * dt); dr += std::tanh (std::sin (kTau * kickP) * 1.8f) * std::exp (-kick * 9.0f) * 0.95f; kick += dt; } const float nz = noise.next(); if (snare < 0.5f) { snareP = wrapF (snareP + 195.0f * dt); dr += (nz * 0.55f * std::exp (-snare * 17.0f) + std::sin (kTau * snareP) * 0.45f * std::exp (-snare * 24.0f)) * 0.8f; snare += dt; } if (hat < 0.3f) { hl = nz * std::exp (-hat * 55.0f) * 0.26f * hatLoud; hat += dt; } const float hx = hats[0].highpass (hl);
            lev += ((1.0f - v[duck] / 100.0f * std::min (0.85f, e * 5.0f)) - lev) * 0.002f; const float g = gate * vol * lev; float x = (a + bass + (dr + hx) * dg) * g, y = (q + bass + (dr + hx * 0.8f) * dg) * g, ra, rb; rm.process ((a + (dr * 0.12f + hx) * dg) * g * wet, (q + (dr * 0.12f + hx) * dg) * g * wet, 1.4f, 0.6f, 0.5f, ra, rb); l[i] = softCeiling (l[i] * my + x + ra); r[i] = softCeiling (r[i] * my + y + rb);
        }
    }
    void save (juce::ValueTree& t) override { juce::StringArray o; for (auto& d : degrees) o.add (juce::String (d.load())); t.setProperty ("chords", o.joinIntoString (" "), nullptr); }
    void load (const juce::ValueTree& t) override { const auto a = juce::StringArray::fromTokens (t["chords"].toString(), " ", ""); if (a.size() == kBars) for (int k = 0; k < kBars; ++k) degrees[(size_t) k] = juce::jlimit (0, 6, a[k].getIntValue()); }
    juce::MidiFile midi (const std::vector<float>& v) const
    {
        juce::MidiMessageSequence s; const int bars = loopOf (v[loop]); for (int b = 0; b < bars; ++b) { int c[3]; const int d = nice (minorOf (v[scale]), degrees[(size_t) b]); notesOf ((int) v[key], minorOf (v[scale]), d, c); int root = 24 + (int) v[key] + scaleStep (minorOf (v[scale]), d); while (root > 40) root -= 12; while (root < 29) root += 12; for (int q : { c[0], c[1], c[2], root }) { s.addEvent (juce::MidiMessage::noteOn (1, q, (juce::uint8) 96), b * 3840.0); s.addEvent (juce::MidiMessage::noteOff (1, q), (b + 1) * 3840.0 - 10); } } s.addEvent (juce::MidiMessage::endOfTrack(), bars * 3840.0); s.updateMatchedPairs(); juce::MidiFile f; f.setTicksPerQuarterNote (960); f.addTrack (s); return f;
    }
    std::unique_ptr<juce::Component> createExtra (FxProcessor& p) override { return std::make_unique<Panel> (*this, p); }
private:
    class Panel : public juce::Component, private juce::Timer
    {
    public:
        Panel (BackMeUp& e, FxProcessor& p) : engine (e), proc (p),
            midiButton ("Drag MIDI", "The chords and the bass as notes.", [&e, &p] { auto m = e.midi (valuesOf (p)); return writeMidiFile (m, dragFile ("Back Me Up.mid")); }), wavButton ("Drag band", "The band without your voice.", [&e, &p] { BackMeUp copy; juce::ValueTree t ("t"); e.save (t); copy.load (t); const auto v = valuesOf (p); return writeWavFile (renderEngine (copy, v, e.bpm.load(), loopOf (v[loop]) * 4.0), 48000.0, dragFile ("Back Me Up " + juce::String (juce::roundToInt (e.bpm.load())) + " bpm.wav")); })
        {
            learn.setTooltip ("Press this, then press play and sing your melody. The band goes quiet so it can hear you."); learn.onClick = [this] { if (! engine.learning) { engine.forget = true; engine.learning = true; say = {}; } else { engine.learning = false; use(); } refresh(); };
            fresh.setTooltip ("Gives you other chords that always work."); fresh.onClick = [this] { static const int sets[2][6][4] = { { { 0, 4, 5, 3 }, { 5, 3, 0, 4 }, { 3, 4, 5, 0 }, { 0, 5, 3, 4 }, { 3, 0, 4, 5 }, { 0, 3, 5, 4 } }, { { 0, 5, 2, 6 }, { 5, 6, 0, 0 }, { 0, 6, 5, 6 }, { 5, 2, 6, 0 }, { 0, 3, 5, 6 }, { 0, 2, 6, 3 } } }; const int m = minorOf (getControl (proc, "scale")) ? 1 : 0; turn = (turn + 1) % 6; for (int k = 0; k < kBars; ++k) engine.degrees[(size_t) k] = sets[m][turn][k % 4]; repaint(); };
            for (auto* c : std::initializer_list<juce::Component*> { &learn, &fresh, &midiButton, &wavButton }) addAndMakeVisible (c);
            refresh(); startTimerHz (15);
        }
        ~Panel() override { engine.learning = false; }
        void resized() override { auto r = getLocalBounds().withTrimmedRight (4); layRow (r.removeFromBottom (38), { &learn, &fresh, &midiButton, &wavButton }, 8); r.removeFromBottom (8); area = r; }
        void paint (juce::Graphics& g) override
        {
            g.setColour (colours::ink); g.setFont (font (15, true)); const bool on = engine.learning; g.drawFittedText (on ? (engine.sungBars.load() < 1 ? juce::String ("Now press play in your DAW and sing.") : "I hear you. " + juce::String ((int) engine.sungBars.load()) + " bars so far. Press I am done when you finish.") : say.isNotEmpty() ? say : juce::String ("Click a chord to change it. Right click goes back."), area.withHeight (24), juce::Justification::left, 1, 0.8f);
            const int n = loopOf (getControl (proc, "loop")), now = engine.nowBar.load(); for (int k = 0; k < n; ++k) { const auto b = box (k, n); g.setColour (k == now ? colours::yellow : on ? colours::soft : colours::tealLt); g.fillRoundedRectangle (b, 12); g.setColour (colours::ink); g.drawRoundedRectangle (b, 12, 2.5f); g.setFont (font (n > 4 ? 22.0f : 32.0f, true)); g.drawFittedText (on ? "?" : chordName ((int) getControl (proc, "key"), minorOf (getControl (proc, "scale")), engine.degrees[(size_t) k]), b.toNearestInt(), juce::Justification::centred, 1, 0.6f); g.setFont (font (12)); g.drawText ("Bar " + juce::String (k + 1), b.reduced (8, 5), juce::Justification::topLeft); }
        }
        void mouseDown (const juce::MouseEvent& e) override { const int n = loopOf (getControl (proc, "loop")); for (int k = 0; k < n; ++k) if (box (k, n).contains (e.position)) { const bool m = minorOf (getControl (proc, "scale")); int d = nice (m, engine.degrees[(size_t) k]); do d = (d + (e.mods.isPopupMenu() ? 6 : 1)) % 7; while (nice (m, d) != d); engine.degrees[(size_t) k] = d; } repaint(); }
        void use() { const auto g = engine.think (loopOf (getControl (proc, "loop"))); if (! g.ok) { say = "I did not hear enough singing. Press Learn my singing and try again."; return; } setControl (proc, "key", (float) g.key); setControl (proc, "scale", g.minor ? 1.0f : 0.0f); for (int k = 0; k < kBars; ++k) engine.degrees[(size_t) k] = g.degrees[(size_t) k]; say = "You sang in " + juce::String (keyNames()[(size_t) g.key]) + (g.minor ? " minor" : " major") + ". Press play and sing it again!"; }
    private:
        juce::Rectangle<float> box (int k, int n) const { const float w = ((float) area.getWidth() - 4) / (float) n; return { 2 + w * (float) k + 3, (float) area.getY() + 30, w - 6, (float) area.getHeight() - 32 }; }
        void refresh() { learn.setButtonText (engine.learning ? "I am done" : "Learn my singing"); repaint(); }
        void timerCallback() override { repaint(); }
        BackMeUp& engine; FxProcessor& proc; juce::TextButton learn, fresh { "Other chords" }; DragButton midiButton, wavButton; juce::Rectangle<int> area; juce::String say; int turn = 0;
    };
    struct Saw { float note = 0, inc = 0, p[5] {}; }; Saw saws[3]; VoicePitch ears; Filter lp[2], hats[1], bassLp; Envelope follow; Room rm; Noise noise; juce::int64 lastStep = -1, lastBar = -1; float want[3] { 57, 60, 64 }, kick = 9, snare = 9, hat = 9, hatLoud = 1, kickP = 0, snareP = 0, bassP = 0, bassInc = 0, bassEnv = 0, bassSm = 0, bassNote = 33, bassWant = 33, bassAge = 0, gate = 0, chordEnv = 0, pluck = 0, lev = 1;
};
} // namespace msg::fx
