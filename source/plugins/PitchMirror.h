#pragma once
#include "fx/Parts.h"
#include "msg/Theme.h"

namespace msg::fx
{
// Shows how in tune you sing.
class PitchMirror : public Engine
{
public:
    enum { guide, key, scale, how, strict, voice };
    static constexpr int kPast = 512;

    static const Info& info()
    {
        static const Info i {
            "Pitch Mirror", "A mirror for your voice. See the note you sing and how close it is. It never judges, and it helps you practise.",
            {
                { "guide", "Guide", "Plays the right note quietly in your ear. Turn it to 0 before you export.", 0, 100, 0, "%" },
                choice ("key", "Key", "The key of your song.", { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }, 9),
                choice ("scale", "Notes", "Which notes count as right.", { "Major", "Minor", "All notes" }, 1),
                choice ("how", "Guide plays", "The note nearest to you, or always the first note of the key.", { "Your nearest note", "The key note" }, 0),
                { "strict", "Strict", "How close you must be for it to turn teal.", 0, 100, 40 },
                { "voice", "Your voice", "How loud you hear yourself.", 0, 100, 100, "%" },
            },
            {
                { "Just Look", "Shows your pitch and changes nothing.", {} },
                { "Sing Along", "Plays the note you are aiming for.", { { "guide", 45 } } },
                { "Find The Key", "Hums the key note, so you can start in tune.", { { "guide", 40 }, { "how", 1 } } },
                { "Hard Mode", "Only perfect notes turn teal.", { { "strict", 95 }, { "guide", 20 } } },
            }, { "Controls" }, false, 0, 270, 0, false };
        return i;
    }

    void prepare (double rate) override { pitch.prepare (rate); env.setup (rate, 3.0f, 60.0f); env.reset(); phase = 0.0f; gain = 0.0f; hz = 220.0f; count = 0; }

    void process (float* l, float* r, int n, const float* v, const Transport&) override
    {
        const int home = (int) v[key], s = (int) v[scale]; if (clear.exchange (false)) { good = 0; all = 0; for (auto& p : past) p.store (0.0f); }
        for (int i = 0; i < n; ++i)
        {
            const float x = 0.5f * (l[i] + r[i]), e = env.process (std::abs (x)); const bool fresh = pitch.push (x), on = pitch.voiced && e > 0.008f && pitch.since > 2;
            if (fresh) { const float note = pitch.note(); if (on) { target = nearest (note, home, s); const bool ok = std::abs (note - (float) target) * 100.0f < 55.0f - 0.42f * v[strict]; ++all; if (ok) ++good; here.store (note); right.store (ok); } else here.store (0.0f);
                if (++count >= 3) { count = 0; const int at = (pos.load() + 1) % kPast; past[(size_t) at].store (on ? note : 0.0f, std::memory_order_relaxed); pos.store (at); } }
            const bool root = v[how] > 0.5f; const float want = (on || root) ? v[guide] / 100.0f * 0.35f : 0.0f; gain += (want - gain) * 0.0008f; hz += (noteToHz ((float) (root ? 48 + home : target)) - hz) * 0.003f; phase = wrapF (phase + hz / (float) sr);
            const float tone = (std::sin (kTau * phase) + 0.3f * std::sin (2.0f * kTau * phase) + 0.12f * std::sin (3.0f * kTau * phase)) * gain * (root ? clamp01 (0.0f + e * 200.0f) : 1.0f), me = v[voice] / 100.0f; l[i] = l[i] * me + tone; r[i] = r[i] * me + tone;
        }
    }
    static int nearest (float note, int home, int s) { return s == 2 ? (int) std::round (note) : home + scaleStep (s == 1, nearestDegree (home, s == 1, note)); }
    int score() const { const int a = all.load(); return a < 20 ? -1 : juce::roundToInt (100.0 * good.load() / a); }
    std::unique_ptr<juce::Component> createExtra (FxProcessor& p) override { return std::make_unique<Panel> (*this, p); }
    std::array<std::atomic<float>, kPast> past {}; std::atomic<int> pos { 0 }, good { 0 }, all { 0 }; std::atomic<float> here { 0.0f }; std::atomic<bool> right { false }, clear { false };
private:
    class Panel : public juce::Component, private juce::Timer
    {
    public:
        Panel (PitchMirror& e, FxProcessor& p) : engine (e), proc (p) { again.setTooltip ("Clears the score."); again.onClick = [this] { engine.clear = true; }; addAndMakeVisible (again); startTimerHz (40); }
        void resized() override { area = getLocalBounds().withTrimmedRight (4); side = area.removeFromRight (150); again.setBounds (side.reduced (10, 10).removeFromBottom (34)); area.removeFromRight (10); }
        void paint (juce::Graphics& g) override
        {
            g.setColour (colours::soft); g.fillRoundedRectangle (area.toFloat(), 12.0f); const int home = juce::roundToInt (getControl (proc, "key")), s = juce::roundToInt (getControl (proc, "scale")); const float strictBy = 0.55f - 0.0042f * getControl (proc, "strict"); const auto r = area.toFloat().reduced (4.0f); const float h = r.getHeight() / kSpan; auto yOf = [&] (float note) { return r.getBottom() - (note - low) * h; };
            g.saveState(); g.reduceClipRegion (area.reduced (3)); g.setFont (font (12.0f, true));
            for (int q = (int) low - 1; q <= (int) (low + kSpan) + 1; ++q) { if (nearest ((float) q, home, s) != q) continue; const float y = yOf ((float) q); const bool root = (q - home) % 12 == 0; g.setColour (root ? colours::yellow : colours::paper); g.fillRect (r.getX() + 36.0f, y - h * 0.42f, r.getWidth(), h * 0.84f); g.setColour (colours::ink); g.drawText (noteName (q), (int) r.getX() + 4, (int) (y - 8), 34, 16, juce::Justification::left); }
            const int p = engine.pos.load(); float lastX = 0, lastY = 0; bool had = false; for (int k = 0; k < kShow; ++k) { const float note = engine.past[(size_t) ((p - kShow + 1 + k + 4 * kPast) % kPast)].load(); const float x = r.getX() + 40.0f + (r.getWidth() - 60.0f) * (float) k / (float) kShow; if (note < 1.0f) { had = false; continue; } const float y = yOf (note); const bool ok = std::abs (note - (float) nearest (note, home, s)) < strictBy; g.setColour (ok ? colours::teal : colours::pink); if (had && std::abs (y - lastY) < h * 6) g.drawLine (lastX, lastY, x, y, 6.0f); else g.fillEllipse (x - 3, y - 3, 6, 6); lastX = x; lastY = y; had = true; }
            g.restoreState(); g.setColour (colours::ink); g.drawRoundedRectangle (area.toFloat().reduced (1.0f), 12.0f, 2.5f);
            auto b = side.reduced (6, 10); const float note = engine.here.load(); g.setFont (font (46.0f, true)); g.setColour (note < 1.0f ? colours::mute : colours::ink); g.drawText (note < 1.0f ? "-" : noteName (nearest (note, home, s)), b.removeFromTop (56), juce::Justification::centred);
            g.setFont (font (14.0f, true)); g.drawFittedText (note < 1.0f ? "Sing something" : engine.right.load() ? "Right on it" : note > (float) nearest (note, home, s) ? "A bit too high" : "A bit too low", b.removeFromTop (24), juce::Justification::centred, 1); b.removeFromTop (14); const int sc = engine.score(); g.setColour (colours::pink.darker (0.1f)); g.setFont (font (32.0f, true)); g.drawText (sc < 0 ? "-" : juce::String (sc) + "%", b.removeFromTop (40), juce::Justification::centred); g.setColour (colours::ink); g.setFont (font (13.0f)); g.drawText ("in tune so far", b.removeFromTop (18), juce::Justification::centred);
        }
    private:
        void timerCallback() override { const float note = engine.here.load(); if (note > 1.0f) { const float want = note - kSpan * 0.5f; if (note < low + 3.0f || note > low + kSpan - 3.0f || moving) { low += (want - low) * 0.12f; moving = std::abs (want - low) > 1.0f; } } repaint(); }
        static constexpr float kSpan = 16.0f; static constexpr int kShow = 320; PitchMirror& engine; FxProcessor& proc; juce::TextButton again { "Start again" }; juce::Rectangle<int> area, side; float low = 50.0f; bool moving = false;
    };
    VoicePitch pitch; Envelope env; float phase = 0.0f, gain = 0.0f, hz = 220.0f; int count = 0, target = 57;
};
} // namespace msg::fx
