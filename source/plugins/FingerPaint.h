#pragma once
#include "fx/Rack.h"

namespace msg::fx
{
// Move your finger. The sound follows.
class FingerPaint : public Engine
{
public:
    enum { amount, colour, loop, bars, x, y, soft, bounce };
    static constexpr int kDots = 256, kColours = 8;

    static const Info& info()
    {
        static const Info i {
            "Finger Paint", "Move the dot and two effects follow it. Press Record, move the dot, and it plays your movement again and again, in time with your song.",
            {
                { "amount", "Amount", "How strong the paint is.", 0, 100, 100, "%" },
                choice ("colour", "Paint", "Which two effects you play.", { "Water", "Fire", "Space", "Robot", "Glitch", "Ghost", "Party", "Chaos" }, 0),
                onOff ("loop", "My movement", "On plays the movement you recorded. Off uses the dot.", false),
                choice ("bars", "Movement lasts", "How long before your movement starts again.", { "1 bar", "2 bars", "4 bars", "8 bars" }, 1),
                { "x", "Left and right", "Where the dot is. Your DAW can move this.", 0, 100, 0, "%", {}, 1 },
                { "y", "Up and down", "Where the dot is. Your DAW can move this.", 0, 100, 0, "%", {}, 1 },
                { "soft", "Slow paint", "The sound follows the dot more slowly.", 0, 100, 10, "", {}, 1 },
                onOff ("bounce", "Spring back", "The dot jumps back to clean when you let go.", true, 1),
            },
            {
                { "Water", "Right is muffled, up is space.", {} },
                { "Fire", "Right is dirt, up is echo.", { { "colour", 1 } } },
                { "Outer Space", "Right is thin, up is a huge room.", { { "colour", 2 }, { "soft", 45 } } },
                { "Robot", "Right is a robot, up is crushed.", { { "colour", 3 } } },
                { "Glitch", "Right stutters, up is thin.", { { "colour", 4 }, { "soft", 0 } } },
                { "Ghost Circle", "Moves by itself in a slow circle.", { { "colour", 5 }, { "loop", 1 }, { "bars", 2 } } },
                { "Party Zigzag", "Moves by itself, fast.", { { "colour", 6 }, { "loop", 1 }, { "bars", 0 } } },
                { "Total Chaos", "Everything at once.", { { "colour", 7 }, { "loop", 1 }, { "bars", 1 }, { "amount", 80 } } },
            }, { "Paint", "Dot" }, false, 0, 300, 0 };
        return i;
    }
    FingerPaint() { path (0); }
    struct Pair { int right, up; const char *rightName, *upName; };
    static const Pair& pairOf (int k) { using A = AnyEffect; static const Pair p[] = { { A::muffle, A::space, "Muffle", "Space" }, { A::dirt, A::echo, "Dirt", "Echo" }, { A::thin, A::space, "Thin", "Space" }, { A::robot, A::crush, "Robot", "Crush" }, { A::stutter, A::thin, "Stutter", "Thin" }, { A::chorus, A::echo, "Chorus", "Echo" }, { A::shake, A::dirt, "Shake", "Dirt" }, { A::stutter, A::crush, "Stutter", "Crush" } }; return p[juce::jlimit (0, kColours - 1, k)]; }
    void path (int k) { for (int q = 0; q < kDots; ++q) { const float p = (float) q / (float) kDots; float a = 0.5f - 0.5f * std::cos (kTau * p), b = 0.5f + 0.5f * std::sin (kTau * p); if (k == 6) { a = wrapF (p * 4) < 0.5f ? 0.1f : 0.8f; b = p; } if (k == 7) { a = dice (5, (juce::uint32) (q / 32)); b = dice (9, (juce::uint32) (q / 16)) * 0.7f; } moveX[(size_t) q] = a; moveY[(size_t) q] = b; } }
    void presetChosen (int k) override { path (k); }
    void surprise (juce::Random& g) override { path (5 + g.nextInt (3)); }
    std::array<std::atomic<float>, kDots> moveX, moveY; std::atomic<float> nowX { 0 }, nowY { 0 }, where { 0 }; std::atomic<bool> recording { false }; std::atomic<double> beat { 0 };

    void prepare (double rate) override { for (auto& e : fx) e.prepare (rate); ax = ay = -1; lastDot = -1; }
    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        static const double lens[] = { 4, 8, 16, 32 }; const double p = wrap1 (t.ppq / lens[(int) v[bars]]) * kDots; const int k = std::min (kDots - 1, (int) p); float gx = v[x] / 100.0f, gy = v[y] / 100.0f; beat.store (t.ppq, std::memory_order_relaxed); where.store ((float) (p / kDots), std::memory_order_relaxed);
        if (recording.load (std::memory_order_relaxed)) { int q = lastDot < 0 || modTo (k - lastDot, kDots) > 16 ? k : (lastDot + 1) % kDots; for (int c = 0; c < 17; ++c) { moveX[(size_t) q].store (gx, std::memory_order_relaxed); moveY[(size_t) q].store (gy, std::memory_order_relaxed); if (q == k) break; q = (q + 1) % kDots; } lastDot = k; }
        else { lastDot = -1; if (v[loop] > 0.5f) { const float f = (float) (p - k); const auto a = (size_t) k, b = (size_t) ((k + 1) % kDots); gx = lerp (moveX[a].load (std::memory_order_relaxed), moveX[b].load (std::memory_order_relaxed), f); gy = lerp (moveY[a].load (std::memory_order_relaxed), moveY[b].load (std::memory_order_relaxed), f); } }
        const float go = 1.0f - std::exp (-(float) n / (float) sr / (0.002f + 0.6f * std::pow (v[soft] / 100.0f, 2.0f))); if (ax < 0) { ax = gx; ay = gy; } ax += (gx - ax) * go; ay += (gy - ay) * go; nowX.store (ax, std::memory_order_relaxed); nowY.store (ay, std::memory_order_relaxed);
        const auto& c = pairOf ((int) v[colour]); const float m = v[amount] / 100.0f; auto a01 = [m] (float q) { return m * clamp01 ((q - 0.02f) / 0.98f); }; fx[0].process (l, r, n, c.right, a01 (ax), t); fx[1].process (l, r, n, c.up, a01 (ay), t); for (int i = 0; i < n; ++i) { l[i] = softCeiling (l[i]); r[i] = softCeiling (r[i]); }
    }
    void save (juce::ValueTree& t) override { for (auto* m : { &moveX, &moveY }) { juce::String o; for (auto& q : *m) o << juce::roundToInt (q.load() * 1000.0f) << " "; t.setProperty (m == &moveX ? "movex" : "movey", o.trim(), nullptr); } }
    void load (const juce::ValueTree& t) override { for (auto* m : { &moveX, &moveY }) { const auto a = juce::StringArray::fromTokens (t[m == &moveX ? "movex" : "movey"].toString(), " ", ""); if (a.size() == kDots) for (int k = 0; k < kDots; ++k) (*m)[(size_t) k] = clamp01 ((float) a[k].getIntValue() / 1000.0f); } }
    std::unique_ptr<juce::Component> createExtra (FxProcessor& p) override { return std::make_unique<Pad> (*this, p); }
private:
    class Pad : public juce::Component, private juce::Timer
    {
    public:
        Pad (FingerPaint& e, FxProcessor& p) : engine (e), proc (p) { rec.setClickingTogglesState (true); rec.setTooltip ("Turn this on, then move the dot while your song plays."); addAndMakeVisible (rec); startTimerHz (30); }
        ~Pad() override { engine.recording = false; }
        void resized() override { rec.setBounds (getWidth() - 130, 12, 112, 32); }
        void paint (juce::Graphics& g) override
        {
            const auto b = getLocalBounds().toFloat().withTrimmedRight (4).reduced (1.5f); const auto& c = pairOf ((int) getControl (proc, "colour")); g.setGradientFill ({ colours::tealLt, b.getBottomLeft(), colours::pink, b.getTopRight(), false }); g.fillRoundedRectangle (b, 14);
            juce::Path p; for (int k = 0; k <= kDots; k += 2) { const auto q = place (engine.moveX[(size_t) (k % kDots)].load(), engine.moveY[(size_t) (k % kDots)].load()); if (k == 0) p.startNewSubPath (q); else p.lineTo (q); } const bool mine = getControl (proc, "loop") > 0.5f || rec.getToggleState(); g.setColour (colours::paper.withAlpha (mine ? 0.9f : 0.3f)); g.strokePath (p, juce::PathStrokeType (3, juce::PathStrokeType::curved));
            const auto d = place (engine.nowX.load(), engine.nowY.load()); g.setColour (engine.recording ? juce::Colours::red : colours::yellow); g.fillEllipse (juce::Rectangle<float> (34, 34).withCentre (d)); g.setColour (colours::ink); g.drawEllipse (juce::Rectangle<float> (34, 34).withCentre (d), 3); g.drawRoundedRectangle (b, 14, 2.5f);
            g.setFont (font (17, true)); g.drawText (juce::String (c.rightName) + "  >", b.reduced (14, 8), juce::Justification::bottomRight); g.drawText (juce::String ("^  ") + c.upName, b.reduced (14, 8), juce::Justification::topLeft); g.drawText ("Clean", b.reduced (14, 8).withTrimmedLeft (24), juce::Justification::bottomLeft);
        }
        void mouseDown (const juce::MouseEvent& e) override { if (rec.getToggleState()) { setControl (proc, "loop", 0); engine.recording = true; } mouseDrag (e); }
        void mouseDrag (const juce::MouseEvent& e) override { setControl (proc, "x", 100.0f * clamp01 (((float) e.x - 20.0f) / ((float) getWidth() - 44.0f))); setControl (proc, "y", 100.0f * clamp01 (1.0f - ((float) e.y - 20.0f) / ((float) getHeight() - 40.0f))); }
        void mouseUp (const juce::MouseEvent&) override { if (engine.recording) { engine.recording = false; rec.setToggleState (false, juce::dontSendNotification); setControl (proc, "loop", 1); } if (getControl (proc, "bounce") > 0.5f) { setControl (proc, "x", 0); setControl (proc, "y", 0); } }
    private:
        juce::Point<float> place (float a, float b) const { return { 20.0f + a * ((float) getWidth() - 44.0f), 20.0f + (1.0f - b) * ((float) getHeight() - 40.0f) }; }
        void timerCallback() override { repaint(); }
        FingerPaint& engine; FxProcessor& proc; juce::ToggleButton hidden; juce::TextButton rec { "Record" };
    };
    AnyEffect fx[2]; float ax = -1, ay = -1; int lastDot = -1;
};
} // namespace msg::fx
