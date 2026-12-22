#pragma once
#include "fx/Puller.h"

namespace msg::fx
{
// Draw a movement, and knobs in your other MSG plugins follow it.
class PuppetStrings : public Puller
{
public:
    enum { pull, string, length, smooth, later, upside, here };
    static const Info& info()
    {
        static const Info i {
            "Puppet Strings", "Draw a movement and tie it to any knob in your other MSG plugins. The knob then moves by itself, in time with your song.",
            {
                { "pull", "Pull", "How far the string moves.", 0, 100, 100, "%" },
                choice ("string", "String", "The colour you pick on the other plugin.", stringNames(), 0),
                choice ("length", "One round takes", "How long before the drawing starts again.", { "1/4 beat", "1/2 beat", "1 beat", "2 beats", "1 bar", "2 bars", "4 bars", "8 bars", "16 bars" }, 4),
                { "smooth", "Smooth", "Left has hard edges. Right is soft.", 0, 100, 30 },
                { "later", "Start later", "Moves the drawing in time.", 0, 100, 0, "%" },
                onOff ("upside", "Upside down", "Flips your drawing."),
                hereParam(),
            },
            {
                { "Slow Wave", "Up and down, once a bar.", {} },
                { "Every Beat", "Drops on the beat, then climbs back.", { { "length", 2 }, { "smooth", 5 }, { "here", 1 } } },
                { "Slow Climb", "Rises for eight bars.", { { "length", 7 }, { "smooth", 0 } } },
                { "Stairs", "Eight steps up.", { { "length", 5 }, { "smooth", 0 } } },
                { "Chop Chop", "On and off.", { { "length", 4 }, { "smooth", 0 }, { "here", 1 } } },
                { "Heartbeat", "Boom boom.", { { "length", 4 }, { "smooth", 20 }, { "here", 2 } } },
                { "Swinging Light", "Left and right.", { { "length", 5 }, { "smooth", 60 }, { "here", 3 } } },
            }, { "Controls" }, false, 0, 250 };
        return i;
    }
    PuppetStrings() { shapeTo (0); }
    static constexpr int kShapes = 8;
    static const char* shapeName (int k) { static const char* n[] = { "Wave", "Drop", "Climb", "Stairs", "Chop", "Heart", "Swing", "Random" }; return n[k]; }
    static float shapeOf (int k, float x, int i, juce::uint32 seed)
    {
        switch (k)
        {
            case 1: return clamp01 (std::pow (x * 1.25f, 1.4f)); case 2: return x; case 3: return std::floor (x * 8.0f) / 7.0f; case 4: return "1011011011010110"[i / 4] == '1' ? 1.0f : 0.0f;
            case 5: return x < 0.25f ? std::exp (-x * 18.0f) : 0.75f * std::exp (-(x - 0.25f) * 14.0f); case 6: return 0.5f - 0.5f * std::cos (kTau * x); case 7: return strings::dice (seed, i / 4); default: return 0.5f + 0.5f * std::sin (kTau * x);
        }
    }
    void shapeTo (int k, juce::uint32 seed = 7) { for (int i = 0; i < strings::kLine; ++i) line[(size_t) i] = shapeOf (k, (float) i / (float) strings::kLine, i, seed); }
    void presetChosen (int k) override { shapeTo (std::min (k, kShapes - 1)); }
    void surprise (juce::Random& g) override { shapeTo (g.nextInt (kShapes), (juce::uint32) g.nextInt (100000)); }
    std::array<std::atomic<float>, strings::kLine> line; std::atomic<float> head { 0 };
    bool belongsToSong (const juce::String& id) const override { return id == "string"; }
    bool taken() const override { return grip.taken; }

    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        static const float lens[] = { 0.25f, 0.5f, 1, 2, 4, 8, 16, 32, 64 }; auto& m = grip.mine; const bool flip = v[upside] > 0.5f; const float p = v[pull] / 100.0f, len = lens[(int) v[length]];
        m.kind = strings::drawing; m.length = len; m.smooth = v[smooth] / 100.0f; m.later = std::min (0.9999f, v[later] / 100.0f); m.pull = p; for (size_t k = 0; k < strings::kLine; ++k) { const float y = line[k].load (std::memory_order_relaxed); m.line[k].store (flip ? 1.0f - y : y, std::memory_order_relaxed); }
        colour = (int) v[string]; grip.pull ((int) v[string], 1); const double at = t.ppq + t.beatsPerSample * n; head = (float) wrap1 (at / len - v[later] / 100.0); moveHere (l, r, n, (int) v[here], strings::valueAt (m, at, t.playing), p);
    }
    void save (juce::ValueTree& t) override { juce::String o; for (auto& p : line) o << juce::roundToInt (p.load() * 1000.0f) << " "; t.setProperty ("line", o.trim(), nullptr); }
    void load (const juce::ValueTree& t) override { const auto a = juce::StringArray::fromTokens (t["line"].toString(), " ", ""); if (a.size() == strings::kLine) for (int k = 0; k < strings::kLine; ++k) line[(size_t) k] = clamp01 ((float) a[k].getIntValue() / 1000.0f); }
    std::unique_ptr<juce::Component> createExtra (FxProcessor&) override { return std::make_unique<Panel> (*this); }
private:
    class Paper : public juce::Component, private juce::Timer
    {
    public:
        explicit Paper (PuppetStrings& e) : engine (e) { startTimerHz (30); }
        void paint (juce::Graphics& g) override
        {
            const auto b = getLocalBounds().toFloat().reduced (1.5f); g.setColour (colours::soft); g.fillRoundedRectangle (b, 12); g.setColour (colours::soft.darker (0.06f)); for (int k = 0; k < 8; k += 2) g.fillRect (b.getX() + b.getWidth() * (float) k / 8.0f, b.getY() + 2, b.getWidth() / 8.0f, b.getHeight() - 4);
            juce::Path p; p.startNewSubPath (b.getBottomLeft()); const float w = b.getWidth() / (float) strings::kLine; for (int k = 0; k < strings::kLine; ++k) { const float y = yOf (engine.line[(size_t) k].load()); p.lineTo (b.getX() + w * (float) k, y); p.lineTo (b.getX() + w * (float) (k + 1), y); } p.lineTo (b.getBottomRight()); p.closeSubPath();
            g.setColour (stringColour (engine.colour.load())); g.fillPath (p); g.setColour (colours::ink); g.strokePath (p, juce::PathStrokeType (2.5f)); g.fillRect (b.getX() + b.getWidth() * engine.head.load() - 2, b.getY(), 4.0f, b.getHeight()); g.drawRoundedRectangle (b, 12, 2.5f);
        }
        void mouseDown (const juce::MouseEvent& e) override { last = pointOf (e); lastY = valueOf (e); engine.line[(size_t) last] = lastY; repaint(); }
        void mouseDrag (const juce::MouseEvent& e) override { const int k = pointOf (e); const float y = valueOf (e); for (int q = std::min (k, last); q <= std::max (k, last); ++q) { const float f = last == k ? 1.0f : (float) (q - last) / (float) (k - last); engine.line[(size_t) q] = lerp (lastY, y, f); } last = k; lastY = y; repaint(); }
    private:
        float yOf (float v) const { return lerp ((float) getHeight() - 5.0f, 5.0f, v); }
        int pointOf (const juce::MouseEvent& e) const { return juce::jlimit (0, strings::kLine - 1, (int) ((float) e.x / (float) getWidth() * (float) strings::kLine)); }
        float valueOf (const juce::MouseEvent& e) const { return clamp01 (1.0f - ((float) e.y - 5.0f) / ((float) getHeight() - 10.0f)); }
        void timerCallback() override { if (! calm::on() || ++tick % 4 == 0) repaint(); }
        PuppetStrings& engine; int last = 0, tick = 0; float lastY = 0;
    };
    class Panel : public juce::Component
    {
    public:
        explicit Panel (PuppetStrings& e) : paper (e), view (e) { addAndMakeVisible (paper); addAndMakeVisible (view); for (int k = 0; k < kShapes; ++k) { auto* b = shapes.add (new juce::TextButton (shapeName (k))); b->setTooltip ("Draws this shape for you. Then change it with your mouse."); b->onClick = [&e, k] { e.shapeTo (k, (juce::uint32) juce::Random::getSystemRandom().nextInt (100000)); }; addAndMakeVisible (b); } }
        void resized() override { auto r = getLocalBounds(); view.setBounds (r.removeFromBottom (92)); r.removeFromBottom (8); r.removeFromRight (4); layRow (r.removeFromBottom (32), { shapes[0], shapes[1], shapes[2], shapes[3], shapes[4], shapes[5], shapes[6], shapes[7] }, 6); r.removeFromBottom (8); paper.setBounds (r); }
    private:
        Paper paper; StringView view; juce::OwnedArray<juce::TextButton> shapes;
    };
    strings::Grip grip;
};
} // namespace msg::fx
