#pragma once
#include "fx/Speech.h"

namespace msg::fx
{
// Type words, play notes, and it sings them.
class RobotPopstar : public Engine
{
public:
    enum { size, each, letters, pace, robot, breath, vibrato, glide, friends_, toy, octave, restart, echo, room };
    static constexpr int kKeys = 8, kPieces = 48;

    static const Info& info()
    {
        static const Info i {
            "Robot Popstar", "Type your words and play notes. It sings every word you write, in tune. No singer, no samples and nothing to clear.",
            {
                { "size", "Voice size", "Left is a big deep voice, right is a tiny cartoon voice.", -100, 100, 35 },
                choice ("each", "Each key sings", "One part of a word is best for melodies. The whole line is best for talking robots.", { "One part of a word", "One word", "The whole line" }, 0),
                { "letters", "Clear letters", "Left mumbles. Right spits every letter.", 0, 100, 60 },
                choice ("pace", "Talking speed", "How fast the words follow each other when one key sings more than one.", { "1/4", "1/8", "1/8 triplet", "1/16" }, 1),
                { "robot", "Robot", "Hard, bright and perfect. Turn it down for a softer voice.", 0, 100, 40, "", {}, 1 },
                { "breath", "Breath", "More air in the voice.", 0, 100, 15, "", {}, 1 },
                { "vibrato", "Vibrato", "Long notes start to wobble, like a real singer.", 0, 100, 25, "", {}, 1 },
                { "glide", "Glide", "Slides from note to note.", 0, 400, 20, "ms", {}, 1 },
                { "friends", "Copies", "More singers, left and right.", 0, 100, 35, "", {}, 1 },
                { "toy", "Old computer", "Crunchy, like a talking toy from 1985.", 0, 100, 0, "", {}, 1 },
                choice ("octave", "Octave", "Moves the voice up or down.", { "2 down", "1 down", "Normal", "1 up" }, 2, 1),
                choice ("restart", "Words start again", "When it goes back to your first word.", { "When I press play", "Every 4 bars", "Every 8 bars", "Every 16 bars" }, 0),
                { "echo", "Echo", "A bouncing echo in time with your song.", 0, 100, 15, "", {}, 1 },
                { "room", "Room", "A dreamy space around the voice.", 0, 100, 20, "", {}, 1 },
            },
            {
                { "Chrome Idol", "Bright and in tune.", { { "output", -1.5f } } },
                { "Tiny Idol", "A cartoon star.", { { "size", 85 }, { "robot", 65 }, { "friends", 55 } } },
                { "Talking Computer", "Says the whole line on one note.", { { "each", 2 }, { "size", 0 }, { "robot", 100 }, { "vibrato", 0 }, { "friends", 0 }, { "toy", 55 }, { "letters", 85 }, { "echo", 0 }, { "room", 5 }, { "glide", 0 } } },
                { "Sad Hologram", "Soft and far away.", { { "size", 15 }, { "robot", 5 }, { "breath", 60 }, { "glide", 110 }, { "room", 70 }, { "vibrato", 45 }, { "output", -5.5f } } },
                { "Robot Choir Girl", "Play chords with this one.", { { "friends", 90 }, { "room", 60 }, { "size", 45 }, { "robot", 25 }, { "output", -5 } } },
                { "Deep Overlord", "A huge machine.", { { "size", -75 }, { "octave", 1 }, { "robot", 90 }, { "toy", 25 }, { "room", 45 } } },
                { "Rapping Toy", "Every key is a word.", { { "each", 1 }, { "pace", 3 }, { "size", 60 }, { "toy", 70 }, { "letters", 90 }, { "vibrato", 0 }, { "glide", 0 }, { "output", -1.5f } } },
            }, { "Words", "Voice" }, true, 0, 262, 0 };
        return i;
    }

    RobotPopstar() { setText ("I found you on a tiny screen\nprettiest robot I have ever seen\nglitter on my keyboard\nlove is a machine"); }

    void prepare (double rate) override
    {
        for (auto& k : keys) k = {};
        for (auto& t : tubes) { t.reset(); t.sr = rate; }
        for (auto& d : dc) d.reset();
        space.prepare (rate); noise = {}; waiting = {}; head = tail = 0; now = {}; const auto& s = speech::shapeOf (speech::AH); for (size_t k = 0; k < 3; ++k) { f[k] = s.f[k]; wide_[k] = s.b[k]; } voice = breathNow = hiss = nose = 0; hissHz = 5000; hissQ = 1; left = 0; at = 0; line = -1; wasPlaying = false; section = -1; lastNote = -1; bend = 0; held[0] = held[1] = 0; hold = 0; age = 0; more = 0; holding = false; vowelNow = speech::AH; current = -1; follow = 0; shown = -1;
    }
    void noteOn (int note, float vel) override { waiting.add (note, vel); }
    void noteOff (int note) override { for (int k = 0; k < waiting.count; ++k) if (waiting.on[k].note == note) early = true; for (auto& k : keys) if (k.note == note) k.down = false; }
    void allNotesOff() override { for (auto& k : keys) k.down = false; }
    void pitchBend (float st) override { bend = st; }

    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        const auto* s = words.use(); const int count = s != nullptr ? (int) s->syllables.size() : 0;
        if (sayIt.exchange (false) && count > 0) { waiting.add (60, 0.9f); at = 0; speakAll = true; }
        if (t.playing && ! wasPlaying) at = 0;
        wasPlaying = t.playing; static const double bars[] = { 0, 16, 32, 64 }; if (const double q = bars[(int) v[restart]]; q > 0 && t.playing) { const auto k = floorTo ((t.ppq + 0.06) / q); if (k != section) { if (section >= 0 || std::abs (t.ppq - (double) k * q) < 0.2) at = 0; section = k; } }
        const float dt = 1.0f / (float) sr, clear = v[letters] / 100.0f, fast = lerp (0.6f, 1.05f, clear);
        if (waiting.count > 0)
        {
            const bool chord = age < 0.035f && anyDown() && count > 0;       // notes pressed together sing the same word
            for (int k = 0; k < waiting.count; ++k) press (waiting.on[k].note, waiting.on[k].vel, v, chord);
            if (! chord && count > 0) { begin (*s, count, fast); more = speakAll ? 2 : (int) v[each]; follow = beatsOf (v); age = 0; }
            if (early) { for (int k = 0; k < waiting.count; ++k) for (auto& q : keys) if (q.note == waiting.on[k].note && waiting.count == 1) q.short_ = true;
              early = false; }
            waiting.count = 0;
        }
        for (auto& k : keys) if (k.short_ && age > 0.12f) { k.down = false; k.short_ = false; }
        const bool demo = speakAll; bool down = anyDown() || demo;
        const float tuned = v[robot] / 100.0f, small = std::exp2 (v[size] / 100.0f * 0.42f) * 1.03f, go = v[glide] < 1.0f ? 1.0f : glideFor (sr, v[glide] * 0.35), st = v[friends_] / 100.0f, air = v[breath] / 100.0f;
        // More than one word for a key: end each word in time, then move on.
        if (more > 0 && down && count > 0 && current >= 0)
        {
            follow -= t.beatsPerSample * n; const auto& c = s->syllables[(size_t) std::min (current, count - 1)]; const bool stop = more == 1 ? c.lastOfWord : demo ? at == 0 : c.lastOfLine; const double closing = (0.02 + 0.075 * ending.offs + (speech::moves (vowelNow) ? 0.05 : 0.0)) * t.bpm / 60.0;
            if (now.hold && ! (stop && more == 1) && follow <= std::min (closing, beatsOf (v) * 0.55)) finish (0.85f * fast);
            if (follow <= 0) { if (stop) { more = 0; if (demo) { speakAll = false; for (auto& k : keys) k.down = false; down = false; } } else { begin (*s, count, fast); follow += beatsOf (v); } }
        }
        if (holding && ! down) finish (1.0f);
        // Walk through the pieces.
        left -= 1000.0f * dt * (float) n;
        while (left <= 0 && ! now.hold) { if (head == tail) { now.voice = now.breath = now.hiss = 0; now.ease = 18; left = 0; holding = false; vowelOn = false; break; } now = queue[(size_t) head]; head = (head + 1) % kPieces; left += now.ms; if (now.hold) { holding = true; vowelOn = true; heldFor = 0; left = 0; break; } }
        if (now.hold) heldFor += dt * (float) n;
        // Long I, O, A sounds slowly move to their second half.
        speech::Shape want = now.shape; if (now.hold && speech::moves (vowelNow)) { const auto& e = speech::shapeOf (vowelNow, true); const float m = clamp01 ((heldFor - 0.09f) * 2.2f) * 0.55f; for (int k = 0; k < 3; ++k) want.f[k] = lerp (want.f[k], e.f[k], m); }
        const float move = 1.0f - std::exp (-1000.0f * dt * (float) n / (now.ease * lerp (1.3f, tuned > 0.85f ? 0.35f : 0.8f, clear))), quick = 1.0f - std::exp (-1000.0f * dt * (float) n / 5.0f);
        for (size_t k = 0; k < 3; ++k) { f[k] += (want.f[k] - f[k]) * move; wide_[k] += (want.b[k] - wide_[k]) * move; } hissHz += (now.hissHz - hissHz) * (hiss < 0.01f ? 1.0f : move); hissQ = now.hissQ; nose += ((now.nose ? 1.0f : 0.0f) - nose) * move;
        const float v0 = voice, h0 = hiss, b0 = breathNow; voice += (now.voice - voice) * quick; hiss += (now.hiss * (0.35f + 0.9f * clear) - hiss) * quick; breathNow += (now.breath - breathNow) * quick;
        for (auto& q : tubes) q.set (f, wide_, small, hissHz, hissQ, nose);
        std::fill (l, l + n, 0.0f); std::fill (r, r + n, 0.0f); int on = 0; for (auto& k : keys) on += k.gain > 0.001f || k.down; const float even = 1.0f / std::sqrt ((float) std::max (1, on)), bright = lerp (0.03f, 0.16f, tuned);
        for (auto& k : keys)
        {
            if (! k.down && k.gain < 0.001f && ! sounding()) { k.note = -1; k.gain = 0; }
            if (k.note < 0) continue;
            const bool live = k.down || demo || (sounding() && k.last);
            for (int i = 0; i < n; ++i)
            {
                k.gain += ((live ? k.vel : 0.0f) - k.gain) * 0.004f; k.pitch += (k.goal - k.pitch) * go; k.time += dt; k.drift += (noise.next() - k.drift) * 0.002f;
                const float note = k.pitch + bend + 12.0f * (v[octave] - 2.0f) + std::sin (kTau * 5.6f * k.time) * v[vibrato] / 100.0f * 0.5f * clamp01 ((k.time - 0.25f) * 3.0f) + k.drift * 3.0f * (1.0f - tuned), hz = std::min (2000.0f, noteToHz (note));
                for (int c = 0; c < 3; ++c)
                {
                    if (c > 0 && st < 0.01f) break;
                    const float inc = hz * (c == 0 ? 1.0f : c == 1 ? 1.0f + 0.010f * st : 1.0f - 0.009f * st) * dt; k.p[c] = wrapF (k.p[c] + inc); const float x = (lerp (sawWave (k.p[c], inc), pulseWave (k.p[c], 0.22f, inc) * 0.8f, tuned * 0.5f)) * k.gain * even;
                    if (c != 2) l[i] += x * (c == 0 ? 1.0f : st * 0.9f);
                    if (c != 1) r[i] += x * (c == 0 ? 1.0f : st * 0.9f);
                }
            }
        }
        const float crush = v[toy] / 100.0f, steps = std::exp2 (10.0f - 6.0f * crush), keep = crush < 0.01f ? 1.0f : std::min (1.0f, 22050.0f * std::pow (0.28f, crush) / (float) sr);
        for (int i = 0; i < n; ++i)
        {
            const float q = (float) (i + 1) / (float) n, vo = lerp (v0, voice, q), hi = lerp (h0, hiss, q), br = lerp (b0, breathNow, q) + air * 0.3f * vo, a = noise.next(), c = noise.next(); level += ((on > 0 || sounding() ? loudness : 0.0f) - level) * 0.002f;
            float x = dc[0].process (tubes[0].run (l[i] * vo * (1.0f - 0.45f * air) + a * br * 0.22f, a, hi * level, bright)), y = dc[1].process (tubes[1].run (r[i] * vo * (1.0f - 0.45f * air) + c * br * 0.22f, a, hi * level, bright));
            x = std::tanh (x * 1.5f) * 0.42f; y = std::tanh (y * 1.5f) * 0.42f;
            if (crush > 0.01f) { hold += keep; if (hold >= 1.0f) { hold -= 1.0f; held[0] = std::round (x * steps * 2) / steps * 0.5f; held[1] = std::round (y * steps * 2) / steps * 0.5f; } x = lerp (x, held[0], std::min (1.0f, crush * 4.0f)); y = lerp (y, held[1], std::min (1.0f, crush * 4.0f)); }
            l[i] = x; r[i] = y;
        }
        age += dt * (float) n; space.process (l, r, n, v[echo] / 100.0f, v[room] / 100.0f, t); shown.store (current, std::memory_order_relaxed);
    }

    juce::String getText() const { const juce::ScopedLock g (lock); return text; }
    void setText (const juce::String& s) { { const juce::ScopedLock g (lock); text = s.substring (0, 20000); } words.put (std::make_shared<speech::Script> (speech::SoundBook::get().read (s))); }
    std::shared_ptr<const speech::Script> script() const { return words.get(); }
    void save (juce::ValueTree& t) override { t.setProperty ("words", getText(), nullptr); }
    void load (const juce::ValueTree& t) override { if (t.hasProperty ("words")) { setText (t["words"].toString()); ++loaded; } }
    std::unique_ptr<juce::Component> createExtra (FxProcessor&) override { return std::make_unique<Panel> (*this); }
    std::atomic<int> shown { -1 }, loaded { 0 }; std::atomic<bool> sayIt { false }; std::atomic<int> jump { -1 };

private:
    struct Key { int note = -1; bool down = false, last = false, short_ = false; float vel = 1, gain = 0, pitch = 60, goal = 60, time = 0, drift = 0, p[3] {}; };
    bool anyDown() const { for (auto& k : keys) if (k.down) return true; return false; }
    bool sounding() const { return vowelOn || head != tail || left > 0; }
    static double beatsOf (const float* v) { static const double b[] = { 1.0, 0.5, 1.0 / 3.0, 0.25 }; return b[(int) v[pace]]; }
    void press (int note, float vel, const float* v, bool chord)
    {
        float left_ = 0; if (! chord) for (auto& k : keys) { k.last = false; if (! k.down) { left_ = std::max (left_, k.gain); k.note = -1; k.gain = 0; } }
        Key* b = nullptr; for (auto& k : keys) if (k.note == note) b = &k;
        if (b == nullptr) for (auto& k : keys) if (k.note < 0) { b = &k; break; }
        if (b == nullptr) b = &keys[0];
       
        const float from = v[glide] >= 1.0f && lastNote >= 0 ? juce::jlimit ((float) note - 12.0f, (float) note + 12.0f, (float) lastNote) : (float) note; const float g = std::max (left_, b->gain); *b = {}; b->gain = g; b->note = note; b->down = b->last = true; b->vel = 0.45f + 0.55f * vel; loudness = b->vel; b->goal = (float) note; b->pitch = chord ? (float) note : from; b->p[1] = 0.33f; b->p[2] = 0.66f; if (! chord) lastNote = note;
    }
    void add (speech::Piece p, float fast) { const int nextTail = (tail + 1) % kPieces; if (nextTail == head) return; p.ms *= fast * 1.2f; p.ease *= 1.4f; queue[(size_t) tail] = p; tail = nextTail; }
    // The end of the word that is sounding now.
    void finish (float fast)
    {
        if (! now.hold) return;
        now.hold = false; left = 0;
        if (speech::moves (vowelNow)) { speech::Piece p; p.shape = speech::shapeOf (vowelNow, true); p.voice = 1; p.ms = 75; p.ease = 24; add (p, fast); }
        for (int k = 0; k < ending.offs; ++k) speech::pieces (ending.off[(size_t) k], vowelNow, false, [&] (const speech::Piece& p) { add (p, fast); });
        holding = false; vowelOn = false;
    }
    void begin (const speech::Script& s, int count, float fast)
    {
        // When the last word has not ended yet, say its ending quickly.
        if (now.hold) finish (0.62f * fast); else for (int k = head; k != tail; k = (k + 1) % kPieces) { auto& q = queue[(size_t) k]; q.hold = false; q.ms = std::min (q.ms, 28.0f); }
        const auto& y = s.syllables[(size_t) (at % count)]; current = at % count; at = (at + 1) % count; float total = 0; for (int k = 0; k < y.ons; ++k) speech::pieces (y.on[(size_t) k], y.vowel, true, [&] (const speech::Piece& p) { total += p.ms; });
        const float quick = fast * std::min (1.0f, 240.0f / std::max (1.0f, total)); for (int k = 0; k < y.ons; ++k) speech::pieces (y.on[(size_t) k], y.vowel, true, [&] (const speech::Piece& p) { add (p, quick); });
        speech::Piece p; p.shape = speech::shapeOf (y.vowel); p.voice = 1; p.hold = true; p.ease = 17; add (p, 1.0f); vowelNow = y.vowel; ending = y; if (now.hold) { now.hold = false; left = 0; }
    }

    class Panel : public juce::Component, private juce::Timer, private juce::TextEditor::Listener
    {
    public:
        explicit Panel (RobotPopstar& e) : engine (e)
        {
            editor.setMultiLine (true, false); editor.setReturnKeyStartsNewLine (true); editor.setFont (font (18.0f)); editor.setLineSpacing (1.2f); for (int c : { juce::TextEditor::backgroundColourId, juce::TextEditor::outlineColourId, juce::TextEditor::focusedOutlineColourId, juce::TextEditor::shadowColourId }) editor.setColour (c, juce::Colours::transparentBlack); editor.setColour (juce::TextEditor::textColourId, colours::ink); editor.setColour (juce::CaretComponent::caretColourId, colours::pink); editor.setColour (juce::TextEditor::highlightColourId, colours::yellow); editor.setColour (juce::TextEditor::highlightedTextColourId, colours::ink);
            editor.setTextToShowWhenEmpty ("Type your words here.", colours::mute); editor.setText (engine.getText(), false); editor.addListener (this); addAndMakeVisible (editor); hear.setTooltip ("Says all your words, so you can check them."); hear.onClick = [this] { engine.sayIt = true; }; addAndMakeVisible (hear); startTimerHz (30);
        }
        void resized() override { auto r = getLocalBounds().withTrimmedRight (4); side = r.removeFromRight (std::min (330, r.getWidth() / 2)); r.removeFromRight (10); page = r; editor.setBounds (page.reduced (10, 8)); hear.setBounds (side.reduced (14, 12).removeFromBottom (38)); }
        void paint (juce::Graphics& g) override
        {
            g.setColour (colours::paper); g.fillRoundedRectangle (page.toFloat(), 12); g.setColour (colours::ink); g.drawRoundedRectangle (page.toFloat().reduced (1.25f), 12, 2.5f); g.setColour (colours::pink); g.fillRoundedRectangle (side.toFloat(), 12); g.setColour (colours::ink); g.drawRoundedRectangle (side.toFloat().reduced (1.25f), 12, 2.5f);
            const auto s = engine.script(); const int n = s != nullptr ? (int) s->syllables.size() : 0, k = engine.shown.load(); auto r = side.reduced (14, 10); g.setFont (font (14, true)); g.drawText (n == 0 ? "No words yet" : juce::String (n) + " notes to play", r.removeFromTop (18), juce::Justification::left); g.setFont (font (46, true)); g.setColour (colours::paper); g.drawFittedText (n == 0 ? "..." : s->syllables[(size_t) juce::jlimit (0, n - 1, std::max (0, k))].text.trimCharactersAtEnd ("-"), r.removeFromTop (72), juce::Justification::centred, 1, 0.4f);
            juce::String next; for (int q = 1; q <= 6 && n > 0; ++q) next << s->syllables[(size_t) ((std::max (0, k) + q) % n)].text << (s->syllables[(size_t) ((std::max (0, k) + q) % n)].text.endsWithChar ('-') ? "" : " "); g.setColour (colours::ink); g.setFont (font (16, true)); g.drawFittedText ("Next: " + next, r.removeFromTop (44), juce::Justification::centredTop, 2); g.setFont (font (13)); g.drawFittedText ("If it says a word wrong, spell it how it sounds.", r.removeFromTop (34), juce::Justification::centredTop, 2);
        }
    private:
        void textEditorTextChanged (juce::TextEditor&) override { changed = 12; }
        void timerCallback() override { if (changed > 0 && --changed == 0) engine.setText (editor.getText()); if (const int l = engine.loaded.load(); l != seen) { seen = l; editor.setText (engine.getText(), false); } repaint (side); }
        RobotPopstar& engine; juce::TextEditor editor; juce::TextButton hear { "Say my words" }; juce::Rectangle<int> page, side; int changed = 0, seen = 0;
    };

    mutable juce::CriticalSection lock; juce::String text; Handoff<speech::Script> words;
    std::array<Key, kKeys> keys; std::array<speech::Tube, 2> tubes; DcBlock dc[2]; Space space; Noise noise; Waiting waiting; std::array<speech::Piece, kPieces> queue; speech::Piece now; speech::Syllable ending;
    int head = 0, tail = 0, at = 0, line = -1, lastNote = -1, more = 0, vowelNow = speech::AH, current = -1; juce::int64 section = -1; double follow = 0; bool wasPlaying = false, holding = false, vowelOn = false, speakAll = false, early = false; float f[3] {}, wide_[3] {}, voice = 0, breathNow = 0, hiss = 0, nose = 0, hissHz = 5000, hissQ = 1, left = 0, bend = 0, held[2] {}, hold = 0, age = 0, heldFor = 0, level = 0, loudness = 0.8f;
};
} // namespace msg::fx
