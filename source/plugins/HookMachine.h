#pragma once
#include "plugins/IdolSynth.h"
#include "fx/DragOut.h"

namespace msg::fx
{
// Writes melodies, chords and bass lines that fit together. The same seed always writes the same song.
class HookMachine : public Engine
{
public:
    enum { busy, key, scale, mood, bars, parts, play, jumps, repeat, height, swing, bright, leadSound, chordSound, bassSound, leadVol, chordVol, bassVol };
    enum Part { Melody, Chords, Bass, kParts };

    struct Note { int part = 0; float start = 0, length = 0; int pitch = 60; float vel = 0.8f; };   // times in beats
    struct Song { std::array<Note, 512> notes {}; int count = 0; float beats = 16.0f; void add (Note n) { if (count < (int) notes.size()) notes[(size_t) count++] = n; } };

    static const Info& info()
    {
        static const Info i {
            "Hook Machine", "Writes hooks for you: a melody, chords and a bass line that fit together. Click New idea until you love one, then drag it into your song.",
            {
                { "busy", "Busy", "How many notes the melody has.", 0, 100, 50, "%" },
                choice ("key", "Key", "The key of your song.", keyNames(), 9),
                choice ("scale", "Scale", "Minor is sad or dark. Major is happy. Five notes always sounds good.", { "Minor", "Major", "Five notes", "Harmonic minor", "Dreamy (Lydian)" }, 0),
                choice ("mood", "Mood", "The kind of chords and rhythm it writes.", { "Hyperpop", "Scenecore", "Ravecore", "Trap", "Sad", "Anime" }, 0),
                choice ("bars", "Length", "How long the idea is before it repeats.", { "2 bars", "4 bars", "8 bars" }, 1, 1),
                choice ("parts", "Write", "Which parts you hear and drag out.", { "Everything", "Only melody", "Only chords", "Only bass", "Chords and bass" }, 0, 1),
                choice ("play", "Play", "When it plays.", { "With my DAW", "All the time", "While I hold a key" }, 0, 1),

                { "jumps", "Jumps", "Small steps are easy to sing. Big jumps sound like a game.", 0, 100, 35, "", {}, 1 },
                { "repeat", "Catchy", "High repeats the same small idea, so it gets stuck in your head.", 0, 100, 70, "", {}, 1 },
                { "height", "Height", "Moves the melody up or down.", -12, 12, 0, "st", {}, 1 },
                { "swing", "Swing", "Makes it bounce.", 0, 100, 0, "", {}, 1 },

                { "bright", "Bright", "Opens up all the sounds.", 0, 100, 62, "", {}, 2 },
                choice ("leadsound", "Melody sound", "What plays the melody.", { "Sugar lead", "Phone bells", "Trance pluck", "Boss fight", "Toy piano", "Scene scream" }, 0, 2),
                choice ("chordsound", "Chord sound", "What plays the chords.", { "Hyperpop saws", "Pumping pad", "Rave stab", "Angel choir" }, 0, 2),
                choice ("basssound", "Bass sound", "What plays the bass.", { "Reese", "Growl", "Clean sub" }, 0, 2),
                { "leadvol", "Melody volume", "How loud the melody is.", 0, 100, 70, "", {}, 2 },
                { "chordvol", "Chord volume", "How loud the chords are.", 0, 100, 50, "", {}, 2 },
                { "bassvol", "Bass volume", "How loud the bass is.", 0, 100, 65, "", {}, 2 },
            },
            {
                { "Sugar Rush", "Bright and catchy.", { { "scale", 1 }, { "output", 3.5f } } },
                { "Crying in the Club", "Sad chords, busy melody.", { { "mood", 4 }, { "busy", 60 }, { "chordsound", 1 }, { "output", 3 } } },
                { "Rave Anthem", "Big stabs and an off beat bass.", { { "mood", 2 }, { "chordsound", 2 }, { "leadsound", 2 }, { "busy", 70 }, { "basssound", 1 }, { "output", 3.5f } } },
                { "Scene Kid", "Fast, high and dramatic.", { { "mood", 1 }, { "leadsound", 5 }, { "jumps", 60 }, { "busy", 65 }, { "scale", 3 } } },
                { "Dark Trap Bells", "Space between the notes.", { { "mood", 3 }, { "leadsound", 1 }, { "busy", 25 }, { "chordvol", 25 }, { "basssound", 2 }, { "output", 5 } } },
                { "Opening Theme", "Like the start of a cartoon.", { { "mood", 5 }, { "scale", 1 }, { "leadsound", 0 }, { "busy", 55 }, { "bars", 2 }, { "output", 2.5f } } },
                { "Final Boss", "An 8 bit battle.", { { "mood", 2 }, { "leadsound", 3 }, { "busy", 90 }, { "jumps", 70 }, { "scale", 3 } } },
                { "Lullaby", "Slow and pretty.", { { "mood", 4 }, { "leadsound", 4 }, { "chordsound", 3 }, { "busy", 15 }, { "scale", 4 }, { "basssound", 2 }, { "output", 5 } } },
            }, { "Idea", "Writing", "Sounds" }, true, 0, 330, 0 };
        return i;
    }

    HookMachine() { for (auto& b : bank) b.reserve (8); fillBank(); }

    //==============================================================================
    static const std::array<std::vector<int>, 5>& scales()
    {
        static const std::array<std::vector<int>, 5> s { { { 0, 2, 3, 5, 7, 8, 10 }, { 0, 2, 4, 5, 7, 9, 11 }, { 0, 2, 3, 5, 7, 8, 10 }, { 0, 2, 3, 5, 7, 8, 11 }, { 0, 2, 4, 6, 7, 9, 11 } } };
        return s;
    }
    // A step on the scale to semitones above the key. Steps may be below zero.
    static int semis (int scaleIndex, int degree)
    {
        const auto& s = scales()[(size_t) scaleIndex];
        const int oct = degree >= 0 ? degree / 7 : -((6 - degree) / 7);
        return s[(size_t) (degree - oct * 7)] + 12 * oct;
    }

    // Writes the whole idea. Uses no memory of its own, so the sound thread can call it too.
    static void write (Song& song, const float* v, juce::uint32 chordSeed, juce::uint32 tuneSeed)
    {
        song.count = 0;
        const int sc = (int) v[scale], md = (int) v[mood], nBars = 2 << (int) v[bars], root = 48 + (int) v[key] - ((int) v[key] > 6 ? 12 : 0);
        song.beats = (float) nBars * 4.0f;
        const bool major = sc == 1 || sc == 4;
        Dice c { chordSeed * 7919u + 13u }, m { tuneSeed * 104729u + 71u };
        // Chords, as steps of the scale. 0 is home.
        static const int minorSets[][4] = { { 0, 5, 2, 6 }, { 5, 6, 0, 0 }, { 5, 6, 0, 2 }, { 0, 3, 5, 6 }, { 0, 6, 5, 6 }, { 0, 5, 3, 6 }, { 5, 2, 6, 0 }, { 0, 2, 6, 3 }, { 3, 5, 0, 6 }, { 0, 0, 5, 6 } };
        static const int majorSets[][4] = { { 3, 4, 2, 5 }, { 0, 4, 5, 3 }, { 5, 3, 0, 4 }, { 3, 4, 5, 0 }, { 0, 5, 3, 4 }, { 3, 0, 4, 5 }, { 0, 2, 3, 4 }, { 3, 4, 0, 5 }, { 1, 4, 0, 5 }, { 0, 3, 5, 4 } };
        const auto& set = (major ? majorSets : minorSets)[c.below (10)];
        const float chordLen = nBars == 2 ? 2.0f : 4.0f;
        const int chordCount = (int) (song.beats / chordLen);
        auto chordAt = [&] (float beat) { const int k = std::min (chordCount - 1, (int) (beat / chordLen)); return k == 7 && ! major ? 6 : set[k % 4]; };
        const bool sevenths = md == 0 || md == 4 || md == 5;
        const int chordRhythm = md == 2 ? 1 + c.below (2) : md == 1 ? 3 : md == 5 ? c.below (2) * 3 : md == 3 ? 0 : c.below (3) == 0 ? 2 : 0;
        const int bassRhythm = md == 2 ? 0 : md == 1 ? 1 : md == 3 ? 2 : md == 4 ? 3 : 1 + c.below (3);

        for (int k = 0; k < chordCount; ++k)
        {
            const float at = (float) k * chordLen;
            const int deg = chordAt (at);
            // Chord notes, folded into one octave so the hand does not jump about.
            int tones[4]; const int count = sevenths ? 4 : 3;
            for (int q = 0; q < count; ++q) { int p = root + semis (sc, deg + q * 2); while (p > root + 14) p -= 12; while (p < root + 3) p += 12; tones[q] = p; }
            auto strum = [&] (float when, float len, float vel) { for (int q = 0; q < count; ++q) song.add ({ Chords, when, len, tones[q], vel }); };
            static const char* patterns[] = { "", "0010001000100010", "2002002000200200", "2020202020202020" };
            if (chordRhythm == 0) strum (at, chordLen - 0.05f, 0.75f);
            else for (int s = 0; s < (int) (chordLen * 4.0f); ++s) if (const int lev = patterns[chordRhythm][s % 16] - '0'; lev > 0) strum (at + (float) s * 0.25f, chordRhythm == 3 ? 0.42f : 0.3f, lev == 2 ? 0.85f : 0.8f);

            const int low = root + semis (sc, deg) - 12, lowPitch = low > 48 ? low - 12 : low;
            static const char* bass[] = { "0010001000100010", "2020202020202020", "2000000200200000", "2000000000000000" };
            for (int s = 0; s < (int) (chordLen * 4.0f); ++s)
                if (const int lev = bass[bassRhythm][s % 16] - '0'; lev > 0)
                {
                    const bool up = bassRhythm < 2 && s % 8 == 6 && c.below (2) == 0;
                    const float len = bassRhythm == 3 ? chordLen - 0.05f : bassRhythm == 2 ? (s % 16 == 0 ? 1.6f : s % 16 == 7 ? 0.7f : 1.4f) : 0.4f;
                    song.add ({ Bass, at + (float) s * 0.25f, std::min (len, at + chordLen - (at + (float) s * 0.25f)), lowPitch + (up ? 12 : 0), 0.85f });
                }
        }

        // The melody: write one bar of rhythm and shape, then repeat it with changes, like most hooks do.
        struct Cell { bool on; int move; };
        std::array<Cell, 16> ideas[2];
        const float dens = 0.12f + 0.75f * v[busy] / 100.0f, jump = v[jumps] / 100.0f, sticky = v[repeat] / 100.0f;
        static const float strong[16] = { 1.0f, 0.12f, 0.45f, 0.5f, 0.75f, 0.12f, 0.75f, 0.35f, 0.7f, 0.15f, 0.6f, 0.5f, 0.75f, 0.12f, 0.65f, 0.25f };
        for (auto& idea : ideas)
        {
            int on = 0;
            for (int s = 0; s < 16; ++s)
            {
                const bool hit = (s == 0 && m.next() < 0.85f) || m.next() < strong[s] * dens * 1.35f;
                const int big = m.next() < jump * 0.6f ? 2 + m.below (4) : m.below (3);
                idea[(size_t) s] = { hit, m.next() < 0.5f ? big : -big };
                on += hit ? 1 : 0;
            }
            for (int s : { 0, 6, 10, 4 }) if (on < 3 && ! idea[(size_t) s].on) { idea[(size_t) s].on = true; ++on; }
        }
        const int centre = 7 + m.below (4);
        const int startDeg = centre;
        const bool five = sc == 2;
        auto allowed = [&] (int d) { const int q = ((d % 7) + 7) % 7; return ! five || (q != 1 && q != 5); };
        int first = song.count;
        for (int b = 0; b < nBars; ++b)
        {
            const bool answer = b % 4 == 3 || (nBars == 2 && b == 1);
            const auto& idea = ideas[(b % 2 == 1 && m.next() > sticky) || (answer && m.next() > 0.35f) ? 1 : 0];
            Dice twist { tuneSeed * 31u + (juce::uint32) b * 977u };
            int deg = startDeg;
            for (int s = 0; s < 16; ++s)
            {
                auto cell = idea[(size_t) s];
                if (twist.next() > 0.55f + 0.45f * sticky) cell.on = ! cell.on && strong[s] > 0.3f;
                if (twist.next() > 0.6f + 0.4f * sticky) cell.move = -cell.move;
                if (! cell.on) continue;
                const float at = (float) b * 4.0f + (float) s * 0.25f;
                deg += cell.move;
                if (deg > centre + 6) deg -= 5;
                if (deg < centre - 5) deg += 5;
                // On the strong beats, land on a note of the chord.
                if (s % 4 == 0)
                {
                    const int ch = chordAt (at);
                    for (int d = 0; d < 7; ++d)
                    {
                        const int tryDeg = deg + ((d & 1) ? (d + 1) / 2 : -(d / 2)), q = (((tryDeg - ch) % 7) + 7) % 7;
                        if ((q == 0 || q == 2 || q == 4) && allowed (tryDeg)) { deg = tryDeg; break; }
                    }
                }
                while (! allowed (deg)) ++deg;
                song.add ({ Melody, at, 0.25f, root + semis (sc, deg) + (int) v[height], s % 4 == 0 ? 0.95f : 0.75f });
            }
        }
        // Each note lasts until the next one, or a little less.
        for (int i = first; i < song.count; ++i)
        {
            const float next = i + 1 < song.count ? song.notes[(size_t) i + 1].start : song.beats;
            song.notes[(size_t) i].length = juce::jlimit (0.2f, 1.75f, (next - song.notes[(size_t) i].start) * 0.92f);
        }
        const float push = 0.25f * 0.34f * v[swing] / 100.0f;
        if (push > 0.0f)
            for (int i = 0; i < song.count; ++i)
            {
                auto& n = song.notes[(size_t) i];
                if (((int) std::round (n.start * 4.0f) & 1) == 1) { n.start += push; n.length = std::max (0.1f, n.length - push); }
            }
    }

    static bool uses (int choiceIndex, int part)
    {
        static const bool t[5][kParts] = { { true, true, true }, { true, false, false }, { false, true, false }, { false, false, true }, { false, true, true } };
        return t[choiceIndex][part];
    }

    //==============================================================================
    void prepare (double rate) override
    {
        for (auto& s : synths) { s.sr = rate; s.prepare (rate); }
        for (auto& o : sounding) o = {};
        written = false; lastPos = -1.0; keyHeld = -1; running = false;
        for (auto& g : gains) g = 0.0f;
    }
    int latency() const override { return synths[0].latency(); }
    void noteOn (int note, float) override { keyHeld = note; }
    void noteOff (int note) override { if (note == keyHeld) keyHeld = -1; }
    void allNotesOff() override { keyHeld = -1; }

    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        bpm.store (t.bpm, std::memory_order_relaxed);
        // Write it again whenever a writing knob or the seed changes.
        std::array<float, height + 2> now {};
        for (int k = 0; k <= swing; ++k) now[(size_t) k] = k == play || k == parts ? 0.0f : std::round (v[k]);
        const auto cs = chordSeed.load(), ts = tuneSeed.load();
        if (! written || now != wrote || cs != wroteChord || ts != wroteTune)
        {
            wrote = now; wroteChord = cs; wroteTune = ts; written = true;
            write (song, now.data(), cs, ts);
            silence();
        }
        const int mode = (int) v[play];
        const bool run = mode == 1 || (mode == 0 && t.playing) || (mode == 2 && keyHeld >= 0);
        if (mode == 2 && run && ! running) held = 0.0;
        if (! run && running) silence();
        running = run;
        const double pos = run ? std::fmod (mode == 2 ? held : std::max (0.0, t.ppq), (double) song.beats) : -1.0, step = t.beatsPerSample * n;
        shown.store ((float) pos, std::memory_order_relaxed);
        if (run)
        {
            held += step;
            const int shift = mode == 2 ? ((keyHeld - (int) v[key]) % 12 + 12) % 12 : 0;
            if (std::abs (pos - lastPos) > step * 2.0 + 1.0e-6 && lastPos >= 0.0) silence();   // the song jumped
            for (auto& o : sounding) if (o.on && (o.left -= step) <= 0.0) { synths[o.part].noteOff (o.pitch); o.on = false; }
            for (int i = 0; i < song.count; ++i)
            {
                const auto& q = song.notes[(size_t) i];
                if (! uses ((int) v[parts], q.part)) continue;
                double at = q.start - pos;
                if (at < 0.0) at += song.beats;
                if (at >= step) continue;
                const int pitch = q.pitch + shift - (shift > 6 ? 12 : 0);
                synths[q.part].noteOn (pitch, q.vel);
                for (auto& o : sounding) if (! o.on) { o = { true, q.part, pitch, (double) q.length }; break; }
            }
            lastPos = std::fmod (pos + step, (double) song.beats);
        }
        else lastPos = -1.0;

        const int choices[kParts] = { (int) v[leadSound], (int) v[chordSound], (int) v[bassSound] };
        std::fill (l, l + n, 0.0f); std::fill (r, r + n, 0.0f);
        float a[kChunk], b[kChunk];
        for (int p = 0; p < kParts; ++p)
        {
            auto& values = bank[(size_t) p][(size_t) choices[p]];
            values[0] = v[bright];
            synths[p].process (a, b, n, values.data(), t);
            const float g = std::pow (v[leadVol + p] / 100.0f, 1.5f) * (p == Chords ? 1.0f : 1.15f);
            for (int i = 0; i < n; ++i) { gains[p] += (g - gains[p]) * 0.01f; l[i] += a[i] * gains[p]; r[i] += b[i] * gains[p]; }
        }
        for (int i = 0; i < n; ++i) { l[i] = softCeiling (l[i]); r[i] = softCeiling (r[i]); }
    }

    //==============================================================================
    Song current (const std::vector<float>& v) const
    {
        std::vector<float> now (v);
        for (auto& x : now) x = std::round (x);
        Song s; write (s, now.data(), chordSeed.load(), tuneSeed.load());
        return s;
    }

    juce::MidiFile midi (const std::vector<float>& v) const
    {
        const auto s = current (v);
        juce::MidiFile f; f.setTicksPerQuarterNote (960);
        static const char* names[] = { "Melody", "Chords", "Bass" };
        for (int p = 0; p < kParts; ++p)
        {
            if (! uses ((int) v[parts], p)) continue;
            juce::MidiMessageSequence q;
            q.addEvent (juce::MidiMessage::textMetaEvent (3, names[p]));
            for (int i = 0; i < s.count; ++i)
            {
                const auto& n = s.notes[(size_t) i];
                if (n.part != p) continue;
                q.addEvent (juce::MidiMessage::noteOn (1, n.pitch, (juce::uint8) (n.vel * 127.0f)), n.start * 960.0);
                q.addEvent (juce::MidiMessage::noteOff (1, n.pitch), (n.start + n.length) * 960.0);
            }
            q.updateMatchedPairs();
            q.addEvent (juce::MidiMessage::endOfTrack(), s.beats * 960.0);
            f.addTrack (q);
        }
        return f;
    }

    void newIdea (bool tune, bool chords)
    {
        auto& rng = juce::Random::getSystemRandom();
        history.push_back ({ chordSeed.load(), tuneSeed.load() });
        if (history.size() > 200) history.erase (history.begin());
        if (tune) tuneSeed = (juce::uint32) rng.nextInt (1000000);
        if (chords) chordSeed = (juce::uint32) rng.nextInt (1000000);
    }
    void back() { if (history.empty()) return; chordSeed = history.back().first; tuneSeed = history.back().second; history.pop_back(); }

    void presetChosen (int index) override { chordSeed = (juce::uint32) (index * 17 + 3); tuneSeed = (juce::uint32) (index * 29 + 5); }
    void surprise (juce::Random&) override { newIdea (true, true); }
    void save (juce::ValueTree& t) override { t.setProperty ("chords", (juce::int64) chordSeed.load(), nullptr); t.setProperty ("tune", (juce::int64) tuneSeed.load(), nullptr); }
    void load (const juce::ValueTree& t) override { chordSeed = (juce::uint32) (juce::int64) t["chords"]; tuneSeed = (juce::uint32) (juce::int64) t["tune"]; }

    std::unique_ptr<juce::Component> createExtra (FxProcessor& p) override { return std::make_unique<Panel> (*this, p); }

    std::atomic<juce::uint32> chordSeed { 3 }, tuneSeed { 5 };
    std::atomic<float> shown { -1.0f };
    std::atomic<double> bpm { 120.0 };

private:
    struct Dice
    {
        juce::uint32 s;
        float next() { s = s * 1664525u + 1013904223u; auto x = s; x ^= x >> 15; x *= 2246822519u; x ^= x >> 13; return (float) (x >> 8) / 16777216.0f; }
        int below (int n) { return std::min (n - 1, (int) (next() * (float) n)); }
    };
    struct Sounding { bool on = false; int part = 0, pitch = 60; double left = 0.0; };

    void silence() { for (auto& o : sounding) o = {}; for (auto& s : synths) s.allNotesOff(); lastPos = -1.0; }

    // The sounds come from Idol Synth's own presets.
    void fillBank()
    {
        auto get = [] (const char* name, std::initializer_list<std::pair<const char*, float>> extra = {}) { return IdolSynth::presetValues (name, extra); };
        bank[Melody] = { get ("Sugar Lead"), get ("Phone Bells", { { "octave", 2 } }), get ("Trance Pluck"), get ("Boss Fight", { { "arp", 0 } }), get ("Toy Piano", { { "octave", 2 } }), get ("Scene Scream", { { "octave", 2 } }) };
        bank[Chords] = { get ("Hyperpop Saws"), get ("Pumping Pad"), get ("Rave Stab"), get ("Angel Choir") };
        bank[Bass] = { get ("Reese", { { "octave", 2 } }), get ("Growl Bass", { { "octave", 2 } }), get ("Reese", { { "octave", 2 }, { "sub", 100 }, { "cutoff", 220 }, { "bite", 0 }, { "wide", 0 } }) };
    }

    class Panel : public juce::Component, private juce::Timer
    {
    public:
        Panel (HookMachine& e, FxProcessor& p) : engine (e), proc (p),
            midiButton ("Drag MIDI", "The notes, one track for each part.", [this] { auto m = engine.midi (valuesOf (proc)); return writeMidiFile (m, dragFile ("Hook Machine idea " + juce::String (engine.tuneSeed.load()) + ".mid")); }),
            wavButton ("Drag audio", "What you hear, as sound.", [this] { return audioFile(); })
        {
            auto button = [this] (juce::TextButton& b, const char* help, std::function<void()> f) { b.setTooltip (help); b.onClick = std::move (f); addAndMakeVisible (b); };
            button (idea, "Writes a new melody, chords and bass.", [this] { engine.newIdea (true, true); });
            button (tune, "Keeps the chords and writes a new melody.", [this] { engine.newIdea (true, false); });
            button (chords, "Keeps the melody and writes new chords and bass.", [this] { engine.newIdea (false, true); });
            button (undo, "Goes back to the idea before.", [this] { engine.back(); });
            idea.setToggleState (true, juce::dontSendNotification);
            addAndMakeVisible (midiButton); addAndMakeVisible (wavButton);
            startTimerHz (30);
        }
        void resized() override
        {
            const float w = (float) (getWidth() - 4 + 8) / 6.4f; float x = 0.0f;
            const std::pair<juce::Component*, float> row[] = { { &idea, 1.2f }, { &tune, 1.2f }, { &chords, 1.2f }, { &undo, 0.8f }, { &midiButton, 1.0f }, { &wavButton, 1.0f } };
            for (auto& [c, size] : row) { c->setBounds ((int) x, getHeight() - 38, (int) (w * size) - 8, 36); x += w * size; }
        }
        void paint (juce::Graphics& g) override
        {
            const auto v = valuesOf (proc);
            const auto song = engine.current (v);
            auto area = getLocalBounds().toFloat().withTrimmedBottom (48.0f).withTrimmedRight (4.0f);
            g.setColour (colours::soft); g.fillRoundedRectangle (area, 12.0f);
            const auto inner = area.reduced (10.0f, 10.0f);
            for (int b = 0; b <= (int) song.beats; ++b)
            {
                g.setColour (colours::ink.withAlpha (b % 4 == 0 ? 0.35f : 0.1f));
                g.fillRect (inner.getX() + inner.getWidth() * (float) b / song.beats, inner.getY(), 1.5f, inner.getHeight());
            }
            int lo = 127, hi = 0;
            for (int i = 0; i < song.count; ++i) if (uses ((int) v[parts], song.notes[(size_t) i].part)) { lo = std::min (lo, song.notes[(size_t) i].pitch); hi = std::max (hi, song.notes[(size_t) i].pitch); }
            const float h = inner.getHeight() / (float) std::max (12, hi - lo + 1), pos = engine.shown.load();
            const juce::Colour cols[] = { colours::pink, colours::teal, colours::yellow };
            for (int i = 0; i < song.count; ++i)
            {
                const auto& n = song.notes[(size_t) i];
                if (! uses ((int) v[parts], n.part)) continue;
                const juce::Rectangle<float> r (inner.getX() + inner.getWidth() * n.start / song.beats, inner.getBottom() - h * (float) (n.pitch - lo + 1), std::max (4.0f, inner.getWidth() * n.length / song.beats - 1.0f), std::max (4.0f, h - 1.0f));
                const bool live = pos >= n.start && pos < n.start + n.length;
                g.setColour (live ? colours::ink : cols[n.part]); g.fillRoundedRectangle (r, 3.0f);
                g.setColour (colours::ink); g.drawRoundedRectangle (r, 3.0f, 1.2f);
            }
            if (pos >= 0.0f) { g.setColour (colours::ink); g.fillRect (inner.getX() + inner.getWidth() * pos / song.beats, inner.getY(), 3.0f, inner.getHeight()); }
            g.setColour (colours::ink); g.drawRoundedRectangle (area.reduced (1.0f), 12.0f, 2.5f);
        }
    private:
        juce::File audioFile()
        {
            HookMachine copy; copy.chordSeed = engine.chordSeed.load(); copy.tuneSeed = engine.tuneSeed.load();
            auto v = valuesOf (proc); v[play] = 1.0f;
            const double tempo = engine.bpm.load();
            return writeWavFile (renderEngine (copy, v, tempo, 8.0 * (double) (1 << (int) v[bars])), 48000.0, dragFile ("Hook Machine idea " + juce::String (juce::roundToInt (tempo)) + " bpm.wav"));
        }
        void timerCallback() override { repaint(); }
        HookMachine& engine; FxProcessor& proc;
        juce::TextButton idea { "New idea" }, tune { "New melody" }, chords { "New chords" }, undo { "Go back" };
        DragButton midiButton, wavButton;
    };

    IdolSynth synths[kParts];
    std::array<std::vector<std::vector<float>>, kParts> bank;
    std::array<Sounding, 64> sounding;
    Song song;
    std::array<float, height + 2> wrote {};
    juce::uint32 wroteChord = 0, wroteTune = 0;
    std::vector<std::pair<juce::uint32, juce::uint32>> history;
    bool written = false, running = false;
    int keyHeld = -1;
    double lastPos = -1.0, held = 0.0;
    float gains[kParts] {};
};
} // namespace msg::fx
