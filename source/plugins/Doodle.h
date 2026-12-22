#pragma once
#include "fx/Rack.h"

namespace msg::fx
{
// Draw a line. The line moves the sound.
class Doodle : public Engine
{
public:
    enum { depth, what, length, smooth, also, alsoAmount, bite, later, upside };
    static constexpr int kPoints = 64;

    static const Info& info()
    {
        static const Info i {
            "Doodle", "Draw a line and the sound follows it, in time with your song. Draw pumps, chops, wobbles or a whole build.",
            {
                { "depth", "Depth", "How far the line moves the sound.", 0, 100, 100, "%" },
                choice ("what", "It moves", "What your drawing changes.", { "Volume", "Muffle", "Thin", "Left and right", "Dirt", "Crush", "Space", "Robot" }, 0),
                choice ("length", "Drawing lasts", "How long before the drawing starts again.", { "1/2 beat", "1 beat", "2 beats", "1 bar", "2 bars", "4 bars", "8 bars" }, 1),
                { "smooth", "Smooth", "Left has hard edges. Right is soft.", 0, 100, 20 },
                choice ("also", "It also moves", "A second thing that follows the same line.", { "Nothing", "Volume", "Muffle", "Thin", "Left and right", "Dirt", "Crush", "Space", "Robot" }, 0, 1),
                { "alsoamount", "Second depth", "How far the line moves the second thing.", 0, 100, 50, "%", {}, 1 },
                { "bite", "Loudness back", "Turns the sound up a little when the drawing is mostly low.", 0, 100, 0, "", {}, 1 },
                { "later", "Start later", "Moves the drawing in time.", 0, 100, 0, "%", {}, 1 },
                onOff ("upside", "Upside down", "Flips your drawing.", false, 1),
            },
            {
                { "Pump", "Ducks on every beat.", {} },
                { "Trance Chop", "Fast cuts.", { { "length", 2 }, { "smooth", 5 } } },
                { "Wobble", "A filter that swings.", { { "what", 1 }, { "length", 1 }, { "smooth", 60 } } },
                { "Triplet Trap", "Three against four.", { { "length", 3 }, { "smooth", 10 } } },
                { "Ping Pong", "Left, right, left, right.", { { "what", 3 }, { "length", 2 }, { "smooth", 35 } } },
                { "Big Build", "Four bars that grow.", { { "what", 2 }, { "length", 5 }, { "also", 7 }, { "alsoamount", 60 }, { "smooth", 50 } } },
                { "Broken Radio", "Random dirt.", { { "what", 5 }, { "length", 3 }, { "smooth", 0 }, { "depth", 75 } } },
                { "Heartbeat", "Boom boom.", { { "length", 3 }, { "smooth", 30 } } },
            }, { "Draw", "More" }, false, 0, 262, 0 };
        return i;
    }
    Doodle() { shapeTo (0); }
    std::array<std::atomic<float>, kPoints> line; std::atomic<float> head { 0 };
    static const char* shapeName (int k) { static const char* n[] = { "Pump", "Chop", "Wave", "Triplets", "Sides", "Rise", "Random", "Heart" }; return n[k]; }
    void shapeTo (int k, juce::uint32 seed = 7)
    {
        for (int i = 0; i < kPoints; ++i)
        {
            const float x = (float) i / (float) kPoints; float y = 1; switch (k) { case 0: y = clamp01 (0.04f + 1.15f * std::pow (x * 1.35f, 1.3f)); break; case 1: { static const char* on = "10110110"; y = on[i / 8] == '1' && i % 8 < 6 ? 1.0f : 0.0f; break; } case 2: y = 0.5f + 0.5f * std::cos (kTau * x); break; case 3: { const float p = wrapF (x * 12.0f); y = p < 0.6f ? 1.0f - 0.4f * p : 0.0f; break; } case 4: y = x < 0.5f ? 0.0f : 1.0f; break; case 5: y = x * x; break; case 6: y = dice (seed, (juce::uint32) (i / 4), 3); break; default: { const float p = wrapF (x * 2.0f); y = std::max (std::exp (-p * 9.0f), p > 0.2f ? std::exp (-(p - 0.2f) * 7.0f) : 0.0f); break; } }
            line[(size_t) i] = y;
        }
    }
    void presetChosen (int k) override { shapeTo (k); }
    void surprise (juce::Random& g) override { const int k = g.nextInt (8); shapeTo (k, (juce::uint32) g.nextInt (100000)); }

    void prepare (double rate) override { for (auto& e : fx) e.prepare (rate); y0 = -1; push = 1; }
    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        static const double lens[] = { 0.5, 1, 2, 4, 8, 16, 32 }; const double len = lens[(int) v[length]]; const float s = v[smooth] / 100.0f, go = glideFor (sr, 0.8 + 90.0 * s * s * std::min (1.0, len / 4.0)); float ys[kChunk]; const bool flip = v[upside] > 0.5f;
        float mean = 0; for (auto& p : line) mean += p.load (std::memory_order_relaxed); mean /= (float) kPoints; if (flip) mean = 1 - mean;
        for (int i = 0; i < n; ++i)
        {
            const double x = wrap1 ((t.ppq + t.beatsPerSample * i) / len - v[later] / 100.0) * kPoints; const int k = std::min (kPoints - 1, (int) x); const float f = (float) (x - k), a = line[(size_t) k].load (std::memory_order_relaxed), b = line[(size_t) ((k + 1) % kPoints)].load (std::memory_order_relaxed); float y = lerp (a, lerp (a, b, f), std::min (1.0f, s * 5.0f)); if (flip) y = 1 - y; if (y0 < 0) y0 = y; y0 += (y - y0) * go; ys[i] = y0;
            if (i == 0) head.store ((float) x / kPoints, std::memory_order_relaxed);
        }
        const int w1 = (int) v[what], w2 = (int) v[also] - 1; apply (0, w1, v[depth] / 100.0f, l, r, n, ys, t); if (w2 >= 0 && w2 != w1) apply (1, w2, v[alsoAmount] / 100.0f, l, r, n, ys, t);
        const float want = 1.0f + v[bite] / 100.0f * (1.0f - mean) * 1.2f; for (int i = 0; i < n; ++i) { push += (want - push) * 0.002f; if (push > 1.001f) { l[i] = softCeiling (l[i] * push); r[i] = softCeiling (r[i] * push); } }
    }
    void save (juce::ValueTree& t) override { juce::String o; for (auto& p : line) o << juce::roundToInt (p.load() * 1000.0f) << " "; t.setProperty ("line", o.trim(), nullptr); }
    void load (const juce::ValueTree& t) override { const auto a = juce::StringArray::fromTokens (t["line"].toString(), " ", ""); if (a.size() == kPoints) for (int k = 0; k < kPoints; ++k) line[(size_t) k] = clamp01 ((float) a[k].getIntValue() / 1000.0f); }
    std::unique_ptr<juce::Component> createExtra (FxProcessor&) override { return std::make_unique<Panel> (*this); }
private:
    void apply (int slot, int w, float d, float* l, float* r, int n, const float* ys, const Transport& t)
    {
        if (w == 0) { for (int i = 0; i < n; ++i) { const float g = 1.0f - d * (1.0f - ys[i] * ys[i]); l[i] *= g; r[i] *= g; } return; }
        if (w == 3) { for (int i = 0; i < n; ++i) { const float p = (ys[i] * 2 - 1) * d, a = std::min (1.0f, 1 - p), b = std::min (1.0f, 1 + p), m = 0.5f * (l[i] + r[i]), q = std::abs (p); l[i] = lerp (l[i], m, q) * a; r[i] = lerp (r[i], m, q) * b; } return; }
        // Up is always open and bright. For dirt and the rest, up is more.
        static const int kinds[] = { 0, AnyEffect::muffle, AnyEffect::thin, 0, AnyEffect::dirt, AnyEffect::crush, AnyEffect::space, AnyEffect::robot }; const float y = ys[n - 1]; fx[slot].process (l, r, n, kinds[w], d * (w == 1 ? 1.0f - y : y), t);
    }
    class Board : public juce::Component, private juce::Timer
    {
    public:
        explicit Board (Doodle& e) : engine (e) { startTimerHz (30); }
        void paint (juce::Graphics& g) override
        {
            const auto b = getLocalBounds().toFloat().reduced (1.5f); g.setColour (colours::soft); g.fillRoundedRectangle (b, 12); for (int k = 0; k < 4; k += 2) { g.setColour (colours::soft.darker (0.06f)); g.fillRect (b.getX() + b.getWidth() * (float) k / 4.0f, b.getY() + 2, b.getWidth() / 4.0f, b.getHeight() - 4); }
            juce::Path p; p.startNewSubPath (b.getBottomLeft()); const float w = b.getWidth() / kPoints; for (int k = 0; k < kPoints; ++k) { const float y = yOf (engine.line[(size_t) k].load()); p.lineTo (b.getX() + w * (float) k, y); p.lineTo (b.getX() + w * (float) (k + 1), y); } p.lineTo (b.getBottomRight()); p.closeSubPath(); g.setColour (colours::pink); g.fillPath (p); g.setColour (colours::ink); g.strokePath (p, juce::PathStrokeType (2));
            g.setColour (colours::teal); g.fillRect (b.getX() + b.getWidth() * engine.head.load() - 2, b.getY(), 4.0f, b.getHeight()); g.setColour (colours::ink); g.drawRoundedRectangle (b, 12, 2.5f); g.setFont (font (14, true)); g.drawText ("Draw here", getLocalBounds().reduced (14, 6), juce::Justification::topRight);
        }
        void mouseDown (const juce::MouseEvent& e) override { last = pointOf (e); lastY = valueOf (e); engine.line[(size_t) last] = lastY; repaint(); }
        void mouseDrag (const juce::MouseEvent& e) override { const int k = pointOf (e); const float y = valueOf (e); const int a = std::min (k, last), z = std::max (k, last); for (int q = a; q <= z; ++q) { const float f = last == k ? 1.0f : (float) (q - last) / (float) (k - last); engine.line[(size_t) q] = lerp (lastY, y, f); } last = k; lastY = y; repaint(); }
    private:
        float yOf (float v) const { return lerp ((float) getHeight() - 5.0f, 5.0f, v); }
        int pointOf (const juce::MouseEvent& e) const { return juce::jlimit (0, kPoints - 1, (int) ((float) e.x / (float) getWidth() * kPoints)); }
        float valueOf (const juce::MouseEvent& e) const { return clamp01 (1.0f - ((float) e.y - 5.0f) / ((float) getHeight() - 10.0f)); }
        void timerCallback() override { repaint(); }
        Doodle& engine; int last = 0; float lastY = 0;
    };
    class Panel : public juce::Component
    {
    public:
        explicit Panel (Doodle& e) : board (e) { addAndMakeVisible (board); for (int k = 0; k < 8; ++k) { auto* b = shapes.add (new juce::TextButton (shapeName (k))); b->setTooltip ("Draws this shape for you."); b->onClick = [&e, k] { e.shapeTo (k, (juce::uint32) juce::Random::getSystemRandom().nextInt (100000)); }; addAndMakeVisible (b); } }
        void resized() override { auto r = getLocalBounds().withTrimmedRight (4); layRow (r.removeFromBottom (32), { shapes[0], shapes[1], shapes[2], shapes[3], shapes[4], shapes[5], shapes[6], shapes[7] }, 6); r.removeFromBottom (8); board.setBounds (r); }
    private:
        Board board; juce::OwnedArray<juce::TextButton> shapes;
    };
    AnyEffect fx[2]; float y0 = -1, push = 1;
};
} // namespace msg::fx
