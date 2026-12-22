#pragma once
#include "plugins/HookMachine.h"
#include "plugins/DrumLab.h"
#include "lab/NoteFinder.h"
#include "lab/SongFacts.h"
#include "lab/StemSplitter.h"
#include "lab/StretchReader.h"

namespace msg::fx
{
// Drop in a song. It splits into stems, chops, matches your speed and key, and turns melodies into notes.
class SampleLab : public Engine
{
public:
    enum { pitch, play, chop, matchSpeed, matchKey, myKey, backwards, whole, filter, vocals, drums, bass, other, fadeIn, fadeOut, lofi, pump, cloneSound, cloneVol };
    static constexpr int kMaxCuts = 64, kFirstKey = 36, kVoices = 10;
    static constexpr double kRate = 44100.0;

    static const Info& info()
    {
        static const Info i {
            "Sample Lab", "Drop in any song. It splits it into vocals, drums, bass and the rest, finds the key and speed, and lets you play the pieces.",
            {
                { "pitch", "Pitch", "Moves the sample up or down without changing its speed.", -12, 12, 0, "st" },
                choice ("play", "Play", "How you play the sample.", { "Chops on the keys", "Loop with my DAW", "Loop all the time", "One chop as a melody" }, 0, 1),
                choice ("chop", "Chop by", "Where it cuts. Hits cuts at every drum or note.", { "Hits", "1/2 beat", "1 beat", "2 beats", "1 bar" }, 2, 1),
                onOff ("matchspeed", "Match speed", "Fits the sample to the speed of your song.", true, 1),
                onOff ("matchkey", "Match key", "Moves the sample into the key of your song.", false, 1),
                choice ("mykey", "My key", "The key of your song. Used when Match key is on.",
                        { "C major", "C# major", "D major", "D# major", "E major", "F major", "F# major", "G major", "G# major", "A major", "A# major", "B major",
                          "C minor", "C# minor", "D minor", "D# minor", "E minor", "F minor", "F# minor", "G minor", "G# minor", "A minor", "A# minor", "B minor" }, 21, 1),
                onOff ("backwards", "Backwards", "Plays it in reverse.", false, 1),
                onOff ("whole", "Keep playing", "Each key plays on past the end of its chop until you let go.", false, 1),
                { "filter", "Filter", "Left is muffled, right is thin. The middle is off.", -100, 100, 0, "", {}, 1 },

                { "vocals", "Vocals", "How much of the voice you hear.", 0, 100, 100, "", {}, 2 },
                { "drums", "Drums", "How much of the drums you hear.", 0, 100, 100, "", {}, 2 },
                { "bass", "Bass", "How much of the bass you hear.", 0, 100, 100, "", {}, 2 },
                { "other", "Everything else", "Synths, guitars and all the rest.", 0, 100, 100, "", {}, 2 },
                { "fadein", "Fade in", "How softly each chop starts.", 1, 500, 2, "ms", {}, 2 },
                { "fadeout", "Fade out", "How long it rings after you let go.", 5, 2000, 40, "ms", {}, 2 },
                { "lofi", "Old sampler", "Makes it gritty, like a 1990s sampler.", 0, 100, 0, "", {}, 2 },
                { "pump", "Pump", "Ducks on every beat of your song.", 0, 100, 0, "", {}, 2 },
                choice ("clonesound", "Clone sound", "A synth that plays the melody it found. Click Find melody first.", { "Sugar lead", "Phone bells", "Trance pluck", "Boss fight", "Toy piano", "Scene scream", "Hyperpop saws" }, 0, 2),
                { "clonevol", "Clone volume", "How loud that synth is. Turn the other parts down to hear only the clone.", 0, 100, 0, "", {}, 2 },
            },
            {
                { "Chop It", "Every beat on its own key.", {} },
                { "Loop It", "Loops in time with your song.", { { "play", 1 } } },
                { "Hit Hunter", "A key for every drum hit.", { { "chop", 0 }, { "vocals", 0 }, { "other", 0 }, { "bass", 0 } } },
                { "Vocal Chops", "Only the voice, up high.", { { "drums", 0 }, { "bass", 0 }, { "other", 0 }, { "pitch", 5 }, { "chop", 1 } } },
                { "Play It Like a Synth", "One chop over the whole keyboard.", { { "play", 3 }, { "chop", 3 }, { "drums", 0 }, { "fadeout", 200 } } },
                { "Nightcore Flip", "High, bright and pumping.", { { "play", 1 }, { "pitch", 4 }, { "pump", 60 }, { "filter", 20 } } },
                { "Dusty Flip", "Slow, low and gritty.", { { "play", 1 }, { "pitch", -4 }, { "lofi", 65 }, { "filter", -25 } } },
                { "Melody Clone", "A synth copies the tune. Click Find melody.", { { "play", 1 }, { "clonevol", 80 }, { "vocals", 0 }, { "other", 0 } } },
            }, { "Song", "Chops", "Sound" }, true, 0, 480, 0 };
        return i;
    }

    //==============================================================================
    struct Song
    {
        juce::String name;
        juce::File file;
        lab::StemAudio audio;
        lab::SongFacts facts;
        bool split = false;
        std::array<std::vector<float>, 4> picture;     // the loudest point in every 512 samples
        double beat() const { return kRate * 60.0 / facts.bpm; }
        double barLength() const { return beat() * 4.0; }
    };
    using SongPtr = std::shared_ptr<Song>;
    struct Region { double start = 0.0; int bars = 4; };           // start in samples
    struct Cuts { int count = 0; std::array<double, kMaxCuts + 1> at {}; };

    SampleLab() { format.registerBasicFormats(); for (auto& n : { "Sugar Lead", "Phone Bells", "Trance Pluck", "Boss Fight", "Toy Piano", "Scene Scream", "Hyperpop Saws" }) cloneBank.push_back (IdolSynth::presetValues (n, { { "arp", 0 }, { "octave", 2 } })); }
    ~SampleLab() override { closing = true; cancel = true; pool.removeAllJobs (true, 20000); }

    // Where the chops start and end. Cheap, so both the screen and the sound thread work it out when needed.
    static Cuts makeCuts (const Song& s, const Region& r, int how)
    {
        Cuts c;
        const double end = std::min ((double) s.audio.length, r.start + s.barLength() * r.bars);
        if (how == 0)
        {
            c.at[0] = r.start; c.count = 1;
            for (auto h = std::lower_bound (s.audio.hits.begin(), s.audio.hits.end(), (int) r.start + 1500); h != s.audio.hits.end() && *h < end - 1500 && c.count < kMaxCuts; ++h) c.at[(size_t) c.count++] = *h;
        }
        else
        {
            static const double beats[] = { 1.0, 0.5, 1.0, 2.0, 4.0 };
            const double step = beats[how] * s.beat();
            for (double at = r.start; at < end - step * 0.25 && c.count < kMaxCuts; at += step) c.at[(size_t) c.count++] = at;
        }
        if (c.count == 0) { c.at[0] = r.start; c.count = 1; }
        c.at[(size_t) c.count] = std::min (end, how == 0 ? end : c.at[(size_t) c.count - 1] + (how == 1 ? 0.5 : how == 2 ? 1.0 : how == 3 ? 2.0 : 4.0) * s.beat());
        return c;
    }

    //==============================================================================
    void prepare (double rate) override
    {
        for (auto& v : voices) v = {};
        loop = {}; loopOn = false; loopEnv = 0.0f; chosen = 0; clone.sr = rate; clone.prepare (rate);
        for (int c = 0; c < 2; ++c) { lowF[c].reset(); highF[c].reset(); soft[c].reset(); lofiHeld[c] = 0.0f; }
        lofiPhase = 1.0f; duck = 1.0f; stamp = 0; for (auto& s : sounding) s = {};
        pos.store (-1.0f); pendingCount = 0; cloneGain = 0.0f;
    }
    int latency() const override { return 0; }

    void noteOn (int note, float vel) override { if (pendingCount < (int) pending.size()) pending[(size_t) pendingCount++] = { note, vel }; }
    void noteOff (int note) override { noteOn (note, -1.0f); }      // below zero means let go
    void allNotesOff() override { for (auto& v : voices) v.down = false; }

    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        std::fill (l, l + n, 0.0f); std::fill (r, r + n, 0.0f);
        bpm.store (t.bpm, std::memory_order_relaxed);
        const juce::SpinLock::ScopedTryLockType guard (lock);
        if (! guard.isLocked()) return;
        if (song != nullptr) playSong (l, r, n, v, t);
        pendingCount = 0;

        // Everything after the sample: filter, grit, pump.
        const float f = v[filter] / 100.0f, lo = f < 0.0f ? 20000.0f * std::pow (0.012f, -f) : 20000.0f, hi = f > 0.0f ? 20.0f * std::pow (160.0f, f) : 20.0f;
        const float grit = v[lofi] / 100.0f, hold = grit > 0.01f ? std::min (1.0f, 30000.0f * std::pow (0.2f, grit) / (float) sr) : 1.0f, steps = std::exp2 (12.0f - 6.5f * grit), pumping = v[pump] / 100.0f;
        for (int c = 0; c < 2; ++c) { if (f < -0.005f) lowF[c].set (sr, lo, 0.9f); if (f > 0.005f) highF[c].set (sr, hi, 0.9f); soft[c].set (sr, 13000.0f); }
        for (int i = 0; i < n; ++i)
        {
            float x[2] = { l[i], r[i] };
            lofiPhase += hold;
            const bool step = lofiPhase >= 1.0f;
            if (step) lofiPhase -= std::floor (lofiPhase);
            if (hold >= 1.0f) lofiPhase = 0.0f;
            const float beat = (float) wrap1 (t.ppq + t.beatsPerSample * i), down = 1.0f - pumping * std::pow (1.0f - std::min (1.0f, beat * 1.35f), 1.6f);
            duck += (down - duck) * 0.012f;
            for (int c = 0; c < 2; ++c)
            {
                if (f < -0.005f) x[c] = lowF[c].lowpass (x[c]);
                if (f > 0.005f) x[c] = highF[c].highpass (x[c]);
                if (grit > 0.01f)
                {
                    if (step) lofiHeld[c] = std::round (std::tanh (x[c] * (1.0f + grit)) * steps) / steps;
                    x[c] = soft[c].lowpass (lofiHeld[c]);
                }
                x[c] = softCeiling (x[c] * duck);
            }
            l[i] = x[0]; r[i] = x[1];
        }
    }

    //==============================================================================
    // Work that takes time happens on its own thread, one job after another.
    void loadFile (const juce::File& f) { cancel = true; pool.addJob ([this, f] { begin(); doLoad (f, true); }); }
    void loadDemo() { cancel = true; pool.addJob ([this] { begin(); doDemo(); }); }
    void findMelody (int singleNotes)
    {
        const auto v = heard();
        pool.addJob ([this, v, singleNotes] { begin(); doListen (v, singleNotes != 0); });
    }
    void lastLevelsForTest (std::vector<float> v) { lastLevels = std::move (v); }
    bool busy() const { return pool.getNumJobs() > 0; }
    void waitUntilReady() const { while (busy()) juce::Thread::sleep (5); }
    float progress() const { return amount.load(); }
    juce::String message() const { const juce::ScopedLock s (words); return status; }

    SongPtr current() const { const juce::SpinLock::ScopedLockType s (lock); return song; }
    Region currentRegion() const { const juce::SpinLock::ScopedLockType s (lock); return region; }
    std::vector<lab::FoundNote> melody() const { std::vector<lab::FoundNote> copy; copy.reserve (2048); const juce::SpinLock::ScopedLockType s (lock); copy.assign (found.begin(), found.end()); return copy; }

    void setRegion (double start, int bars)
    {
        auto s = current();
        if (s == nullptr) return;
        // Snap to the beats of the song.
        const double beat = s->beat(), first = s->facts.firstBeat * kRate;
        start = first + std::round ((start - first) / beat) * beat;
        start = juce::jlimit (0.0, std::max (0.0, s->audio.length - beat), start);
        std::vector<lab::FoundNote> old;
        { const juce::SpinLock::ScopedLockType g (lock); region = { start, bars }; ++version; std::swap (old, found); }
    }
    void setSpeed (double newBpm)
    {
        newBpm = juce::jlimit (40.0, 260.0, newBpm);
        const juce::SpinLock::ScopedLockType g (lock);
        if (song != nullptr) { song->facts.bpm = newBpm; ++version; }
    }
    void nudge (double samples)     // moves the whole beat grid
    {
        { const juce::SpinLock::ScopedLockType g (lock); if (song == nullptr) return; song->facts.firstBeat = std::max (0.0, song->facts.firstBeat + samples / kRate); region.start = std::max (0.0, region.start + samples); ++version; }
    }

    // Semitones that move the song into your key. Major and minor keys that share notes count as the same.
    static int keyShift (const lab::SongFacts& f, int wanted)
    {
        const int have = f.minor ? f.key + 3 : f.key, want = wanted >= 12 ? wanted - 12 + 3 : wanted;
        int d = ((want - have) % 12 + 12) % 12;
        return d > 6 ? d - 12 : d;
    }
    static double foldSpeed (double songBpm, double hostBpm)       // song at half or double speed when that is closer
    {
        double f = 1.0;
        while (hostBpm / (songBpm * f) > 1.42) f *= 2.0;
        while (hostBpm / (songBpm * f) < 0.71) f *= 0.5;
        return hostBpm / (songBpm * f);
    }

    juce::MidiFile melodyMidi() const
    {
        auto notes = melody(); auto s = current();
        const int shift = shiftNow.load();
        for (auto& q : notes) q.pitch += shift;
        return lab::notesToMidi (notes, s != nullptr ? s->facts.bpm : 120.0);
    }

    // The piece you see, as it sounds now, at the speed of your song.
    juce::AudioBuffer<float> renderRegion (std::vector<float> v) const
    {
        SampleLab copy; copy.adopt (*this);
        v[play] = 2.0f;
        const auto s = current(); const auto rg = currentRegion();
        if (s == nullptr) return {};
        const double host = bpm.load(), speed = v[matchSpeed] > 0.5f ? foldSpeed (s->facts.bpm, host) : 1.0;
        const double secs = std::min (s->barLength() * rg.bars, s->audio.length - rg.start) / kRate / speed;
        return renderEngine (copy, v, host, secs * host / 60.0);
    }
    juce::AudioBuffer<float> stem (int which) const
    {
        const auto s = current(); juce::AudioBuffer<float> b (2, s->audio.length);
        for (int c = 0; c < 2; ++c) for (int i = 0; i < s->audio.length; ++i) b.setSample (c, i, (float) s->audio.data[(size_t) which][(size_t) c][(size_t) i] / 32767.0f);
        return b;
    }

    void save (juce::ValueTree& t) override
    {
        const auto s = current(); const auto r = currentRegion();
        if (s == nullptr) return;
        t.setProperty ("file", s->file.getFullPathName(), nullptr); t.setProperty ("name", s->name, nullptr);
        t.setProperty ("bpm", s->facts.bpm, nullptr); t.setProperty ("first", s->facts.firstBeat, nullptr);
        t.setProperty ("start", r.start, nullptr); t.setProperty ("bars", r.bars, nullptr);
        juce::StringArray n;
        for (auto& q : melody()) n.add (juce::String (q.start, 4) + "/" + juce::String (q.length, 4) + "/" + juce::String (q.pitch) + "/" + juce::String (q.loudness, 2));
        t.setProperty ("melody", n.joinIntoString (" "), nullptr);
    }
    void load (const juce::ValueTree& t) override
    {
        const juce::String path = t["file"].toString(), name = t["name"].toString();
        if (name.isEmpty()) return;
        cancel = true;
        pool.addJob ([this, t = t.createCopy(), path, name]
        {
            begin();
            if (path.isEmpty()) doDemo(); else doLoad (juce::File (path), false);
            const juce::SpinLock::ScopedLockType g (lock);
            if (song == nullptr) return;
            song->facts.bpm = juce::jlimit (40.0, 260.0, (double) t["bpm"]); song->facts.firstBeat = std::max (0.0, (double) t["first"]);
            region = { juce::jlimit (0.0, (double) song->audio.length, (double) t["start"]), juce::jlimit (1, 16, (int) t["bars"]) };
            found.clear();
            for (auto& q : juce::StringArray::fromTokens (t["melody"].toString(), " ", {}))
            {
                const auto p = juce::StringArray::fromTokens (q, "/", {});
                if (p.size() == 4) found.push_back ({ p[0].getDoubleValue(), p[1].getDoubleValue(), juce::jlimit (0, 127, p[2].getIntValue()), p[3].getFloatValue() });
            }
            ++version;
        });
    }

    bool draw (juce::Graphics& g, juce::Rectangle<float> r) override
    {
        const auto s = current();
        g.setColour (colours::ink);
        if (s == nullptr) { g.setFont (font (15.0f, true)); g.drawFittedText ("Drop a song on the right to begin.", r.toNearestInt(), juce::Justification::centred, 3, 1.0f); return true; }
        auto row = [&] (const juce::String& a, const juce::String& b) { auto line = r.removeFromTop (30.0f); g.setFont (font (14.0f)); g.drawText (a, line, juce::Justification::left); g.setFont (font (17.0f, true)); g.drawText (b, line, juce::Justification::right); };
        row ("Key", lab::keyName (s->facts.key, s->facts.minor));
        row ("Speed", juce::String (s->facts.bpm, std::abs (s->facts.bpm - std::round (s->facts.bpm)) < 0.005 ? 0 : 2) + " bpm");
        row ("You hear it in", lab::keyName (s->facts.key + shiftNow.load(), s->facts.minor));
        row ("Stems", s->split ? "Ready" : busy() ? "Working..." : "Not split");
        return true;
    }
    std::unique_ptr<juce::Component> createExtra (FxProcessor& p) override { return std::make_unique<Panel> (*this, p); }

    std::atomic<int> audition { -1 };                       // a chop clicked on screen
    std::atomic<float> pos { -1.0f }; // what is playing, in samples from the start of the song
    std::atomic<double> bpm { 120.0 };
    std::atomic<int> shiftNow { 0 };

private:
    struct Voice { bool on = false, down = false; int note = 0, stamp = 0; float env = 0, vel = 1, ratio = 1; double end = 0, begin = 0; lab::StretchReader reader; };
    struct Sounding { bool on = false; int pitch = 60; double left = 0; };

    std::vector<float> heard() const { return lastLevels; }

    void adopt (const SampleLab& o)
    {
        const juce::SpinLock::ScopedLockType g (o.lock);
        song = o.song; region = o.region; found = o.found; bpm = o.bpm.load(); ++version;
    }

    void playSong (float* l, float* r, int n, const float* v, const Transport& t)
    {
        const auto& s = *song;
        const int how = (int) v[chop], mode = (int) v[play];
        if (cutsFor != version || cutsHow != how) { cuts = makeCuts (s, region, how); cutsFor = version; cutsHow = how; }
        float g[4]; for (int k = 0; k < 4; ++k) g[k] = s.split ? std::pow (v[vocals + k] / 100.0f, 1.5f) : k == 0 ? 1.0f : 0.0f;
        const int shift = (v[matchKey] > 0.5f ? keyShift (s.facts, (int) v[myKey]) : 0) + (int) std::round (v[pitch]);
        shiftNow.store (shift, std::memory_order_relaxed);
        const double base = kRate / sr, speed = v[matchSpeed] > 0.5f ? foldSpeed (s.facts.bpm, t.bpm) : 1.0;
        const double tune = std::exp2 (shift / 12.0);
        const bool rev = v[backwards] > 0.5f, hits = g[s.split ? 1 : 0] > 0.01f;
        const float inA = 1.0f - std::exp (-1.0f / (float) (sr * v[fadeIn] * 0.0004)), outA = std::exp (-1.0f / (float) (sr * v[fadeOut] * 0.0003)), cutA = std::exp (-1.0f / (float) (sr * 0.0012));

        auto begin = [&] (int note, int k, float ratio, float vel)
        {
            Voice* x = nullptr;
            for (auto& q : voices) if (! q.on) { x = &q; break; }
            if (x == nullptr) x = &*std::min_element (voices.begin(), voices.end(), [] (auto& a, auto& b) { return a.stamp < b.stamp; });
            // Chops cut each other off, like on a real sampler.
            if (mode != 3) for (auto& q : voices) if (q.on) { q.down = false; q.stamp = -1; }
            const double a = cuts.at[(size_t) k], z = v[whole] > 0.5f ? s.audio.length : cuts.at[(size_t) k + 1];
            x->on = x->down = true; x->note = note; x->stamp = ++stamp; x->env = 0.0f; x->vel = 0.4f + 0.6f * vel; x->ratio = ratio;
            x->begin = rev ? cuts.at[(size_t) k] : a; x->end = z;
            x->reader.start (rev ? cuts.at[(size_t) k + 1] - 1.0 : a, rev ? -1 : 1);
        };
        for (int i = 0; i < pendingCount; ++i)
        {
            const auto [note, vel] = pending[(size_t) i];
            if (vel < 0.0f) { for (auto& q : voices) if (q.on && q.note == note) q.down = false; continue; }
            if (mode == 3) begin (note, juce::jlimit (0, cuts.count - 1, chosen), std::exp2 ((float) (note - 60) / 12.0f), vel);
            else begin (note, ((note - kFirstKey) % cuts.count + cuts.count) % cuts.count, 1.0f, vel);
        }
        if (const int a = audition.exchange (-1); a >= 0 && a < cuts.count) { chosen = a; if (mode != 1 || ! t.playing) { begin (-1, a, 1.0f, 1.0f); } }

        // The loop follows the position of your song.
        const double end = std::min ((double) s.audio.length, region.start + s.barLength() * region.bars), len = std::max (1000.0, end - region.start);
        const bool looping = mode == 2 || (mode == 1 && t.playing);
        const double at = std::fmod (std::max (0.0, t.ppq) * 60.0 / t.bpm * speed * kRate, len);
        if (looping)
        {
            const double where = rev ? end - 1.0 - at : region.start + at;
            if (! loopOn) loop.start (where, rev ? -1 : 1);
            else if (loopRev != rev) loop.start (where, rev ? -1 : 1);
            else loop.moveTo (where);
            loopRev = rev;
        }
        loopOn = looping || loopEnv > 0.0005f;
        float now = -1.0f;
        for (int i = 0; i < n; ++i)
        {
            float a = 0.0f, b = 0.0f;
            if (loopOn)
            {
                float x, y; loop.next (s.audio, g, speed * base, tune * base, hits, x, y);
                loopEnv = looping ? loopEnv + (1.0f - loopEnv) * 0.02f : loopEnv * cutA;
                a += x * loopEnv; b += y * loopEnv;
            }
            for (auto& q : voices)
            {
                if (! q.on) continue;
                float x, y;
                // As a melody, high notes play at the same speed as low ones.
                q.reader.next (s.audio, g, speed * base, tune * base * q.ratio, hits && mode != 3, x, y);
                const double p = q.reader.position();
                const bool over = rev ? p <= q.begin + 60.0 : p >= q.end - 60.0;
                if (over || q.stamp < 0) { q.env *= cutA; q.down = false; }
                else if (q.down) q.env += (1.02f - q.env) * inA;
                else q.env *= outA;
                q.env = std::min (1.0f, q.env);
                if (! q.down && q.env < 0.0005f) q.on = false;
                a += x * q.env * q.vel; b += y * q.env * q.vel;
            }
            l[i] += a; r[i] += b;
        }
        if (looping) now = (float) loop.position();
        else for (auto& q : voices) if (q.on && q.down) now = (float) q.reader.position();
        pos.store (now, std::memory_order_relaxed);

        // The clone: a synth plays the notes it found, in time with the loop.
        const float vol = std::pow (v[cloneVol] / 100.0f, 1.5f);
        const double loopStep = speed * base * n;
        for (auto& o : sounding) if (o.on && ((o.left -= loopStep) <= 0.0 || ! looping)) { clone.noteOff (o.pitch); o.on = false; }
        if (looping && ! found.empty() && vol > 0.001f)
            for (auto& q : found)
            {
                double d = q.start * kRate - at;
                if (d < 0.0) d += len;
                if (d >= loopStep || q.start * kRate >= len) continue;
                const int note = q.pitch + shift;
                clone.noteOn (note, juce::jlimit (0.2f, 1.0f, q.loudness));
                for (auto& o : sounding) if (! o.on) { o = { true, note, std::max (0.06, q.length) * kRate }; break; }
            }
        if (vol > 0.0005f || cloneGain > 0.0005f)
        {
            float a[kChunk], b[kChunk];
            clone.process (a, b, n, cloneBank[(size_t) v[cloneSound]].data(), t);
            for (int i = 0; i < n; ++i) { cloneGain += (vol - cloneGain) * 0.01f; l[i] += a[i] * cloneGain; r[i] += b[i] * cloneGain; }
        }
    }

    //==============================================================================
    void begin() { cancel = false; if (closing) cancel = true; }
    void say (const juce::String& s, float p = 0.0f) { { const juce::ScopedLock g (words); status = s; } amount = p; }

    static void store (Song& s, int stemIndex, const juce::AudioBuffer<float>& b)
    {
        for (int c = 0; c < 2; ++c)
        {
            auto& d = s.audio.data[(size_t) stemIndex][(size_t) c]; d.resize ((size_t) s.audio.length);
            const float* x = b.getReadPointer (std::min (c, b.getNumChannels() - 1));
            for (int i = 0; i < s.audio.length; ++i) d[(size_t) i] = (juce::int16) juce::roundToInt (juce::jlimit (-1.0f, 1.0f, i < b.getNumSamples() ? x[i] : 0.0f) * 32767.0f);
        }
        auto& p = s.picture[(size_t) stemIndex]; p.assign ((size_t) (s.audio.length / 512 + 1), 0.0f);
        for (int i = 0; i < s.audio.length; ++i) p[(size_t) i / 512] = std::max (p[(size_t) i / 512], std::abs ((float) s.audio.data[(size_t) stemIndex][0][(size_t) i]) / 32767.0f);
    }

    void publish (SongPtr next, bool keepPlace)
    {
        const juce::SpinLock::ScopedLockType g (lock);
        std::swap (song, next);
        if (! keepPlace) { region = { song->facts.firstBeat * kRate, 4 }; found.clear(); }
        else if (next != nullptr) song->facts = next->facts;       // keep any speed you corrected meanwhile
        ++version;
        for (auto& v : voices) v.on = false;
    }

    static juce::File cacheFolder (const juce::File& f)
    {
        const auto id = f.getFullPathName() + juce::String (f.getSize()) + juce::String (f.getLastModificationTime().toMilliseconds());
        return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("AutismIdol").getChildFile ("Sample Lab").getChildFile (juce::String::toHexString (id.hashCode64()));
    }

    bool readAudio (const juce::File& f, juce::AudioBuffer<float>& out)
    {
        std::unique_ptr<juce::AudioFormatReader> reader (format.createReaderFor (f));
        if (reader == nullptr || reader->sampleRate < 1000.0) return false;
        const auto n = (int) std::min (reader->lengthInSamples, (juce::int64) (reader->sampleRate * 480.0));   // 8 minutes is plenty
        if (n < 2000) return false;
        juce::AudioBuffer<float> in (2, n + 8); in.clear();
        reader->read (&in, 0, n, 0, true, true);
        if (std::abs (reader->sampleRate - kRate) < 0.5) { out = std::move (in); return true; }
        const double ratio = reader->sampleRate / kRate; const int m = (int) (n / ratio);
        out.setSize (2, m); 
        for (int c = 0; c < 2; ++c)
        {
            juce::WindowedSincInterpolator sinc; const int lat = (int) std::round (juce::WindowedSincInterpolator::getBaseLatency());
            juce::AudioBuffer<float> longer (1, n + lat * 4 + 64); longer.clear(); longer.copyFrom (0, 0, in, c, 0, n);
            juce::AudioBuffer<float> res (1, m + lat * 2 + 8);
            const int skip = (int) std::round (lat / ratio);
            const int want = std::min (res.getNumSamples(), (int) ((longer.getNumSamples() - 4) / ratio));
            sinc.process (ratio, longer.getReadPointer (0), res.getWritePointer (0), want);
            out.copyFrom (c, 0, res, 0, skip, std::min (m, want - skip));
        }
        return true;
    }

    void doLoad (const juce::File& f, bool fresh)
    {
        juce::ignoreUnused (fresh);
        say ("Opening " + f.getFileName());
        juce::AudioBuffer<float> audio;
        if (! readAudio (f, audio)) { say (f.existsAsFile() ? "I can not read that file. Try a WAV, MP3 or FLAC." : "I can not find " + f.getFileName() + ". Was it moved?"); return; }
        auto s = std::make_shared<Song>();
        s->name = f.getFileNameWithoutExtension(); s->file = f; s->audio.length = audio.getNumSamples();
        say ("Finding the speed and key");
        s->facts = lab::findFacts (audio); s->audio.hits = s->facts.hits;
        store (*s, 0, audio);
        publish (s, false);
        doSplit (s, audio, cacheFolder (f));
    }

    void doSplit (SongPtr s, const juce::AudioBuffer<float>& audio, const juce::File& cache)
    {
        auto next = std::make_shared<Song>();
        next->name = s->name; next->file = s->file; next->audio.length = s->audio.length; next->audio.hits = s->audio.hits; next->audio.count = 4; next->split = true; next->facts = s->facts;
        // Stems are kept, so your project opens fast next time.
        bool ready = cache.isDirectory();
        for (int k = 0; k < 4 && ready; ++k)
        {
            juce::AudioBuffer<float> b;
            ready = readAudio (cache.getChildFile (juce::String (lab::kStemNames[k]) + ".flac"), b) && std::abs (b.getNumSamples() - s->audio.length) < 16;
            if (ready) store (*next, k, b);
        }
        if (! ready)
        {
            say ("Splitting it into stems");
            const auto got = lab::splitSong (audio, lab::findModelFolder(), cancel, [this] (float p) { amount = p; });
            if (cancel) return;
            if (got.error.isNotEmpty()) { say (got.error); return; }
            cache.createDirectory();
            for (int k = 0; k < 4; ++k) { store (*next, k, got.stems[(size_t) k]); writeFlac (got.stems[(size_t) k], s->audio.length, cache.getChildFile (juce::String (lab::kStemNames[k]) + ".flac")); }
        }
        // The key is easier to hear without the drums.
        juce::AudioBuffer<float> tuned (1, s->audio.length); tuned.clear();
        for (int k : { 0, 2, 3 }) for (int i = 0; i < s->audio.length; ++i) tuned.addSample (0, i, (float) next->audio.data[(size_t) k][0][(size_t) i] / 32767.0f);
        int key = 0; bool minor = true; lab::findKey (tuned, key, minor);
        { const juce::SpinLock::ScopedLockType g (lock); s->facts.key = key; s->facts.minor = minor; }
        publish (next, true);
        say ("Ready. Click a chop, or play the keys.", 1.0f);
    }

    static void writeFlac (const juce::AudioBuffer<float>& b, int n, const juce::File& f)
    {
        f.deleteFile();
        std::unique_ptr<juce::OutputStream> os = f.createOutputStream();
        if (os == nullptr) return;
        if (auto w = juce::FlacAudioFormat().createWriterFor (os, juce::AudioFormatWriterOptions().withSampleRate (kRate).withNumChannels (2).withBitsPerSample (16)))
            w->writeFromAudioSampleBuffer (b, 0, std::min (n, b.getNumSamples()));
    }

    // Eight bars made with the other instruments, so there is something to play with straight away.
    void doDemo()
    {
        say ("Making a demo song");
        auto s = std::make_shared<Song>();
        s->name = "Demo song"; s->split = true; s->audio.count = 4;
        const double tempo = 140.0, beats = 32.0;
        auto defaults = [] (const Info& i) { std::vector<float> v; for (auto& p : i.params) v.push_back (p.defaultValue); return v; };
        std::array<juce::AudioBuffer<float>, 4> parts_;
        {
            DrumLab d; auto v = defaults (DrumLab::info()); v[DrumLab::play] = 1.0f; v[DrumLab::vol5] = 0.0f; parts_[1] = renderEngine (d, v, tempo, beats, kRate);
        }
        const int which[] = { 1, 3, 2 }, target[] = { 0, 2, 3 };
        for (int k = 0; k < 3 && ! cancel; ++k)
        {
            HookMachine h; h.presetChosen (1); auto v = defaults (HookMachine::info());
            v[HookMachine::play] = 1.0f; v[HookMachine::parts] = (float) which[k]; v[HookMachine::busy] = 55.0f;
            parts_[(size_t) target[k]] = renderEngine (h, v, tempo, beats, kRate);
            amount = (float) (k + 1) / 3.0f;
        }
        if (cancel) return;
        s->audio.length = parts_[1].getNumSamples();
        juce::AudioBuffer<float> all (2, s->audio.length); all.clear();
        for (int k = 0; k < 4; ++k) { parts_[(size_t) k].applyGain (0.6f); store (*s, k, parts_[(size_t) k]); for (int c = 0; c < 2; ++c) all.addFrom (c, 0, parts_[(size_t) k], c, 0, s->audio.length); }
        s->facts = lab::findFacts (all); s->audio.hits = s->facts.hits;
        s->facts.bpm = tempo; s->facts.firstBeat = 0.0; s->facts.key = 9; s->facts.minor = true;
        publish (s, false);
        say ("This is a demo. Click a chop, or play the keys.", 1.0f);
    }

    void doListen (const std::vector<float>& mixLevels, bool single)
    {
        const auto s = current(); const auto rg = currentRegion();
        if (s == nullptr) { say ("Drop in a song first."); return; }
        say ("Listening for the melody");
        const int from = (int) rg.start, len = (int) std::min (s->audio.length - rg.start, s->barLength() * rg.bars);
        juce::AudioBuffer<float> b (1, std::max (1, len)); b.clear();
        for (int k = 0; k < s->audio.count; ++k)
        {
            // Drums only confuse it.
            const float g = s->split ? (k == 1 ? 0.0f : mixLevels[(size_t) k]) : 1.0f;
            for (int i = 0; i < len; ++i) b.addSample (0, i, g * 0.5f * ((float) s->audio.data[(size_t) k][0][(size_t) (from + i)] + (float) s->audio.data[(size_t) k][1][(size_t) (from + i)]) / 32767.0f);
        }
        const float peak = b.getMagnitude (0, len);
        if (peak < 0.003f) { say ("There is nothing to hear here. Turn up a stem."); return; }
        b.applyGain (0.7f / peak);
        lab::NoteFinder finder;
        if (! finder.load (lab::findModelFolder())) { say ("Some of Sample Lab's files are missing. Install it again."); return; }
        const auto grid = finder.listen (b, kRate, cancel, [this] (float p) { amount = p; });
        if (cancel) return;
        lab::NoteFinderSettings set; set.oneAtATime = single;
        auto notes = lab::NoteFinder::findNotes (grid, set);
        const auto count = notes.size();
        { const juce::SpinLock::ScopedLockType g (lock); if (std::abs (region.start - rg.start) < 0.5 && region.bars == rg.bars) std::swap (found, notes); }
        say (count == 0 ? juce::String ("I could not hear a clear tune. Try only one stem.") : "Found " + juce::String ((int) count) + " notes. Drag them out as MIDI.", 1.0f);
    }

    //==============================================================================
    class Panel : public juce::Component, public juce::FileDragAndDropTarget, private juce::Timer
    {
    public:
        Panel (SampleLab& e, FxProcessor& p) : engine (e), proc (p),
            midiButton ("Drag MIDI", "The melody it found, as notes.", [this] { if (engine.melody().empty()) return juce::File(); auto m = engine.melodyMidi(); return writeMidiFile (m, dragFile (name() + " melody.mid")); }),
            wavButton ("Drag this part", "The part you see, with your speed, pitch and stems.", [this] { auto b = engine.renderRegion (valuesOf (proc)); return b.getNumSamples() == 0 ? juce::File() : writeWavFile (b, 48000.0, dragFile (name() + " " + juce::String (juce::roundToInt (engine.bpm.load())) + " bpm.wav")); })
        {
            auto add = [this] (juce::TextButton& b, const juce::String& help, std::function<void()> f) { b.setTooltip (help); b.onClick = std::move (f); addAndMakeVisible (b); };
            add (open, "Pick a song from your computer.", [this] { browse(); });
            add (demo, "No song yet? Try it with a small made up one.", [this] { engine.loadDemo(); });
            add (find, "Listens to the part you see and writes down the tune. Pick one stem first.", [this] { keepLevels(); engine.findMelody (single.getToggleState()); });
            add (single, "On: only the main tune, one note at a time. Off: chords too.", [this] { single.setToggleState (! single.getToggleState(), juce::dontSendNotification); });
            add (saveStems, "Saves the four stems as WAV files.", [this] { exportStems(); });
            add (slower, "The speed is twice too fast? Click this.", [this] { if (auto s = engine.current()) engine.setSpeed (s->facts.bpm * 0.5); });
            add (faster, "The speed is twice too slow? Click this.", [this] { if (auto s = engine.current()) engine.setSpeed (s->facts.bpm * 2.0); });
            add (prev, "Go back one part.", [this] { step (-1); });
            add (next, "Go to the next part.", [this] { step (1); });
            add (early, "Moves the beat lines a little to the left.", [this] { engine.nudge (-220.0); });
            add (late, "Moves the beat lines a little to the right.", [this] { engine.nudge (220.0); });
            for (int b : { 1, 2, 4, 8 }) bars.addItem (juce::String (b) + (b == 1 ? " bar" : " bars"), b);
            bars.setTooltip ("How long the part is.");
            bars.onChange = [this] { const auto r = engine.currentRegion(); if (bars.getSelectedId() != r.bars) engine.setRegion (r.start, bars.getSelectedId()); };
            addAndMakeVisible (bars);
            single.setToggleState (true, juce::dontSendNotification);
            static const char* labels[] = { "Everything", "Vocals", "Drums", "Bass", "Other", "No vocals", "No drums" };
            for (int i = 0; i < 7; ++i)
            {
                auto* b = solos.add (new juce::TextButton (labels[i]));
                b->setTooltip ("Hear " + juce::String (labels[i]).toLowerCase() + ".");
                b->onClick = [this, i] { solo (i); };
                addAndMakeVisible (b);
            }
            addAndMakeVisible (midiButton); addAndMakeVisible (wavButton);
            startTimerHz (30); timerCallback();
        }

        void resized() override
        {
            auto r = getLocalBounds().withTrimmedRight (4);
            auto line = [] (juce::Rectangle<int> a, std::initializer_list<std::pair<juce::Component*, float>> list)
            {
                float total = 0; for (auto& q : list) total += q.second;
                float x = (float) a.getX(); const float w = ((float) a.getWidth() + 8.0f) / total;
                for (auto& [c, k] : list) { if (c != nullptr) c->setBounds ((int) x, a.getY(), (int) (w * k) - 8, a.getHeight()); x += w * k; }
            };
            line (r.removeFromTop (36), { { &open, 1.1f }, { &demo, 1.0f }, { nullptr, 3.2f } });
            words_ = juce::Rectangle<int> (open.getWidth() + demo.getWidth() + 26, 0, r.getWidth() - open.getWidth() - demo.getWidth() - 26, 36);
            r.removeFromTop (8);
            overview = r.removeFromTop (56); r.removeFromTop (8);
            auto low = r.removeFromBottom (38);
            line (low, { { &find, 1.2f }, { &single, 1.1f }, { &midiButton, 1.0f }, { &wavButton, 1.3f }, { &saveStems, 1.0f } });
            r.removeFromBottom (8);
            auto mid = r.removeFromBottom (34);
            for (int i = 0; i < 7; ++i) solos[i]->setBounds (mid.getX() + i * (mid.getWidth() + 6) / 7, mid.getY(), (mid.getWidth() + 6) / 7 - 6, mid.getHeight());
            r.removeFromBottom (8);
            auto nav = r.removeFromBottom (34);
            line (nav, { { &prev, 1.0f }, { &bars, 1.1f }, { &next, 1.0f }, { &slower, 1.1f }, { &faster, 1.1f }, { &early, 1.0f }, { &late, 1.0f } });
            r.removeFromBottom (8);
            detail = r;
        }

        void paint (juce::Graphics& g) override
        {
            const auto s = engine.current(); const auto rg = engine.currentRegion();
            g.setColour (colours::ink); g.setFont (font (15.0f, true));
            g.drawFittedText (engine.busy() || s == nullptr ? engine.message() : s->name + ". " + engine.message(), words_, juce::Justification::centredLeft, 2, 0.85f);
            for (auto a : { overview, detail }) { g.setColour (a == overview ? colours::tealLt : colours::soft); g.fillRoundedRectangle (a.toFloat(), 12.0f); }
            if (s == nullptr)
            {
                g.setColour (colours::ink); g.setFont (font (24.0f, true));
                g.drawFittedText (engine.busy() ? engine.message() : over ? juce::String ("Let go!") : juce::String ("Drop a song here"), detail, juce::Justification::centred, 2, 1.0f);
                g.setFont (font (15.0f)); g.setColour (colours::mute);
                g.drawFittedText ("WAV, MP3, FLAC, OGG or AIFF. It stays on your computer.", detail.withTrimmedTop (detail.getHeight() / 2 + 14), juce::Justification::centredTop, 2, 1.0f);
            }
            else
            {
                const float lev[4] = { level ("vocals"), level ("drums"), level ("bass"), level ("other") };
                static const juce::Colour cols[] = { colours::pink, colours::ink, colours::teal, juce::Colour (0xffe0a800) };
                auto loud = [&] (double from, double to, int k) { const auto& p = s->picture[(size_t) k]; float m = 0.0f; for (auto i = (size_t) std::max (0.0, from / 512.0); i <= (size_t) std::max (0.0, to / 512.0) && i < p.size(); ++i) m = std::max (m, p[i]); return m; };
                auto wave = [&] (juce::Rectangle<float> a, double from, double to)
                {
                    const int w = (int) a.getWidth();
                    for (int k = 0; k < s->audio.count; ++k)
                    {
                        const float gain = s->split ? lev[k] : 1.0f; if (gain < 0.01f) continue;
                        juce::Path path;
                        for (int x = 0; x < w; x += 2) { const float h = std::max (0.6f, loud (from + (to - from) * x / w, from + (to - from) * (x + 1) / w, k) * gain * a.getHeight() * 0.48f); path.addRectangle (a.getX() + (float) x, a.getCentreY() - h, 1.6f, h * 2.0f); }
                        g.setColour (cols[k].withAlpha (0.75f)); g.fillPath (path);
                    }
                };
                const auto o = overview.toFloat().reduced (6.0f, 4.0f), d = detail.toFloat().reduced (8.0f, 6.0f);
                const double total = s->audio.length, end = std::min (total, rg.start + s->barLength() * rg.bars), len = std::max (1.0, end - rg.start);
                g.setColour (colours::yellow); g.fillRect (o.getX() + o.getWidth() * (float) (rg.start / total), (float) overview.getY(), std::max (3.0f, o.getWidth() * (float) (len / total)), (float) overview.getHeight());
                wave (o, 0.0, total); wave (d.withTrimmedTop (22.0f), rg.start, end);
                const auto cuts = makeCuts (*s, rg, juce::roundToInt (proc.apvts.getRawParameterValue ("chop")->load()));
                const float now = engine.pos.load();
                auto xFor = [&] (double at) { return d.getX() + d.getWidth() * (float) ((at - rg.start) / len); };
                static const char* keys[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
                for (int i = 0; i < cuts.count; ++i)
                {
                    const float x = xFor (cuts.at[(size_t) i]), z = xFor (cuts.at[(size_t) i + 1]);
                    if (now >= cuts.at[(size_t) i] && now < cuts.at[(size_t) i + 1]) { g.setColour (colours::yellow.withAlpha (0.45f)); g.fillRect (x, d.getY(), z - x, d.getHeight()); }
                    g.setColour (colours::ink.withAlpha (0.7f)); g.fillRect (x, d.getY(), 2.0f, d.getHeight());
                    if (z - x > 26.0f) { g.setFont (font (12.5f, true)); g.drawText (juce::String (keys[(kFirstKey + i) % 12]) + juce::String ((kFirstKey + i) / 12 - 2), (int) x + 5, (int) d.getY(), 40, 18, juce::Justification::left); }
                }
                const auto notes = engine.melody();
                if (! notes.empty())
                {
                    int lo = 127, hi = 0; for (auto& q : notes) { lo = std::min (lo, q.pitch); hi = std::max (hi, q.pitch); }
                    const float h = (d.getHeight() - 26.0f) / (float) std::max (12, hi - lo + 1);
                    for (auto& q : notes) { const juce::Rectangle<float> b (xFor (rg.start + q.start * kRate), d.getBottom() - h * (float) (q.pitch - lo + 1), std::max (4.0f, d.getWidth() * (float) (q.length * kRate / len) - 1.0f), std::max (4.0f, h - 1.0f)); g.setColour (colours::yellow); g.fillRoundedRectangle (b, 3.0f); g.setColour (colours::ink); g.drawRoundedRectangle (b, 3.0f, 1.5f); }
                }
                if (now >= rg.start && now <= end) { g.setColour (colours::ink); g.fillRect (xFor (now), d.getY(), 3.0f, d.getHeight()); }
            }
            if (engine.busy()) { g.setColour (colours::pink); g.fillRoundedRectangle (overview.toFloat().withTrimmedTop ((float) overview.getHeight() - 10.0f).withWidth ((float) overview.getWidth() * juce::jlimit (0.03f, 1.0f, engine.progress())), 5.0f); }
            for (auto a : { overview, detail }) { g.setColour (over ? colours::pink : colours::ink); g.drawRoundedRectangle (a.toFloat().reduced (1.0f), 12.0f, over ? 5.0f : 2.5f); }
        }

        void mouseDown (const juce::MouseEvent& e) override
        {
            const auto s = engine.current();
            if (s == nullptr) { if (detail.contains (e.getPosition())) browse(); return; }
            if (overview.contains (e.getPosition())) { mouseDrag (e); return; }
            if (! detail.contains (e.getPosition())) return;
            const auto rg = engine.currentRegion(); const auto cuts = makeCuts (*s, rg, juce::roundToInt (proc.apvts.getRawParameterValue ("chop")->load()));
            const double end = std::min ((double) s->audio.length, rg.start + s->barLength() * rg.bars), at = rg.start + (end - rg.start) * (e.x - detail.getX() - 8) / std::max (1, detail.getWidth() - 16);
            for (int i = cuts.count - 1; i >= 0; --i) if (at >= cuts.at[(size_t) i]) { engine.audition = i; break; }
        }
        void mouseDrag (const juce::MouseEvent& e) override
        {
            const auto s = engine.current();
            if (s == nullptr || ! overview.contains (e.getMouseDownPosition())) return;
            const auto rg = engine.currentRegion();
            engine.setRegion (s->audio.length * juce::jlimit (0.0, 1.0, (double) (e.x - overview.getX()) / overview.getWidth()) - s->barLength() * rg.bars * 0.5, rg.bars);
        }

        bool isInterestedInFileDrag (const juce::StringArray& f) override { return f.size() > 0 && juce::File (f[0]).hasFileExtension ("wav;mp3;flac;ogg;aif;aiff;m4a;wma"); }
        void fileDragEnter (const juce::StringArray&, int, int) override { over = true; repaint(); }
        void fileDragExit (const juce::StringArray&) override { over = false; repaint(); }
        void filesDropped (const juce::StringArray& f, int, int) override { over = false; engine.loadFile (juce::File (f[0])); }

    private:
        juce::String name() const { auto s = engine.current(); return s != nullptr ? s->name : "Sample"; }
        float level (const char* id) const { return proc.apvts.getRawParameterValue (id)->load() / 100.0f; }
        void keepLevels() { engine.lastLevels = { level ("vocals"), level ("drums"), level ("bass"), level ("other") }; }
        void step (int d) { if (auto s = engine.current()) { const auto r = engine.currentRegion(); engine.setRegion (r.start + d * s->barLength() * r.bars, r.bars); } }
        static const std::array<std::array<bool, 4>, 7>& sets() { static const std::array<std::array<bool, 4>, 7> t { { { 1, 1, 1, 1 }, { 1, 0, 0, 0 }, { 0, 1, 0, 0 }, { 0, 0, 1, 0 }, { 0, 0, 0, 1 }, { 0, 1, 1, 1 }, { 1, 0, 1, 1 } } }; return t; }
        void solo (int which)
        {
            static const char* ids[] = { "vocals", "drums", "bass", "other" };
            for (size_t k = 0; k < 4; ++k) { auto* p = proc.apvts.getParameter (ids[k]); p->beginChangeGesture(); p->setValueNotifyingHost (sets()[(size_t) which][k] ? 1.0f : 0.0f); p->endChangeGesture(); }
        }
        void browse()
        {
            chooser = std::make_unique<juce::FileChooser> ("Pick a song", juce::File::getSpecialLocation (juce::File::userMusicDirectory), "*.wav;*.mp3;*.flac;*.ogg;*.aif;*.aiff;*.m4a;*.wma");
            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [safe = juce::Component::SafePointer<Panel> (this)] (const juce::FileChooser& c) { if (safe != nullptr && c.getResult().existsAsFile()) safe->engine.loadFile (c.getResult()); });
        }
        void exportStems()
        {
            if (auto s = engine.current(); s == nullptr || ! s->split) return;
            chooser = std::make_unique<juce::FileChooser> ("Pick a folder for the stems", juce::File::getSpecialLocation (juce::File::userMusicDirectory));
            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories, [safe = juce::Component::SafePointer<Panel> (this)] (const juce::FileChooser& c)
            {
                if (safe == nullptr || ! c.getResult().isDirectory()) return;
                const auto title = juce::File::createLegalFileName (safe->name());
                for (int k = 0; k < 4; ++k) writeWavFile (safe->engine.stem (k), kRate, c.getResult().getNonexistentChildFile (title + " " + lab::kStemNames[k], ".wav"));
            });
        }
        void timerCallback() override
        {
            const auto s = engine.current(); const auto r = engine.currentRegion();
            if (bars.getSelectedId() != r.bars) bars.setSelectedId (r.bars, juce::dontSendNotification);
            const bool split = s != nullptr && s->split;
            const std::array<bool, 4> on { level ("vocals") > 0.01f, level ("drums") > 0.01f, level ("bass") > 0.01f, level ("other") > 0.01f };
            for (int i = 0; i < 7; ++i) { solos[i]->setEnabled (split); solos[i]->setToggleState (split && sets()[(size_t) i] == on, juce::dontSendNotification); solos[i]->setAlpha (split ? 1.0f : 0.4f); }
            for (auto* b : std::initializer_list<juce::Component*> { &find, &saveStems, &midiButton, &wavButton, &slower, &faster, &prev, &next, &early, &late })
            {
                const bool ok = b == &midiButton ? ! engine.melody().empty() : b == &saveStems ? split : b == &find ? s != nullptr && ! engine.busy() : s != nullptr;
                b->setEnabled (ok); b->setAlpha (ok ? 1.0f : 0.4f);
            }
            repaint();
        }

        SampleLab& engine; FxProcessor& proc;
        juce::TextButton open { "Open a song" }, demo { "Try a demo" }, find { "Find melody" }, single { "One note only" }, saveStems { "Save stems" },
                         slower { "Speed / 2" }, faster { "Speed x 2" }, prev { "< Part" }, next { "Part >" }, early { "< Nudge" }, late { "Nudge >" };
        juce::ComboBox bars;
        juce::OwnedArray<juce::TextButton> solos;
        DragButton midiButton, wavButton;
        std::unique_ptr<juce::FileChooser> chooser;
        juce::Rectangle<int> overview, detail, words_;
        bool over = false;
    };

    // Shared between threads, guarded by lock.
    mutable juce::SpinLock lock;
    SongPtr song;
    Region region;
    std::vector<lab::FoundNote> found;
    int version = 0;

    // Sound thread only.
    Cuts cuts; int cutsFor = -1, cutsHow = -1, chosen = 0, stamp = 0;
    std::array<Voice, kVoices> voices;
    std::array<std::pair<int, float>, 64> pending; int pendingCount = 0;
    lab::StretchReader loop; bool loopOn = false, loopRev = false; float loopEnv = 0.0f;
    IdolSynth clone; std::vector<std::vector<float>> cloneBank; std::array<Sounding, 48> sounding; float cloneGain = 0.0f;
    Filter lowF[2], highF[2], soft[2];
    float lofiHeld[2] {}, lofiPhase = 1.0f, duck = 1.0f;

    // Background work.
    std::vector<float> lastLevels { 1, 1, 1, 1 };
    juce::AudioFormatManager format;
    std::atomic<bool> cancel { false }, closing { false };
    std::atomic<float> amount { 0.0f };
    juce::CriticalSection words; juce::String status;
    juce::ThreadPool pool { 1 };
};
} // namespace msg::fx
