#pragma once
#include "fx/NotePanel.h"
#include "plugins/IdolSynth.h"

namespace msg::fx
{
// One finger, whole chords, always in key.
class ChordBuddy : public Engine
{
public:
    enum { bright, key, scale, colour, rhythm, strum, smooth, low, sound, octave, swing, space };

    static const Info& info()
    {
        static const Info i {
            "Chord Buddy", "Play whole chords with one finger. They always fit your key. Click a pad, or play white keys. Yellow pads are good next chords.",
            {
                { "bright", "Bright", "Opens the synth up.", 0, 100, 60, "%" },
                choice ("key", "Key", "The key of your song.", keyNames(), 9),
                choice ("scale", "Mood", "Minor sounds darker, major sounds happier.", scaleNames(), 1),
                choice ("colour", "Chord type", "Triad is simple. 7th and 9th are dreamy. Power is heavy.", { "Triad", "7th", "9th", "Open and airy", "Power" }, 1),
                choice ("rhythm", "Rhythm", "Hold a chord and it plays this rhythm.", { "Hold", "Off beats", "Bouncy", "Every 1/8", "Rave", "Gallop", "One by one" }, 0),
                { "strum", "Strum", "The time between the first and last note, like a guitar.", 0, 150, 12, "ms", {}, 1 },
                onOff ("smooth", "Smooth moves", "Keeps your hand in one place, so chords flow into each other.", true, 1),
                { "low", "Bass note", "Adds a low note under the chord.", 0, 100, 50, "", {}, 1 },
                choice ("sound", "Sound", "What plays the chords.", { "Hyperpop Saws", "Phone Bells", "Trance Pluck", "Rave Stab", "Angel Choir", "Toy Piano", "Pumping Pad" }, 0, 1),
                choice ("octave", "Octave", "Moves the chords up or down.", { "1 down", "Normal", "1 up" }, 1, 1),
                { "swing", "Swing", "Makes the rhythm bounce.", 0, 100, 0, "", {}, 1 },
                { "space", "Space", "A big dreamy room.", 0, 100, 25, "", {}, 1 },
            },
            {
                { "Big Saws", "Wide, warm and easy.", {} },
                { "Bouncy Pop", "A happy bounce.", { { "scale", 0 }, { "key", 0 }, { "rhythm", 2 }, { "sound", 2 }, { "colour", 0 }, { "bright", 70 }, { "output", 5.5f } } },
                { "Sad Bells", "For the bridge.", { { "sound", 1 }, { "colour", 2 }, { "strum", 60 }, { "space", 55 }, { "low", 25 } } },
                { "Rave Chords", "Short, loud and fast.", { { "sound", 3 }, { "rhythm", 4 }, { "colour", 0 }, { "space", 30 }, { "bright", 75 } } },
                { "Clouds", "Slow voices.", { { "sound", 4 }, { "colour", 3 }, { "strum", 120 }, { "space", 75 }, { "output", 2 } } },
                { "Music Box Story", "The chord, one note at a time.", { { "sound", 5 }, { "rhythm", 6 }, { "colour", 1 }, { "octave", 2 }, { "low", 0 }, { "strum", 0 }, { "output", 2 } } },
            }, { "Chords", "Sound" }, true, 0, 350, 0 };
        return i;
    }

    ChordBuddy() { for (auto* s : info().params[sound].choices) bank.push_back (IdolSynth::presetValues (s)); }

    void prepare (double rate) override { synth.sr = rate; synth.prepare (rate); ringing.fill ({}); chord = -1; stepNow = -1; order = 0; keysHeld.fill (false); padWas = -1; }
    int latency() const override { return synth.latency(); }

    // White keys are the seven chords of the key. Black keys play the chord below with the opposite mood.
    void noteOn (int note, float vel) override { keysHeld[(size_t) note] = true; velocity = vel; static const int deg[12] = { 0, 0, 1, 1, 2, 3, 3, 4, 4, 5, 5, 6 }; static const bool black[12] = { 0, 1, 0, 1, 0, 0, 1, 0, 1, 0, 1, 0 }; pick (deg[note % 12] + (black[note % 12] ? 7 : 0), note); }
    void noteOff (int note) override { keysHeld[(size_t) note] = false; if (note == fromKey) { chord = -1; fromKey = -1; } }
    void allNotesOff() override { keysHeld.fill (false); chord = -1; fromKey = -1; }

    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        const int pad = pressed.load (std::memory_order_relaxed); if (pad != padWas) { padWas = pad; if (pad >= 0) { velocity = 0.8f; pick (pad, 200); } else if (fromKey == 200) { chord = -1; fromKey = -1; } }
        const float ms = (float) sr * 0.001f;
        const int mode = (int) v[rhythm]; bool strike = false, release = chord < 0;
        const double pos = t.ppq * 4.0, pair = std::floor (pos * 0.5) * 2.0; const auto stepNew = (juce::int64) pair + (pos - pair >= 1.0 + 0.34 * v[swing] / 100.0 ? 1 : 0);
        static const char* beats[] = { "", "0010001000100010", "1001001000101000", "1010101010101010", "1001001001001010", "1011101110111011", "1010101010101010" };
        if (fresh) { strike = mode == 0 || mode == 6; fresh = false; release = true; order = 0; if (mode != 0) { stepNow = stepNew - 1; if (mode != 6) strike = false; } }
        if (mode != 0 && stepNew != stepNow) { stepNow = stepNew; if (chord >= 0) { if (beats[mode][(int) (((stepNew % 16) + 16) % 16)] == '1') strike = release = true; else if (mode != 6) release = true; } }
        if (release) for (auto& q : ringing) if (q.on) { q.off = true; }
        for (auto& q : ringing) if (q.on && q.off) { if (q.wait <= 0) { synth.noteOff (q.note); log.finish (q.log, t.ppq); } q = {}; }
        if (strike && chord >= 0)
        {
            int notes[6]; const int count = build (chord, v, notes); shownChord.store (chord, std::memory_order_relaxed);
            if (mode == 6) { const int k = order++ % std::max (1, count * 2 - 2), at = k < count ? k : count * 2 - 2 - k; add (notes[at], 0, 1.0f); }
            else for (int k = 0; k < count; ++k) add (notes[k], (int) (v[strum] * ms * (float) k / (float) std::max (1, count - 1)), 0.9f);
        }
        if (chord < 0) shownChord.store (-1, std::memory_order_relaxed);
        for (auto& q : ringing) if (q.on && q.wait > 0) { q.wait -= n; if (q.wait <= 0) { synth.noteOn (q.note, q.vel); q.log = log.add (t.ppq, q.note, q.vel); } }
        auto& values = bank[(size_t) v[sound]]; values[IdolSynth::bright] = v[bright]; values[IdolSynth::space] = v[space]; values[IdolSynth::sub] = 0.0f;
        synth.process (l, r, n, values.data(), t);
    }

    static juce::String chordName (int pad, int home, bool minor)
    {
        static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }; const int d = pad % 7, root = scaleStep (minor, d); int third = scaleStep (minor, d + 2) - root, fifth = scaleStep (minor, d + 4) - root; if (pad >= 7) { third = third == 3 ? 4 : 3; fifth = 7; }
        return juce::String (names[(home + root) % 12]) + (fifth == 6 ? "dim" : third == 3 ? "m" : "");
    }

    void save (juce::ValueTree& t) override { t.setProperty ("tidy", tidy.load(), nullptr); }
    void load (const juce::ValueTree& t) override { tidy = juce::jlimit (0, 3, (int) t.getProperty ("tidy", 2)); }
    std::unique_ptr<juce::Component> createExtra (FxProcessor& p) override { return std::make_unique<Panel> (*this, p); }
    NoteLog log; std::atomic<int> tidy { 2 }, pressed { -1 }, shownChord { -1 };

private:
    struct Ring { bool on = false, off = false; int note = 0, wait = 0, log = -1; float vel = 0.8f; };
    void pick (int c, int from) { chord = c; fromKey = from; fresh = true; }
    void add (int note, int wait, float level) { for (auto& q : ringing) if (! q.on) { q = {}; q.on = true; q.note = juce::jlimit (12, 115, note); q.wait = wait + 1; q.vel = velocity * level; return; } }

    int build (int pad, const float* v, int* out) const
    {
        const bool minor = v[scale] > 0.5f, flip = pad >= 7; const int d = pad % 7, home = 48 + (int) v[key] - ((int) v[key] > 6 ? 12 : 0) + 12 * ((int) v[octave] - 1), root = home + scaleStep (minor, d);
        auto tone = [&] (int up) { int x = home + scaleStep (minor, d + up); if (flip && up == 2) { const int gap = x - root; x = root + (gap == 3 ? 4 : 3); } if (flip && up == 4) x = root + 7; if (flip && up == 6) x = root + 10; return x; };
        int c = 0; const int kind = (int) v[colour];
        if (kind == 4) { out[c++] = root; out[c++] = root + 7; out[c++] = root + 12; }
        else if (kind == 3) { out[c++] = root; out[c++] = tone (4); out[c++] = tone (2) + 12; out[c++] = tone (8); }
        else { out[c++] = root; out[c++] = tone (2); out[c++] = tone (4); if (kind >= 1) out[c++] = tone (6); if (kind == 2) out[c++] = tone (8); }
        if (v[smooth] > 0.5f && kind < 3) for (int k = 0; k < c; ++k) { while (out[k] > home + 14) out[k] -= 12; while (out[k] < home + 2) out[k] += 12; }
        std::sort (out, out + c);
        if (v[low] > 1.0f) { for (int k = c; k > 0; --k) out[k] = out[k - 1]; out[0] = root - 12 > home - 5 ? root - 24 : root - 12; ++c; }
        return c;
    }

    class Panel : public juce::Component, private juce::Timer
    {
    public:
        Panel (ChordBuddy& e, FxProcessor& p) : engine (e), proc (p), notes (e.log, e.tidy, "Chord Buddy", "Play some chords. They show up here, ready to drag out.") { addAndMakeVisible (notes); startTimerHz (30); }
        void resized() override { auto r = getLocalBounds().withTrimmedRight (4); pads = r.removeFromTop (122); r.removeFromTop (8); notes.setBounds (r.withWidth (getWidth())); }
        void paint (juce::Graphics& g) override
        {
            const bool minor = getControl (proc, "scale") > 0.5f; const int home = (int) getControl (proc, "key"), now = engine.shownChord.load(); if (now >= 0) last = now;
            // Where each chord usually goes next.
            static const std::array<std::array<int, 3>, 7> minorNext { { { 5, 2, 6 }, { 4, 0, 5 }, { 6, 5, 3 }, { 0, 6, 4 }, { 0, 5, 2 }, { 6, 2, 0 }, { 0, 2, 5 } } }, majorNext { { { 4, 5, 3 }, { 4, 3, 0 }, { 5, 3, 1 }, { 4, 0, 5 }, { 0, 5, 3 }, { 3, 4, 1 }, { 0, 5, 2 } } };
            const auto& next = (minor ? minorNext : majorNext)[(size_t) (last % 7)];
            for (int k = 0; k < 14; ++k)
            {
                const auto b = box (k); const bool on = k == now, good = k < 7 && last >= 0 && std::find (next.begin(), next.end(), k) != next.end();
                g.setColour (colours::ink); g.fillRoundedRectangle (b.translated (2.0f, 2.0f), 10.0f); g.setColour (on ? colours::pink : good ? colours::yellow : k < 7 ? colours::paper : colours::tealLt); g.fillRoundedRectangle (b, 10.0f); g.setColour (colours::ink); g.drawRoundedRectangle (b, 10.0f, 2.0f);
                g.setFont (font (k < 7 ? 21.0f : 15.0f, true)); g.drawText (chordName (k, home, minor), b, juce::Justification::centred);
            }
        }
        void mouseDown (const juce::MouseEvent& e) override { for (int k = 0; k < 14; ++k) if (box (k).contains (e.position)) engine.pressed = k; }
        void mouseUp (const juce::MouseEvent&) override { engine.pressed = -1; }
        ~Panel() override { engine.pressed = -1; }
    private:
        juce::Rectangle<float> box (int k) const { const float w = (float) pads.getWidth() / 7.0f; return k < 7 ? juce::Rectangle<float> (w * (float) k, 0.0f, w, 76.0f).reduced (3.0f) : juce::Rectangle<float> (w * (float) (k - 7), 78.0f, w, 42.0f).reduced (3.0f); }
        void timerCallback() override { repaint (pads); }
        ChordBuddy& engine; FxProcessor& proc; NotePanel notes; juce::Rectangle<int> pads; int last = 0;
    };

    IdolSynth synth; std::vector<std::vector<float>> bank; std::array<Ring, 24> ringing {}; std::array<bool, 128> keysHeld {};
    int chord = -1, fromKey = -1, order = 0, padWas = -1; bool fresh = false; float velocity = 0.8f; juce::int64 stepNow = -1;
};
} // namespace msg::fx
