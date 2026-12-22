#pragma once
#include "fx/Parts.h"
#include "msg/Theme.h"

namespace msg::fx
{
// Cuts the last bar into sixteen slices and plays them in the order you draw.
class SliceShuffle : public Engine
{
public:
    enum { amount, order, each, length, stretch, pitchy, smooth, echo };
    static constexpr int kSteps = 16;

    static const Info& info()
    {
        static const Info i {
            "Slice Shuffle", "Cuts your sound into 16 slices and plays them in a new order, always in time. Draw the order yourself. Great on loops, vocals and drums.",
            {
                { "amount", "Shuffle", "0 is your normal sound. 100 follows the drawing exactly.", 0, 100, 100, "%" },
                choice ("order", "Order", "Pick one, then click the boxes to change it.", { "Little jumps", "Repeats", "Backwards", "Hyper chop", "Call and answer", "Totally random", "My own" }, 0),
                choice ("each", "Slice size", "How long each slice is.", { "1/32", "1/16", "1/8" }, 1),
                { "length", "Gate", "Cuts each slice shorter.", 5, 100, 100, "%" },
                { "stretch", "Fill", "Repeats the start of a slice to fill it.", 0, 100, 0 },
                { "pitchy", "Pitch jumps", "Slices that moved also change pitch.", 0, 100, 0 },
                { "smooth", "Smooth", "Softens the cuts.", 0, 100, 15 },
                { "echo", "Echo", "A short echo on the slices that moved.", 0, 100, 0 },
            },
            {
                { "Little Jumps", "A small surprise in every bar.", {} },
                { "Vocal Chopper", "Repeats and gaps for vocals.", { { "order", 1 }, { "length", 70 }, { "smooth", 30 } } },
                { "All Backwards", "Every slice in reverse order.", { { "order", 2 }, { "each", 2 } } },
                { "Hyperpop Edit", "Fast, bright and glitchy.", { { "order", 3 }, { "each", 0 }, { "pitchy", 60 }, { "length", 80 } } },
                { "Question And Answer", "Plays half a bar, then talks back to itself.", { { "order", 4 }, { "echo", 40 } } },
                { "Broken Laptop", "Nobody knows what comes next.", { { "order", 5 }, { "stretch", 60 }, { "pitchy", 30 }, { "echo", 25 } } },
            }, { "Controls" }, false, 0, 270, 0 };
        return i;
    }

    // Each box says how many slices to go back in time. Only the past exists, so it can never look ahead.
    static int builtIn (int p, int s, juce::int64 bar)
    {
        static const int t[5][kSteps] = { { 0, 0, 0, 0, 0, 0, 2, 0, 0, 0, 0, 3, 0, 0, 2, 3 }, { 0, 1, 0, 1, 2, 0, 1, 2, 0, 1, 0, 1, 2, 3, 4, 5 }, { 0, 2, 4, 6, 8, 10, 12, 14, 1, 3, 5, 7, 9, 11, 13, 15 }, { 0, 1, 1, 0, 1, 2, 3, 0, 0, 1, 0, 2, 4, 1, 2, 3 }, { 0, 0, 0, 0, 4, 4, 4, 4, 0, 0, 0, 0, 8, 8, 5, 6 } };
        if (p < 5) return t[p][s];
        juce::uint32 d = (juce::uint32) (bar * 977 + s * 131 + 7) * 2654435761u; d ^= d >> 15; return s == 0 ? 0 : (int) (d % 10u) < 4 ? 0 : (int) ((d >> 8) % 12u);
    }
    int step (int p, int s, juce::int64 bar) const { return p >= 6 ? own[(size_t) s].load (std::memory_order_relaxed) : builtIn (p, s, bar); }

    void prepare (double rate) override { for (int c = 0; c < 2; ++c) { past[c].prepare ((int) (rate * 11.0)); echoes[c].prepare ((int) (rate * 1.2)); } now = -1; shown = -1; back = 0; rate_ = 1.0f; }

    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        static const double sizes[] = { 0.125, 0.25, 0.5 }; const double size = sizes[(int) v[each]]; const int len = std::max (64, (int) (size / t.beatsPerSample)); const float mixNow = v[amount] / 100.0f, gate = v[length] / 100.0f, fade = (float) sr * (0.0012f + 0.012f * v[smooth] / 100.0f), gap = (float) std::min (1.1 * sr, 0.375 / t.beatsPerSample), e = v[echo] / 100.0f;
        for (int i = 0; i < n; ++i)
        {
            const float x[2] = { l[i], r[i] }; for (int c = 0; c < 2; ++c) past[c].push (x[c]);
            const double pos = (t.ppq + t.beatsPerSample * i) / size + 1.0e-7; const auto k = (juce::int64) std::floor (pos); const int s = (int) (((k % kSteps) + kSteps) % kSteps);
            if (k != now) { auto at = [&] (juce::int64 q) { return step ((int) v[order], (int) (((q % kSteps) + kSteps) % kSteps), (juce::int64) std::floor ((double) q / kSteps)); }; now = k; back = at (k); wasJump = at (k - 1) > 0; nextJump = at (k + 1) > 0; shown.store (s, std::memory_order_relaxed); static const float st[] = { 0, 12, 0, 7, -12, 12, 5, 0 }; rate_ = back > 0 ? std::exp2 (st[(back + s) & 7] * std::round (v[pitchy] / 100.0f * 2.0f) / 2.0f / 12.0f) : 1.0f; }
            const int in = (int) ((pos - (double) k) * len); int at = in; const int rep = (int) ((float) len * (1.0f - 0.75f * v[stretch] / 100.0f)); if (v[stretch] > 0.5f && back > 0) at = in % std::max (48, rep);
            // While a slice plays faster it can only use sound that already happened.
            const float ago = (float) (back * len) + (float) (in - at) - (float) at * (rate_ - 1.0f); const bool jumped = back > 0; 
            const float edge = std::min (clamp01 ((float) in / fade), clamp01 (((float) len * gate - (float) in) / fade)), inner = std::min (1.0f, std::min ((float) at / 60.0f, jumped && v[stretch] > 0.5f ? (float) (rep - at) / 60.0f : 1.0f));
            const bool leave = ! jumped && gate > 0.99f;
            float* io[2] = { l + i, r + i };
            for (int c = 0; c < 2; ++c)
            {
                float y = leave ? x[c] * std::min (wasJump ? clamp01 ((float) in / fade) : 1.0f, nextJump ? clamp01 ((float) (len - in) / fade) : 1.0f) : (ago < 1.0f ? x[c] : past[c].read (ago)) * std::max (0.0f, edge) * std::max (0.0f, inner);
                const float d = echoes[c].read (gap); echoes[c].push ((jumped ? y : 0.0f) + echoes[1 - c].read (gap) * 0.5f); y += d * e * 0.7f; *io[c] = lerp (x[c], y, mixNow);
            }
        }
    }

    void save (juce::ValueTree& t) override { juce::StringArray a; for (auto& o : own) a.add (juce::String (o.load())); t.setProperty ("order", a.joinIntoString (" "), nullptr); }
    void load (const juce::ValueTree& t) override { const auto a = juce::StringArray::fromTokens (t["order"].toString(), " ", ""); if (a.size() == kSteps) for (int k = 0; k < kSteps; ++k) own[(size_t) k] = juce::jlimit (0, 15, a[k].getIntValue()); }
    std::unique_ptr<juce::Component> createExtra (FxProcessor& p) override { return std::make_unique<Panel> (*this, p); }
    std::array<std::atomic<int>, kSteps> own {}; std::atomic<int> shown { -1 };

private:
    class Panel : public juce::Component, private juce::Timer
    {
    public:
        Panel (SliceShuffle& e, FxProcessor& p) : engine (e), proc (p) { twist.setTooltip ("Draws a new order."); clear.setTooltip ("Puts every slice back in its place."); twist.onClick = [this] { goOwn(); auto& r = juce::Random::getSystemRandom(); for (int k = 1; k < kSteps; ++k) engine.own[(size_t) k] = r.nextFloat() < 0.45f ? 0 : r.nextInt (std::min (k + 1, 9)); }; clear.onClick = [this] { goOwn(); for (auto& o : engine.own) o = 0; }; addAndMakeVisible (twist); addAndMakeVisible (clear); startTimerHz (30); }
        void resized() override { auto r = getLocalBounds().withTrimmedRight (4); layRow (r.removeFromBottom (36), { &clear, &twist }, 10); r.removeFromBottom (8); area = r; }
        void paint (juce::Graphics& g) override
        {
            g.setColour (colours::soft); g.fillRoundedRectangle (area.toFloat(), 12.0f); const int p = juce::roundToInt (getControl (proc, "order")), now = engine.shown.load(); const auto r = inner(); const float w = r.getWidth() / kSteps, h = r.getHeight() / kSteps;
            for (int s = 0; s < kSteps; ++s)
            {
                if (s == now) { g.setColour (colours::tealLt); g.fillRect (r.getX() + w * (float) s, r.getY(), w, r.getHeight()); } g.setColour (colours::ink.withAlpha (s % 4 == 0 ? 0.4f : 0.12f)); g.fillRect (r.getX() + w * (float) s, r.getY(), 1.5f, r.getHeight());
                const int back = engine.step (p, s, 0), from = ((s - back) % kSteps + kSteps) % kSteps; const auto b = juce::Rectangle<float> (r.getX() + w * (float) s, r.getBottom() - h * (float) (from + 1), w, std::max (h, 9.0f)).reduced (1.5f, 0.5f);
                g.setColour (back == 0 ? colours::paper : colours::pink); g.fillRoundedRectangle (b, 3.0f); g.setColour (colours::ink); g.drawRoundedRectangle (b, 3.0f, 1.5f);
            }
            g.setColour (colours::ink); g.setFont (font (12.5f, true)); g.drawText ("Which slice plays", area.getX() + 10, area.getY() + 5, 200, 16, juce::Justification::left); g.drawRoundedRectangle (area.toFloat().reduced (1.0f), 12.0f, 2.5f);
        }
        void mouseDown (const juce::MouseEvent& e) override { mouseDrag (e); }
        void mouseDrag (const juce::MouseEvent& e) override { const auto r = inner(); if (! area.expanded (4).contains (e.getPosition())) return; goOwn(); const int s = juce::jlimit (0, kSteps - 1, (int) ((e.position.x - r.getX()) / r.getWidth() * kSteps)), from = juce::jlimit (0, kSteps - 1, (int) ((r.getBottom() - e.position.y) / r.getHeight() * kSteps)); engine.own[(size_t) s] = ((s - from) % kSteps + kSteps) % kSteps; repaint(); }
    private:
        juce::Rectangle<float> inner() const { return area.toFloat().reduced (10.0f, 8.0f).withTrimmedTop (14.0f); }
        void goOwn() { const int p = juce::roundToInt (getControl (proc, "order")); if (p >= 6) return; for (int k = 0; k < kSteps; ++k) engine.own[(size_t) k] = builtIn (p, k, 0); setControl (proc, "order", 6); }
        void timerCallback() override { repaint (area); }
        SliceShuffle& engine; FxProcessor& proc; juce::TextButton clear { "Back to normal" }, twist { "New order" }; juce::Rectangle<int> area;
    };
    Delay past[2], echoes[2]; juce::int64 now = -1; float rate_ = 1.0f; int back = 0; bool wasJump = false, nextJump = false;
};
} // namespace msg::fx
