#pragma once
#include "fx/Parts.h"
#include "msg/Theme.h"

namespace msg::fx
{
// A squelchy acid bass with its own pattern.
class AcidIdol : public Engine
{
public:
    enum { squelch, bite, move, fall, accent, wave, slideTime, dirt, echo, play, key, scale, speed, swing, level };
    static constexpr int kSteps = 16, kRows = 13;

    static const Info& info()
    {
        static const Info i {
            "Acid Idol", "A squelchy acid bass that writes its own lines. Press play in your DAW, turn the big knob slowly, and you are at a rave.",
            {
                { "squelch", "Squelch", "The famous knob. Turn it slowly while it plays.", 0, 100, 40, "%" },
                { "bite", "Bite", "Makes it whistle and scream.", 0, 100, 70, "", {}, 1 },
                { "move", "Movement", "How far the filter opens on each note.", 0, 100, 55, "", {}, 1 },
                { "fall", "Fall", "How long each note takes to close.", 0, 100, 35, "", {}, 1 },
                { "accent", "Accent", "How much louder and brighter the marked steps are.", 0, 100, 65, "", {}, 1 },
                choice ("wave", "Wave", "Saw is buzzy. Square is hollow.", { "Saw", "Square" }, 0, 1),
                { "slide", "Slide", "How slow the sliding steps are.", 5, 200, 60, "ms", {}, 1 },
                { "dirt", "Dirt", "Acid needs distortion.", 0, 100, 30, "", {}, 1 },
                { "echo", "Echo", "A bouncing echo in time with your song.", 0, 100, 20, "", {}, 1 },
                choice ("play", "Play", "When the line plays. When your DAW is stopped, hold a key to try it.", { "With my DAW", "All the time", "While I hold a key", "Only my own notes" }, 0),
                choice ("key", "Key", "The key of your song.", keyNames(), 9),
                choice ("scale", "Scale", "The notes New line picks from.", { "Minor", "Dark", "Major", "Two notes" }, 0),
                choice ("speed", "Speed", "How fast the steps go.", { "1/8", "1/16", "1/32" }, 1),
                { "swing", "Swing", "Makes it bounce.", 0, 100, 0, "", {}, 1 },
                { "level", "Low end", "Adds a clean low note under the acid.", 0, 100, 20, "", {}, 1 },
            },
            {
                { "Classic Acid", "The sound of 1988.", {} },
                { "Screaming Acid", "Turn it up and annoy everyone.", { { "squelch", 60 }, { "bite", 92 }, { "dirt", 75 }, { "accent", 90 }, { "echo", 35 }, { "output", 2 } } },
                { "Rubber Bass", "Round and bouncy.", { { "wave", 1 }, { "squelch", 25 }, { "bite", 40 }, { "fall", 20 }, { "level", 60 }, { "dirt", 10 } } },
                { "Hyper Acid", "Double speed.", { { "speed", 2 }, { "squelch", 55 }, { "fall", 15 }, { "dirt", 45 } } },
                { "Slow And Evil", "Half speed with long slides.", { { "speed", 0 }, { "slide", 170 }, { "scale", 1 }, { "squelch", 30 }, { "dirt", 60 }, { "level", 50 } } },
                { "Trance Line", "Bright, wet and hopeful.", { { "squelch", 65 }, { "bite", 55 }, { "echo", 60 }, { "dirt", 15 }, { "swing", 0 } } },
            }, { "Line", "Sound" }, true, 0, 288, 0 };
        return i;
    }

    AcidIdol() { fill (1); }

    // One step: note is the row, or -1 for silence.
    struct Step { std::atomic<int> note { -1 }; std::atomic<bool> loud { false }, slide { false }; };
    std::array<Step, kSteps> steps;

    void fill (juce::uint32 seed)
    {
        juce::Random rng ((juce::int64) seed * 7717 + 5);
        static const int minor[] = { 0, 0, 0, 0, 12, 12, 3, 7, 10, 0, 5, 12 }, dark[] = { 0, 0, 0, 1, 12, 0, 1, 6, 10, 0, 1, 12 }, major[] = { 0, 0, 4, 7, 12, 0, 9, 7, 2, 0, 4, 12 }, two[] = { 0, 0, 0, 12, 0, 12, 0, 0, 12, 0, 0, 12 };
        const int* sets[] = { minor, dark, major, two }; const int* s = sets[juce::jlimit (0, 3, scaleNow.load())];
        for (int k = 0; k < kSteps; ++k) { steps[(size_t) k].note = k == 0 || rng.nextFloat() < 0.78f ? s[k == 0 ? 0 : rng.nextInt (12)] : -1; steps[(size_t) k].loud = rng.nextFloat() < 0.3f; steps[(size_t) k].slide = rng.nextFloat() < 0.25f; }
    }
    void presetChosen (int k) override { static const int sc[] = { 0, 0, 0, 0, 1, 0 }; scaleNow = sc[juce::jlimit (0, 5, k)]; fill ((juce::uint32) k * 13 + 1); }
    void surprise (juce::Random& r) override { fill ((juce::uint32) r.nextInt (1000000)); }

    void prepare (double rate) override { os.prepare(); for (int c = 0; c < 2; ++c) { echoes[c].prepare ((int) (rate * 1.6)); dc[c].reset(); } for (auto& s : z) s = 0.0f; hp.reset(); last = -1; gate = 0; env = amp = phase = 0.0f; pitch = goal = 36.0f; hot = 0.0f; keyHeld = -1; subPhase = 0.0f; heldAt = 0.0; bend = 0.0f; shown = -1; hotNow = 0.0f; sliding = false; }
    int latency() const override { return os.latency(); }
    void noteOn (int note, float vel) override { const bool fresh = keyHeld < 0; keyHeld = note; if (fresh) { heldAt = 0.0; last = -1; } if (ownNotes) { sliding = ! fresh; hit ((float) note, vel > 0.75f, ! fresh); gate = 1 << 30; } }
    void noteOff (int note) override { if (note == keyHeld) { keyHeld = -1; if (ownNotes) gate = 0; } }
    void allNotesOff() override { keyHeld = -1; gate = 0; }
    void pitchBend (float st) override { bend = st; }

    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        bpm.store (t.bpm, std::memory_order_relaxed); scaleNow = (int) v[scale];
        // When the DAW is stopped, holding a key plays the line so you can try it.
        const int mode = (int) v[play]; ownNotes = mode == 3; const bool byKey = mode == 2 || (mode == 0 && ! t.playing), run = mode == 1 || (byKey ? keyHeld >= 0 : mode == 0);
        static const double lens[] = { 0.5, 0.25, 0.125 }; const double len = lens[(int) v[speed]];
        if (! run && ! ownNotes) { last = -1; gate = std::min (gate, 1); shown = -1; }
        const float base = 24.0f + v[key] + (v[key] < 4.5f ? 12.0f : 0.0f) + (byKey && keyHeld >= 0 ? (float) (((keyHeld - (int) v[key]) % 12 + 12) % 12) : 0.0f);
        const float dt = 1.0f / (float) sr, glide = glideFor (sr, v[slideTime] * 0.4), res = std::pow (v[bite] / 100.0f, 0.7f) * 3.9f, acc = v[accent] / 100.0f;
        for (int i = 0; i < n; ++i)
        {
            if (run)
            {
                const double pos = (byKey ? heldAt : t.ppq + t.beatsPerSample * i) / len, pair = std::floor (pos * 0.5) * 2.0, in = pos - pair, mid = 1.0 + 0.34 * v[swing] / 100.0; heldAt += t.beatsPerSample;
                const auto now = (juce::int64) pair + (in >= mid ? 1 : 0);
                if (now != last) { last = now; next ((int) (((now % kSteps) + kSteps) % kSteps), base, (int) (len / t.beatsPerSample)); }
            }
            if (gate > 0) --gate;
            pitch += (goal - pitch) * (sliding ? glide : 1.0f);
            hotNow += (hot * acc - hotNow) * 0.01f;
            const float want = gate > 0 ? 1.0f : 0.0f; amp += (want - amp) * (want > amp ? 0.012f : 0.004f);
            env *= std::exp (-dt / ((0.05f + 0.7f * std::pow (v[fall] / 100.0f, 1.5f)) * (1.0f - 0.55f * hotNow)));
            const float inc = noteToHz (pitch + bend) * dt; phase = wrapF (phase + inc); subPhase = wrapF (subPhase + inc);
            float x = v[wave] < 0.5f ? sawWave (phase, inc) : pulseWave (phase, 0.5f, inc) * 0.75f;
            // Four soft steps in a row with feedback: this is what squelches.
            const float cut = std::min ((float) sr * 0.3f, 90.0f * std::exp2 (v[squelch] / 100.0f * 5.2f + env * (v[move] / 100.0f * 3.6f + hotNow * 1.4f))), g = 1.0f - std::exp (-kTau * cut * dt);
            const float fb = hp.highpass (z[3]) * res * (1.0f + 0.12f * hotNow);
            z[0] += g * (std::tanh (x * 0.9f - fb) - z[0]); z[1] += g * (z[0] - z[1]); z[2] += g * (z[1] - z[2]); z[3] += g * (std::tanh (z[2] * 1.02f) - z[3]);
            const float y = z[3] * (1.0f + res * 0.42f) * amp * (0.62f + 0.5f * hotNow) + std::sin (kTau * subPhase) * amp * v[level] / 100.0f * 0.55f;
            l[i] = r[i] = y;
        }
        hp.set (sr, 110.0f);
        const float d = v[dirt] / 100.0f, rest = std::tanh (0.1f * d), drive = 1.0f + d * d * 26.0f, trim = 0.95f / std::pow (drive, 0.55f), e = v[echo] / 100.0f, gap = (float) std::min (1.5 * sr, 0.75 / t.beatsPerSample);
        os.process (l, r, n, [=] (float s, int) { return (std::tanh (s * drive + 0.1f * d) - rest) * trim; });
        for (int i = 0; i < n; ++i)
        {
            const float x = dc[0].process (l[i]), a = echoes[0].read (gap), b = echoes[1].read (gap);
            echoes[0].push (x + b * 0.5f); echoes[1].push (a * 0.75f);
            l[i] = softCeiling (x + a * e * 0.6f); r[i] = softCeiling (x + b * e * 0.6f);
        }
    }

    void save (juce::ValueTree& t) override { juce::String s; for (auto& x : steps) s << x.note.load() << "," << (x.loud ? 1 : 0) << "," << (x.slide ? 1 : 0) << ";"; t.setProperty ("line", s, nullptr); }
    void load (const juce::ValueTree& t) override
    {
        const auto rows = juce::StringArray::fromTokens (t["line"].toString(), ";", ""); if (rows.size() < kSteps) return;
        for (int k = 0; k < kSteps; ++k) { const auto q = juce::StringArray::fromTokens (rows[k], ",", ""); if (q.size() == 3) { steps[(size_t) k].note = juce::jlimit (-1, kRows - 1, q[0].getIntValue()); steps[(size_t) k].loud = q[1] == "1"; steps[(size_t) k].slide = q[2] == "1"; } }
    }
    juce::MidiFile midi (const std::vector<float>& v) const
    {
        static const double lens[] = { 0.5, 0.25, 0.125 }; const double len = lens[(int) v[speed]] * 960.0; juce::MidiMessageSequence s; const int base = 24 + (int) v[key] + (v[key] < 4.5f ? 12 : 0);
        for (int k = 0; k < kSteps; ++k) if (const int q = steps[(size_t) k].note; q >= 0) { const double at = (k + (k & 1 ? 0.34 * v[swing] / 100.0 : 0.0)) * len; s.addEvent (juce::MidiMessage::noteOn (1, base + q, (juce::uint8) (steps[(size_t) k].loud ? 120 : 80)), at); s.addEvent (juce::MidiMessage::noteOff (1, base + q), at + len * (steps[(size_t) k].slide ? 1.15 : 0.55)); }
        s.addEvent (juce::MidiMessage::endOfTrack(), len * kSteps); s.updateMatchedPairs(); juce::MidiFile f; f.setTicksPerQuarterNote (960); f.addTrack (s); return f;
    }
    std::unique_ptr<juce::Component> createExtra (FxProcessor& p) override { return std::make_unique<Panel> (*this, p); }
    std::atomic<int> shown { -1 }, scaleNow { 0 }; std::atomic<double> bpm { 120.0 };

private:
    void hit (float note, bool loud, bool slideIn) { goal = note; hot = loud ? 1.0f : 0.0f; if (! slideIn) env = 1.0f; }
    void next (int k, float base, int stepLen)
    {
        shown.store (k, std::memory_order_relaxed); const auto& s = steps[(size_t) k]; const int q = s.note; if (q < 0) return;
        const auto& was = steps[(size_t) ((k + kSteps - 1) % kSteps)]; sliding = was.slide && was.note >= 0 && gate > 0;
        hit (base + (float) q, s.loud, sliding); gate = s.slide ? (int) ((float) stepLen * 1.4f) : (int) ((float) stepLen * 0.55f);
    }

    class Panel : public juce::Component, private juce::Timer
    {
    public:
        Panel (AcidIdol& e, FxProcessor& p) : engine (e), proc (p),
            midiButton ("Drag MIDI", "The line as notes.", [this] { auto m = engine.midi (valuesOf (proc)); return writeMidiFile (m, dragFile ("Acid Idol line.mid")); }),
            wavButton ("Drag audio", "The line as sound, 4 bars.", [this] { AcidIdol copy; juce::ValueTree t ("t"); engine.save (t); copy.load (t); auto v = valuesOf (proc); v[play] = 1.0f; return writeWavFile (renderEngine (copy, v, engine.bpm.load(), 16.0), 48000.0, dragFile ("Acid Idol line " + juce::String (juce::roundToInt (engine.bpm.load())) + " bpm.wav")); })
        {
            fresh.setTooltip ("Writes a new line in your scale."); fresh.onClick = [this] { engine.fill ((juce::uint32) juce::Random::getSystemRandom().nextInt (1000000)); repaint(); };
            shift.setTooltip ("Moves the whole line one step later."); shift.onClick = [this] { const int n = engine.steps[kSteps - 1].note; const bool a = engine.steps[kSteps - 1].loud, b = engine.steps[kSteps - 1].slide; for (size_t k = kSteps - 1; k > 0; --k) { engine.steps[k].note = engine.steps[k - 1].note.load(); engine.steps[k].loud = engine.steps[k - 1].loud.load(); engine.steps[k].slide = engine.steps[k - 1].slide.load(); } engine.steps[0].note = n; engine.steps[0].loud = a; engine.steps[0].slide = b; };
            for (auto* b : std::initializer_list<juce::Component*> { &fresh, &shift, &midiButton, &wavButton }) addAndMakeVisible (b);
            startTimerHz (30);
        }
        void resized() override { auto r = getLocalBounds().withTrimmedRight (4); layRow (r.removeFromBottom (36), { &fresh, &shift, &midiButton, &wavButton }, 10); r.removeFromBottom (8); grid = r; grid.removeFromLeft (62); }
        void paint (juce::Graphics& g) override
        {
            const int now = engine.shown.load(), root = (int) getControl (proc, "key"); const float w = (float) grid.getWidth() / kSteps, h = rowH();
            static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
            g.setFont (font (std::min (12.0f, h), true));
            for (int q = 0; q < kRows; ++q)
            {
                const float y = (float) grid.getY() + h * (float) (kRows - 1 - q);
                g.setColour (colours::ink); g.drawText (names[(root + q) % 12], 0, (int) y, 56, (int) h, juce::Justification::centredRight);
                for (int k = 0; k < kSteps; ++k)
                {
                    const auto b = juce::Rectangle<float> ((float) grid.getX() + w * (float) k, y, w, h).reduced (1.0f); const auto& s = engine.steps[(size_t) k]; const bool on = s.note == q;
                    g.setColour (on ? (k == now ? colours::teal : s.loud ? colours::pink : colours::pink.withMultipliedSaturation (0.55f)) : k == now ? colours::tealLt : (k / 4) % 2 ? colours::soft : colours::soft.darker (0.06f)); g.fillRoundedRectangle (on && s.slide ? b.withWidth (w + 4.0f) : b, 3.0f);
                    if (on) { g.setColour (colours::ink); g.drawRoundedRectangle (b, 3.0f, 1.5f); }
                }
            }
            for (int row = 0; row < 2; ++row)
            {
                const float y = (float) grid.getY() + h * kRows + 4.0f + 22.0f * (float) row; g.setColour (colours::ink); g.setFont (font (13.0f, true)); g.drawText (row == 0 ? "Loud" : "Slide", 0, (int) y, 56, 20, juce::Justification::centredRight);
                for (int k = 0; k < kSteps; ++k) { const auto b = juce::Rectangle<float> ((float) grid.getX() + w * (float) k, y, w, 20.0f).reduced (1.5f); const bool on = row == 0 ? engine.steps[(size_t) k].loud : engine.steps[(size_t) k].slide; g.setColour (on ? colours::yellow : colours::paper); g.fillRoundedRectangle (b, 5.0f); g.setColour (colours::ink); g.drawRoundedRectangle (b, 5.0f, 1.5f); }
            }
        }
        void mouseDown (const juce::MouseEvent& e) override { brush = 0; touch (e, true); }
        void mouseDrag (const juce::MouseEvent& e) override { touch (e, false); }
    private:
        float rowH() const { return (float) (grid.getHeight() - 48) / kRows; }
        void touch (const juce::MouseEvent& e, bool first)
        {
            if (e.x < grid.getX() || e.x >= grid.getRight() || e.y < 0) return;
            const int k = juce::jlimit (0, kSteps - 1, (e.x - grid.getX()) * kSteps / grid.getWidth()); auto& s = engine.steps[(size_t) k]; const int q = kRows - 1 - (int) ((float) e.y / rowH());
            if (first) brush = q >= 0 ? (s.note == q ? 1 : 2) : (float) e.y < rowH() * kRows + 26.0f ? (s.loud ? 3 : 4) : (s.slide ? 5 : 6);
            if (brush <= 2 && q >= 0) { if (brush == 2) s.note = q; else s.note = -1; }
            if (brush == 3 || brush == 4) s.loud = brush == 4;
            if (brush >= 5) s.slide = brush == 6;
            repaint();
        }
        void timerCallback() override { repaint(); }
        AcidIdol& engine; FxProcessor& proc; juce::TextButton fresh { "New line" }, shift { "Move it >" }; DragButton midiButton, wavButton; juce::Rectangle<int> grid; int brush = 0;
    };

    Oversampled os; Delay echoes[2]; DcBlock dc[2]; Filter hp;
    float z[4] {}, env = 0, amp = 0, phase = 0, subPhase = 0, pitch = 36, goal = 36, hot = 0, hotNow = 0, bend = 0; juce::int64 last = -1; int gate = 0, keyHeld = -1; double heldAt = 0.0; bool ownNotes = false, sliding = false;
};
} // namespace msg::fx
