#pragma once
#include "fx/DragOut.h"
#include "notes/Singer.h"

namespace msg::fx
{
// Listens to a vocal, turns it into notes you can drag, and sings it back the way you drew it.
class NoteSurgeon : public Engine, private juce::Timer
{
public:
    using Note = notes::Note; using Sheet = notes::Sheet; using SheetPtr = std::shared_ptr<const Sheet>;
    enum { fix, robot, glide, size, shift, key, scale, tight, grid, harmony, harmLevel, lead };
    enum Status { Empty, WaitingForPlay, Hearing, Thinking, Ready, Failed, Lost };

    static const Info& info()
    {
        static const Info i {
            "Note Surgeon", "Turns your vocal into notes you can drag. Change the tune, the timing and the voice of every single word. For one voice at a time.",
            {
                { "amount", "Fix", "Pulls every note to the right pitch. Notes you moved by hand stay where you put them.", 0, 100, 100, "%" },
                { "robot", "Robot", "Irons out every wobble and slide. 100 is a straight line.", 0, 100, 0, "", {}, 1 },
                { "glide", "Slide", "How long it takes to slide from one note to the next. 0 jumps.", 0, 400, 60, "ms", {}, 1 },
                { "size", "Voice size", "Left is a giant, right is a tiny person. The notes stay the same.", -12, 12, 0, "st", {}, 1 },
                { "shift", "Move everything", "Moves the whole vocal up or down.", -24, 24, 0, "st", {}, 1 },
                choice ("key", "Key", "The key of your song. It guesses this when it listens.", keyNames(), 9, 1),
                choice ("scale", "Notes", "Which notes are allowed.", { "Major", "Minor", "All notes" }, 1, 1),
                { "tight", "Tight timing", "Pulls the start of each note onto the beat.", 0, 100, 0, "", {}, 1 },
                choice ("grid", "Beat", "The beat that Tight timing and dragging use.", { "1/4", "1/8", "1/8 triplet", "1/16", "1/16 triplet", "1/32" }, 3, 1),
                choice ("harmony", "Backing singers", "Copies of you that sing along, always in key.", { "Off", "Third above", "Fifth above", "Third and fifth", "Octave above", "Octave below", "Both octaves" }, 0, 1),
                { "harmlevel", "Backing level", "How loud the backing singers are.", 0, 100, 60, "", {}, 1 },
                { "lead", "Main voice", "How loud your edited vocal is. Turn it to 0 to hear only the backing singers.", 0, 100, 100, "", {}, 1 },
            },
            {
                { "In Tune", "Every note on pitch, still sounds like you.", {} },
                { "Just My Edits", "Changes nothing until you drag a note.", { { "amount", 0 } } },
                { "Hyper Robot", "Straight lines and hard jumps.", { { "robot", 100 }, { "glide", 0 }, { "size", 3 } } },
                { "Soft Fix", "A gentle helping hand.", { { "amount", 60 }, { "robot", 10 }, { "glide", 90 } } },
                { "Tiny Idol", "High, small and shiny.", { { "robot", 85 }, { "glide", 15 }, { "shift", 5 }, { "size", 5 } } },
                { "Ravecore Chipmunk", "One octave up and glued to the beat.", { { "robot", 100 }, { "glide", 0 }, { "shift", 12 }, { "size", 7 }, { "tight", 100 } } },
                { "Pop Choir", "You, with two of you behind you.", { { "robot", 40 }, { "harmony", 3 }, { "harmlevel", 65 } } },
                { "Under The Bed", "One octave down and huge.", { { "shift", -12 }, { "size", -5 }, { "robot", 50 }, { "glide", 150 } } },
                { "On The Beat", "Fixes the timing too.", { { "tight", 100 }, { "robot", 30 } } },
            }, { "Notes", "Settings for all notes" }, false, 0, 576, 0, false, 1400 };
        return i;
    }
    static double gridStep (int g) { static const double k[] = { 1.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125 }; return k[juce::jlimit (0, 5, g)]; }
    static notes::Live liveOf (const float* v)
    {
        notes::Live q; q.fix = v[fix] / 100.0f; q.robot = v[robot] / 100.0f; q.glide = std::abs (v[glide] - 60.0f) < 0.05f ? notes::kNaturalGlide : v[glide] / 2000.0; q.size = v[size]; q.shift = v[shift]; q.key = (int) v[key]; q.scale = (int) v[scale]; return q;
    }

    ~NoteSurgeon() override { stopTimer(); quit = true; pool.removeAllJobs (true, 60000); for (auto& c : tape) delete c.load(); for (auto& c : spare) delete c.load(); }

    bool belongsToSong (const juce::String& q) const override { return q == "key" || q == "scale" || q == "grid"; }

    //==========================================================================
    void prepare (double rate) override
    {
        if (listening && std::abs (rate - tapeRate) > 0.5) stopListening();
        for (auto& s : singers) s.prepare (rate);
        wet = 0.0f; heardAt = -1; stream = false; gridNow = {}; stale = true;
    }

    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        if (exporting && opening) for (int k = 0; k < 6000 && opening && ! quit; ++k) juce::Thread::sleep (5);      // your project is still opening
        if (fresh.load (std::memory_order_acquire)) { const juce::SpinLock::ScopedTryLockType g (lock); if (g.isLocked()) { std::swap (play, waiting); fresh = false; stale = true; } }
        alive.fetch_add (1, std::memory_order_relaxed); songPlaying.store (t.playing, std::memory_order_relaxed); songAt.store (t.seconds, std::memory_order_relaxed);
        if (t.playing) { songBpm.store (t.bpm, std::memory_order_relaxed); songZero.store (t.seconds - t.ppq * 60.0 / t.bpm, std::memory_order_relaxed); }

        if (listening.load (std::memory_order_acquire))
        {
            if (t.playing) hear (l, r, n, (juce::int64) std::llround (t.seconds * sr)); else if (runs.load() > 0) heardAll = true;
            stream = false; wet = 0.0f; return;
        }
        double from = t.seconds; bool on = t.playing && play != nullptr;
        if (on) previewing = false;
        else if (play != nullptr && previewing) { if (previewGo.exchange (false)) { previewPos = previewFrom.load(); stream = false; } from = previewPos; on = true; if (from >= previewTo) { previewing = false; on = false; } previewPos += n / sr; }
        if (! on && wet <= 0.0f) { stream = false; return; }
        if (play == nullptr) { stream = false; wet = 0.0f; return; }

        auto at = (juce::int64) std::llround (from * sr); if (stream && (! on || std::abs (at - place) <= 2)) at = place;        // tiny rounding steps are not jumps
        const bool jumped = ! stream || at != place; stream = true; place = at + n; shownAt.store ((double) at / sr, std::memory_order_relaxed);
        notes::Grid g; g.tight = v[tight] / 100.0f; g.step = gridStep ((int) v[grid]); g.bpm = songBpm; g.zero = songZero;
        if (stale || std::abs (g.tight - gridNow.tight) > 1.0e-4f || ! notes::isExactly (g.step, gridNow.step) || (g.tight > 0.001f && (std::abs (g.bpm - gridNow.bpm) > 1.0e-4 || std::abs (g.zero - gridNow.zero) > 1.0e-4))) { gridNow = g; stale = false; notes::placeNotes (play->sheet.notes, g, play->places); notes::makeSpans (play->sheet, play->places, play->spans); }

        bool inside = false; if (on) for (auto& q : play->sheet.take->ranges) inside = inside || ((double) at / sr >= q.from - 1.0e-6 && (double) at / sr < q.to - 0.012);      // your own track is back just before the recording ends
        float a[kChunk] {}, b[kChunk] {}; const auto live = liveOf (v);
        { float x[kChunk] {}, y[kChunk] {}; singers[0].sing (x, y, n, at, play->sheet, play->spans, live); const float g0 = v[lead] / 100.0f; for (int i = 0; i < n; ++i) { a[i] = x[i] * g0; b[i] = y[i] * g0; } }
        struct Copy { int steps; float jump, side; }; static const Copy copies[7][2] = { { { 0, 0, 0 }, { 0, 0, 0 } }, { { 2, 0.04f, -0.5f }, { 0, 0, 0 } }, { { 4, -0.04f, 0.5f }, { 0, 0, 0 } }, { { 2, 0.04f, -0.7f }, { 4, -0.05f, 0.7f } }, { { 0, 12.04f, 0.0f }, { 0, 0, 0 } }, { { 0, -11.96f, 0.0f }, { 0, 0, 0 } }, { { 0, 12.05f, 0.6f }, { 0, -12.04f, -0.6f } } };
        const auto& c = copies[juce::jlimit (0, 6, (int) v[harmony])]; const float up = v[harmLevel] / 100.0f;
        for (int k = 0; k < 2; ++k)
        {
            if (c[k].steps == 0 && notes::isExactly (c[k].jump, 0)) { singers[k + 1].reset(); continue; }
            auto q = live; q.steps = c[k].steps; q.jump = c[k].jump; q.hiss = 0.2f; float x[kChunk] {}, y[kChunk] {}; singers[k + 1].sing (x, y, n, at, play->sheet, play->spans, q);
            const float gl = up * std::min (1.0f, 1.0f - c[k].side), gr = up * std::min (1.0f, 1.0f + c[k].side); for (int i = 0; i < n; ++i) { a[i] += x[i] * gl; b[i] += y[i] * gr; }
        }
        const float want = inside ? 1.0f : 0.0f, step = 1.0f / (float) (sr * 0.004); if (jumped && t.playing) wet = want;
        for (int i = 0; i < n; ++i) { wet = want > wet ? std::min (want, wet + step) : std::max (want, wet - step); l[i] = l[i] * (1.0f - wet) + softTop (a[i]) * wet; r[i] = r[i] * (1.0f - wet) + softTop (b[i]) * wet; }
        if (! on && wet <= 0.0f) stream = false;
    }

    //==========================================================================
    // Some DAWs go silent instead of saying "stopped", so two quiet seconds count as a stop.
    // Listening. The sound thread writes to a tape made of pieces that are ready before it needs them.
    void startListening()
    {
        if (status == Thinking) return;
        for (auto& c : tape) delete c.exchange (nullptr);
        refill(); runs = 0; heardAt = -1; heardAll = false; tapeRate = sr; previewing = false; status = WaitingForPlay; listening.store (true, std::memory_order_release); startTimerHz (20);
    }
    void stopListening()
    {
        if (! listening.exchange (false)) return;
        stopTimer(); if (runs.load() == 0) { status = sheet() != nullptr ? Ready : Empty; return; }
        // One moment for the sound thread to let go of the tape.
        status = Thinking; pool.addJob ([this] { juce::Thread::sleep (30); learnTape(); });
    }
    void service() { if (! listening) return; refill(); if (runs.load() > 0) status = Hearing; const int now = alive; quietTicks = now == lastAlive ? quietTicks + 1 : 0; lastAlive = now; if (heardAll.exchange (false) || (runs.load() > 0 && quietTicks > 40)) stopListening(); }     // called by the timer
    void waitUntilReady() { while (pool.getNumJobs() > 0) juce::Thread::sleep (2); }

    // A sound file. It starts where your DAW is now.
    void openFile (const juce::File& f, double at)
    {
        if (listening) stopListening();
        if (status == Thinking) return;
        status = Thinking;
        pool.addJob ([this, f, at] { juce::AudioBuffer<float> b; const double rate = sr; if (! readSound (f, b, rate, 900.0)) { status = Failed; return; } std::vector<Piece> p; p.push_back ({ (juce::int64) std::llround (std::max (0.0, at) * rate), std::move (b) }); learn (p, rate); });
    }
    void learnBuffer (const juce::AudioBuffer<float>& b, double rate, double at = 0.0) { std::vector<Piece> p; p.push_back ({ (juce::int64) std::llround (at * rate), b }); learn (p, rate); }

    //==========================================================================
    // Editing. All of this happens on the window's thread.
    SheetPtr sheet() const { const juce::ScopedLock g (guard); return current; }
    void remember() { const juce::ScopedLock g (guard); if (current == nullptr) return; past.push_back (current); if (past.size() > 100) past.erase (past.begin()); future.clear(); }
    void change (const std::function<void (std::vector<Note>&)>& f, bool newShapes = false)
    {
        const juce::ScopedLock g (guard); if (current == nullptr) return; auto s = std::make_shared<Sheet> (*current); f (s->notes);
        if (newShapes) s->curves = notes::makeCurves (*s->take, s->notes);
        put (s);
    }
    void edit (const std::function<void (std::vector<Note>&)>& f, bool newShapes = false) { remember(); change (f, newShapes); }
    bool undo() { const juce::ScopedLock g (guard); if (past.empty()) return false; future.push_back (current); auto s = past.back(); past.pop_back(); put (s); return true; }
    bool redo() { const juce::ScopedLock g (guard); if (future.empty()) return false; past.push_back (current); auto s = future.back(); future.pop_back(); put (s); return true; }
    bool canUndo() const { const juce::ScopedLock g (guard); return ! past.empty(); }
    bool canRedo() const { const juce::ScopedLock g (guard); return ! future.empty(); }

    using Picked = std::vector<bool>;
    static constexpr double kShortest = 0.04;
    // Moves the picked notes in time. Notes that touch them stretch along, so a line stays a line.
    static void slide (std::vector<Note>& x, const Picked& p, double by, const notes::Take& take)
    {
        const int n = (int) x.size(); auto on = [&] (int k) { return k >= 0 && k < n && p[(size_t) k]; };
        for (int k = 0; k < n; ++k)
        {
            if (! on (k)) continue;
            const auto& me = x[(size_t) k]; double lo = 0.0, hi = 1.0e9; for (auto& r : take.ranges) if (me.s0 >= r.from - 1.0e-6 && me.s0 < r.to) { lo = r.from; hi = r.to; }
            if (k > 0 && ! on (k - 1) && x[(size_t) k - 1].s0 >= lo - 1.0e-6) lo = std::max (lo, touching (x, k - 1) ? x[(size_t) k - 1].o0 + kShortest : x[(size_t) k - 1].o1);
            if (k + 1 < n && ! on (k + 1) && x[(size_t) k + 1].s0 < hi) hi = std::min (hi, touching (x, k) ? x[(size_t) k + 1].o1 - kShortest : x[(size_t) k + 1].o0);
            by = juce::jlimit (std::min (0.0, lo - me.o0), std::max (0.0, hi - me.o1), by);
        }
        const auto was = x;
        for (int k = 0; k < n; ++k)
        {
            if (! on (k)) continue;
            auto& me = x[(size_t) k]; me.o0 += by; me.o1 += by;
            if (k > 0 && ! on (k - 1) && touching (was, k - 1)) x[(size_t) k - 1].o1 = me.o0;
            if (k + 1 < n && ! on (k + 1) && touching (was, k)) x[(size_t) k + 1].o0 = me.o1;
        }
    }
    static void stretch (std::vector<Note>& x, int k, bool start, double by, const notes::Take& take)
    {
        auto& me = x[(size_t) k]; const int n = (int) x.size(); double lo = 0.0, hi = 1.0e9; for (auto& r : take.ranges) if (me.s0 >= r.from - 1.0e-6 && me.s0 < r.to) { lo = r.from; hi = r.to; }
        if (start) { const bool t = k > 0 && touching (x, k - 1); if (k > 0) lo = std::max (lo, t ? x[(size_t) k - 1].o0 + kShortest : x[(size_t) k - 1].o1); me.o0 = juce::jlimit (std::min (lo, me.o0), std::max (me.o0, me.o1 - kShortest), me.o0 + by); if (t) x[(size_t) k - 1].o1 = me.o0; }
        else { const bool t = k + 1 < n && touching (x, k); if (k + 1 < n) hi = std::min (hi, t ? x[(size_t) k + 1].o1 - kShortest : x[(size_t) k + 1].o0); me.o1 = juce::jlimit (std::min (me.o1, me.o0 + kShortest), std::max (me.o1, hi), me.o1 + by); if (t) x[(size_t) k + 1].o0 = me.o1; }
    }
    static bool touching (const std::vector<Note>& x, int k) { return k >= 0 && k + 1 < (int) x.size() && x[(size_t) k + 1].o0 - x[(size_t) k].o1 < 1.0e-4; }

    // Cuts note k at a spot in the recording. False when a piece would be too small.
    bool cut (int k, double spot)
    {
        const auto s = sheet(); if (s == nullptr || k < 0 || k >= (int) s->notes.size()) return false; const auto& me = s->notes[(size_t) k]; spot = std::round (spot / notes::kFrame) * notes::kFrame; if (spot < me.s0 + 0.03 || spot > me.s1 - 0.03) return false;
        edit ([&] (std::vector<Note>& x)
        {
            auto a = x[(size_t) k], b = a; const double w = (spot - a.s0) / (a.s1 - a.s0), mid = a.o0 + w * (a.o1 - a.o0); a.s1 = b.s0 = spot; a.o1 = b.o0 = mid; a.bendOut = 0.0f; b.bendIn = 0.0f;
            for (auto* q : { &a, &b }) { const float f = notes::middlePitch (*s->take, s->take->frameAt (q->s0), s->take->frameAt (q->s1)); if (f > 0.0f) q->found = f; }
            x[(size_t) k] = a; x.insert (x.begin() + k + 1, b);
        }, true); return true;
    }
    // Glues note k to the next one.
    bool join (int k)
    {
        const auto s = sheet(); if (s == nullptr || k < 0 || k + 1 >= (int) s->notes.size()) return false; if (s->notes[(size_t) k + 1].s0 - s->notes[(size_t) k].s1 > notes::kTouching || ! touching (s->notes, k)) return false;
        edit ([&] (std::vector<Note>& x) { auto& a = x[(size_t) k]; const auto& b = x[(size_t) k + 1]; a.s1 = b.s1; a.o1 = b.o1; a.bendOut = b.bendOut; const float f = notes::middlePitch (*s->take, s->take->frameAt (a.s0), s->take->frameAt (a.s1)); if (f > 0.0f) a.found = f; x.erase (x.begin() + k + 1); }, true); return true;
    }
    // Writes a new tune for the picked notes, near the old one and always in the key.
    void newTune (const Picked& p, const notes::Live& v, juce::Random& rng)
    {
        edit ([&] (std::vector<Note>& x)
        {
            const bool minor = v.scale == 1; double sum = 0.0; int count = 0, last = -1; for (size_t k = 0; k < x.size(); ++k) if (p[k]) { sum += x[k].found; ++count; last = (int) k; } if (count == 0) return;
            const int home = nearestDegree (v.key, minor, (float) (sum / count)); int d = home + rng.nextInt (3) - 1; static const int steps[] = { -2, -1, -1, 0, 1, 1, 2, 2, 4, -4 }; std::vector<int> motif; int at = 0;
            for (size_t k = 0; k < x.size(); ++k)
            {
                if (! p[k]) continue;
                // The first four steps come back later, so it sounds like a tune and not like luck.
                int move; if (at >= 4 && (at / 4) % 2 == 1 && rng.nextFloat() < 0.8f) move = motif[(size_t) (at % 4)]; else move = steps[rng.nextInt (10)]; if (at < 4) motif.push_back (move);
                d += move; if (d > home + 5) d -= 4; if (d < home - 5) d += 4;
                if (x[k].s1 - x[k].s0 > 0.35) { const int in = ((d % 7) + 7) % 7; if (in == 1 || in == 3 || in == 6) d += in == 6 ? 1 : -1; }        // long notes rest on the chord
                if ((int) k == last) d = (int) std::round (d / 7.0) * 7;
                x[k].pitch = (float) (v.key + scaleStep (minor, d)); ++at;
            }
        });
    }
    // Hear a bit while the DAW is stopped.
    void hearFrom (double a, double b) { if (songPlaying) return; previewFrom = std::max (0.0, a); previewTo = b; previewGo = true; previewing = true; }
    void stopHearing() { previewing = false; }

    juce::MidiFile midi (const notes::Live& v, const notes::Grid& g) const
    {
        juce::MidiFile f; f.setTicksPerQuarterNote (960); juce::MidiMessageSequence q; const auto s = sheet();
        if (s != nullptr && ! s->notes.empty())
        {
            std::vector<notes::Place> at; notes::placeNotes (s->notes, g, at); auto beat = [&] (double sec) { return (sec - g.zero) * g.bpm / 60.0; }; const double first = std::floor (beat (at[0].from) / 4.0 + 1.0e-6) * 4.0; float top = 1.0e-6f; for (float x : s->take->loud) top = std::max (top, x);
            for (size_t k = 0; k < at.size(); ++k)
            {
                const auto& n = s->notes[k]; if (n.mute) continue; float big = 0.0f; for (int i = s->take->frameAt (n.s0); i < s->take->frameAt (n.s1); ++i) big = std::max (big, s->take->loud[(size_t) i]);
                const int note = juce::jlimit (0, 127, juce::roundToInt (notes::heardPitch (n, v))), vel = juce::jlimit (30, 127, (int) (127.0f * std::sqrt (big / top) * std::pow (10.0f, n.gain / 40.0f)));
                q.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8) vel), std::max (0.0, beat (at[k].from) - first) * 960.0); q.addEvent (juce::MidiMessage::noteOff (1, note), std::max (0.1, beat (at[k].to) - first) * 960.0 - 1.0);
            }
            q.updateMatchedPairs();
        }
        f.addTrack (q); return f;
    }
    notes::Grid gridOf (const std::vector<float>& v) const { notes::Grid g; g.tight = v[tight] / 100.0f; g.step = gridStep ((int) v[grid]); g.bpm = songBpm; g.zero = songZero; return g; }
    // The whole finished vocal, from the start of the first recorded part.
    juce::AudioBuffer<float> render (const std::vector<float>& v) const
    {
        const auto s = sheet(); if (s == nullptr || s->take->ranges.empty()) return {};
        NoteSurgeon e; e.sr = s->take->rate; e.prepare (e.sr); { const juce::ScopedLock g (e.guard); e.put (std::const_pointer_cast<Sheet> (s)); }
        const double from = s->take->ranges.front().from, to = s->take->ranges.back().to; const int n = (int) ((to - from) * e.sr); juce::AudioBuffer<float> b (2, n + kChunk); b.clear(); Transport t; t.playing = true; t.bpm = songBpm; t.beatsPerSample = t.bpm / 60.0 / e.sr;
        for (int i = 0; i < n; i += kChunk) { t.seconds = from + i / e.sr; t.ppq = (t.seconds - songZero) * t.bpm / 60.0; e.process (b.getWritePointer (0, i), b.getWritePointer (1, i), kChunk, v.data(), t); }
        b.setSize (2, n, true); return b;
    }

    //==========================================================================
    static juce::File folder() { return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("AutismIdol").getChildFile ("Note Surgeon"); }
    void save (juce::ValueTree& t) override
    {
        const juce::ScopedLock g (guard);
        if (opening || (current == nullptr && unopened.isValid())) { t.copyPropertiesFrom (unopened, nullptr); return; }       // not opened yet, or the recording is missing
        if (current == nullptr) return;
        const auto& take = *current->take;
        if (savedTake != current->take.get() && ! take.ranges.empty())
        {
            const int a = (int) std::llround (take.ranges.front().from * take.rate), n = std::min (take.length(), (int) std::llround (take.ranges.back().to * take.rate)) - a; juce::AudioBuffer<float> b (2, std::max (1, n)); for (int c = 0; c < 2; ++c) b.copyFrom (c, 0, take.audio[c].data() + a, std::max (1, n));
            id = juce::Uuid().toString(); folder().createDirectory(); if (writeWavFile (b, take.rate, folder().getChildFile (id + ".wav")) == juce::File()) id = {}; else savedTake = current->take.get();
        }
        t.setProperty ("take", id, nullptr); t.setProperty ("rate", take.rate, nullptr); juce::String r, x; for (auto& q : take.ranges) r << juce::String (q.from, 6) << "," << juce::String (q.to, 6) << ";";
        for (auto& n : current->notes) x << juce::String (n.s0, 6) << "," << juce::String (n.s1, 6) << "," << juce::String (n.found, 4) << "," << juce::String (n.o0, 6) << "," << juce::String (n.o1, 6) << "," << juce::String (n.pitch, 4) << "," << juce::String (n.wobble, 3) << "," << juce::String (n.drift, 3) << "," << juce::String (n.size, 3) << "," << juce::String (n.gain, 3) << "," << juce::String (n.bendIn, 3) << "," << juce::String (n.bendOut, 3) << "," << n.stutter << "," << (n.mute ? 1 : 0) << ";";
        t.setProperty ("ranges", r, nullptr); t.setProperty ("notes", x, nullptr);
    }
    void load (const juce::ValueTree& t) override
    {
        const auto want = t["take"].toString(); if (want.isEmpty() || ! want.containsOnly ("0123456789abcdef-")) return;
        { const juce::ScopedLock g (guard); unopened = t.createCopy(); opening = true; } status = Thinking;
        pool.addJob ([this, want, copy = t.createCopy()]
        {
            const double rate = juce::jlimit (8000.0, 400000.0, (double) copy.getProperty ("rate", 48000.0)); juce::AudioBuffer<float> b; auto take = std::make_shared<notes::Take>(); take->rate = rate; take->ranges = readRanges (copy["ranges"].toString());
            if (take->ranges.empty() || ! readSound (folder().getChildFile (want + ".wav"), b, rate, 3600.0)) { status = Lost; opening = false; return; }
            const int a = (int) std::llround (take->ranges.front().from * rate); for (int c = 0; c < 2; ++c) { take->audio[c].assign ((size_t) (a + b.getNumSamples()), 0.0f); std::copy_n (b.getReadPointer (c), b.getNumSamples(), take->audio[c].begin() + a); }
            notes::study (*take); auto s = std::make_shared<Sheet>(); s->take = take; s->notes = readNotes (copy["notes"].toString()); s->curves = notes::makeCurves (*take, s->notes);
            { const juce::ScopedLock g (guard); id = want; savedTake = take.get(); put (s); unopened = {}; past.clear(); future.clear(); opening = false; } status = Ready;
        });
    }
    std::unique_ptr<juce::Component> createExtra (FxProcessor& p) override;

    std::atomic<int> status { Empty }, foundKey { -1 }, news { 0 };       // news goes up when new notes arrive
    std::atomic<bool> listening { false }, songPlaying { false }, previewing { false }, opening { false }; std::atomic<double> songAt { 0.0 }, songBpm { 120.0 }, songZero { 0.0 }, shownAt { 0.0 };

    class Panel;

private:
    static float softTop (float x) { return std::abs (x) < 0.98f ? x : (x > 0 ? 1.0f : -1.0f) * (0.98f + 0.5f * std::tanh ((std::abs (x) - 0.98f) * 2.0f)); }
    struct Play { Sheet sheet; std::vector<notes::Place> places; std::vector<notes::Span> spans; };
    // Hands new notes to the sound thread. The old ones come back here to be thrown away.
    void put (std::shared_ptr<const Sheet> s) { current = s; auto p = std::make_unique<Play>(); p->sheet = *s; p->places.reserve (s->notes.size() + 1); p->spans.reserve (s->notes.size() * 4 + s->take->ranges.size() * 3 + 4); { const juce::SpinLock::ScopedLockType g (lock); std::swap (waiting, p); fresh.store (true, std::memory_order_release); } }

    static std::vector<notes::Range> readRanges (const juce::String& s) { std::vector<notes::Range> out; for (auto& row : juce::StringArray::fromTokens (s, ";", "")) { const auto q = juce::StringArray::fromTokens (row, ",", ""); if (q.size() == 2 && q[1].getDoubleValue() > q[0].getDoubleValue() && q[0].getDoubleValue() >= (out.empty() ? 0.0 : out.back().to) && q[1].getDoubleValue() < 36000.0) out.push_back ({ q[0].getDoubleValue(), q[1].getDoubleValue() }); } return out; }
    static std::vector<Note> readNotes (const juce::String& s)
    {
        std::vector<Note> out;
        for (auto& row : juce::StringArray::fromTokens (s, ";", ""))
        {
            const auto q = juce::StringArray::fromTokens (row, ",", ""); if (q.size() < 14) continue; auto d = [&] (int k) { const double x = q[k].getDoubleValue(); return std::isfinite (x) ? x : 0.0; }; auto f = [&] (int k, float a, float b) { return juce::jlimit (a, b, (float) d (k)); };
            Note n; n.s0 = d (0); n.s1 = d (1); n.found = f (2, 1.0f, 127.0f); n.o0 = d (3); n.o1 = d (4); n.pitch = f (5, 0.0f, 127.0f); n.wobble = f (6, 0.0f, 4.0f); n.drift = f (7, 0.0f, 4.0f); n.size = f (8, -24.0f, 24.0f); n.gain = f (9, -40.0f, 24.0f); n.bendIn = f (10, -36.0f, 36.0f); n.bendOut = f (11, -36.0f, 36.0f); n.stutter = juce::jlimit (1, 16, q[12].getIntValue()); n.mute = q[13].getIntValue() != 0;
            if (n.s1 > n.s0 && n.o1 > n.o0 && n.s0 >= (out.empty() ? 0.0 : out.back().s1 - 1.0e-6) && n.o0 >= (out.empty() ? 0.0 : out.back().o1 - 1.0e-5)) out.push_back (n);
        }
        return out;
    }

    //==========================================================================
    static constexpr int kPiece = 1 << 17, kPieces = 1024, kSpare = 4, kRuns = 256;
    struct Tape { float d[2][kPiece] {}; };
    struct Run { std::atomic<juce::int64> from { 0 }, to { 0 }; };
    struct Piece { juce::int64 at = 0; juce::AudioBuffer<float> audio; };
    void timerCallback() override { service(); }
    void refill() { for (auto& s : spare) if (s.load() == nullptr) s = new Tape(); }
    void hear (const float* l, const float* r, int n, juce::int64 at)
    {
        if (at < 0 || at + n >= (juce::int64) kPiece * kPieces) return;
        if (heardAt >= 0 && std::abs (at - heardAt) <= 2) at = heardAt;
        int k = runs.load (std::memory_order_relaxed); if (at != heardAt) { if (k >= kRuns) return; list[(size_t) k].from = at; list[(size_t) k].to = at; runs.store (++k, std::memory_order_release); }
        for (int i = 0; i < n; ++i)
        {
            const auto p = (size_t) ((at + i) / kPiece); auto* c = tape[p].load (std::memory_order_acquire);
            if (c == nullptr) { for (auto& s : spare) if ((c = s.exchange (nullptr)) != nullptr) break; if (c == nullptr && exporting) c = new Tape(); if (c == nullptr) { heardAt = -1; return; } tape[p].store (c, std::memory_order_release); }
            const int q = (int) ((at + i) % kPiece); c->d[0][q] = l[i]; c->d[1][q] = r[i];
        }
        list[(size_t) (k - 1)].to.store (at + n, std::memory_order_release); heardAt = at + n;
    }
    void learnTape()
    {
        std::vector<Piece> p; for (int k = 0; k < runs.load(); ++k)
        {
            const auto a = list[(size_t) k].from.load(), b = list[(size_t) k].to.load(); if (b - a < (juce::int64) (tapeRate * 0.1)) continue; Piece q; q.at = a; q.audio.setSize (2, (int) (b - a)); q.audio.clear();
            for (juce::int64 i = a; i < b;) { const int in = (int) (i % kPiece), m = (int) std::min<juce::int64> (kPiece - in, b - i); if (auto* c = tape[(size_t) (i / kPiece)].load()) for (int ch = 0; ch < 2; ++ch) q.audio.copyFrom (ch, (int) (i - a), c->d[ch] + in, m); i += m; } p.push_back (std::move (q));
        }
        for (auto& c : tape) delete c.exchange (nullptr);
        if (p.empty()) { status = sheet() != nullptr ? Ready : Empty; return; } learn (p, tapeRate);
    }
    // Adds new recordings to what is already there, and finds the notes in them.
    void learn (std::vector<Piece>& pieces, double rate)
    {
        auto take = std::make_shared<notes::Take>(); take->rate = rate; const auto old = sheet(); std::vector<Note> keep;
        if (old != nullptr) { keep = old->notes; if (std::abs (old->take->rate - rate) < 0.5) { for (int c = 0; c < 2; ++c) take->audio[c] = old->take->audio[c]; take->ranges = old->take->ranges; } else { const double q = old->take->rate / rate; const int n = (int) (old->take->length() / q); for (int c = 0; c < 2; ++c) { take->audio[c].resize ((size_t) n); juce::LagrangeInterpolator z; auto in = old->take->audio[c]; in.resize (in.size() + 64, 0.0f); z.process (q, in.data(), take->audio[c].data(), n); } take->ranges = old->take->ranges; } }
        juce::String missing; if (old == nullptr) { const juce::ScopedLock g (guard); missing = unopened["notes"].toString(); } const bool lost = missing.isNotEmpty(); if (lost) keep = readNotes (missing);
        auto within = [] (const std::vector<notes::Range>& r, double s) { for (auto& q : r) if (s >= q.from - 1.0e-6 && s < q.to) return true; return false; }; std::vector<notes::Range> newOnes;
        for (auto& p : pieces)
        {
            const auto n = p.audio.getNumSamples(); const auto end = (size_t) (p.at + n); for (int c = 0; c < 2; ++c) { auto& a = take->audio[c]; if (a.size() < end) a.resize (end, 0.0f); std::copy_n (p.audio.getReadPointer (c), n, a.begin() + (long) p.at); }
            const notes::Range r { (double) p.at / rate, (double) end / rate }; newOnes.push_back (r); take->ranges.push_back (r);
        }
        std::sort (take->ranges.begin(), take->ranges.end(), [] (auto& a, auto& b) { return a.from < b.from; }); std::vector<notes::Range> tidy; for (auto& r : take->ranges) if (! tidy.empty() && r.from <= tidy.back().to + 0.001) tidy.back().to = std::max (tidy.back().to, r.to); else tidy.push_back (r); take->ranges = tidy;
        notes::study (*take); auto found = notes::findNotes (*take); std::vector<Note> all;
        // Old notes stay, except where you recorded again. When a recording was missing, the old edits are used again.
        for (auto& k : keep) if (lost ? within (take->ranges, 0.5 * (k.s0 + k.s1)) : ! within (newOnes, 0.5 * (k.s0 + k.s1))) all.push_back (k);
        const auto kept = all; for (auto& f : found) { bool clash = ! within (newOnes, 0.5 * (f.s0 + f.s1)); for (auto& k : kept) clash = clash || (f.s0 < k.s1 - 0.005 && f.s1 > k.s0 + 0.005) || (f.o0 < k.o1 - 0.005 && f.o1 > k.o0 + 0.005); if (! clash) all.push_back (f); }
        std::sort (all.begin(), all.end(), [] (auto& a, auto& b) { return a.s0 < b.s0; }); for (size_t k = 1; k < all.size(); ++k) { all[k].s0 = std::max (all[k].s0, all[k - 1].s1); all[k].o0 = std::max (all[k].o0, all[k - 1].o1); } all.erase (std::remove_if (all.begin(), all.end(), [] (auto& q) { return q.s1 - q.s0 < 0.01 || q.o1 - q.o0 < 0.01; }), all.end());
        auto s = std::make_shared<Sheet>(); s->take = take; s->notes = all; s->curves = notes::makeCurves (*take, all); if (old == nullptr && ! lost) foundKey = notes::guessKey (all);
        { const juce::ScopedLock g (guard); if (current != nullptr) past.push_back (current); future.clear(); unopened = {}; put (s); } status = Ready; ++news;
    }

    juce::CriticalSection guard; std::shared_ptr<const Sheet> current; std::vector<std::shared_ptr<const Sheet>> past, future; juce::ValueTree unopened; juce::String id; const notes::Take* savedTake = nullptr;
    juce::SpinLock lock; std::unique_ptr<Play> play, waiting; std::atomic<bool> fresh { false }, quit { false }, previewGo { false }, heardAll { false }; std::atomic<double> previewFrom { 0.0 }, previewTo { 0.0 };
    notes::Singer singers[3]; notes::Grid gridNow; bool stale = true, stream = false; juce::int64 place = 0, heardAt = -1; float wet = 0.0f; double previewPos = 0.0, tapeRate = 48000.0;
    std::array<std::atomic<Tape*>, kPieces> tape {}; std::array<std::atomic<Tape*>, kSpare> spare {}; std::array<Run, kRuns> list; std::atomic<int> runs { 0 }, alive { 0 }; int lastAlive = 0, quietTicks = 0;
    juce::ThreadPool pool { 1 };
};
} // namespace msg::fx
#include "notes/NotePad.h"
