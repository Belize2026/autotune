#pragma once
#include "fx/More.h"

// The shared parts of the compressors: the maths, a fair volume and the picture.
namespace msg::fx
{
// How many dB to turn down at this level. slope is 0 for nothing and 1 for a wall.
inline float squash (float db, float line, float slope, float knee = 6.0f)
{
    const float over = db - line; if (over <= -knee * 0.5f) return 0.0f; if (over >= knee * 0.5f) return over * slope;
    const float x = over + knee * 0.5f; return slope * x * x / (2.0f * std::max (0.01f, knee));
}
inline float slopeOf (float ratio) { return 1.0f - 1.0f / ratio; }

// Keeps the result as loud as the sound that came in, so louder does not win by itself.
struct Fair
{
    // It listens to the last few seconds, so it does not undo the squeeze between one word and the next.
    double in = 0, out = 0, heard = 0, longest = 1; float make = 1.0f, step = 0.0003f;
    void prepare (double rate) { in = out = heard = 0; longest = rate * 6.0; make = 1.0f; step = glideFor (rate, 60.0); }
    float process (float power, float newPower, bool on, float most = 8.0f)
    {
        if (power > 1.0e-7f) { heard = std::min (heard + 1.0, longest); const double k = 1.0 / std::max (longest * 0.01, heard); in += (power - in) * k; out += (newPower - out) * k; }
        const float to = on ? juce::jlimit (0.1f, most, (float) std::sqrt ((in + 1.0e-9) / (out + 1.0e-9))) : 1.0f; make += (to - make) * step; return make;
    }
};

// The last few seconds of a compressor. The sound thread writes, the screen reads.
struct SqueezeStory
{
    static constexpr int kSize = 250;
    std::array<std::atomic<float>, kSize> in {}, out {}, down {}; std::atomic<int> at { 0 }; std::atomic<float> now { 0.0f };
    void prepare (double rate) { every = std::max (1, (int) (rate * 0.018)); count = 0; a = b = 0; d = 0; }
    void push (float x, float y, float downDb)        // the loudest side in and out, and how far it is turned down
    {
        a = std::max (a, x); b = std::max (b, y); if (std::abs (downDb) > std::abs (d)) d = downDb;
        if (++count < every) return;
        const int k = at.load (std::memory_order_relaxed); in[(size_t) k].store (a, std::memory_order_relaxed); out[(size_t) k].store (b, std::memory_order_relaxed); down[(size_t) k].store (d, std::memory_order_relaxed);
        now.store (d, std::memory_order_relaxed); at.store ((k + 1) % kSize, std::memory_order_release); count = 0; a = b = 0; d = 0;
    }
private:
    int every = 800, count = 0; float a = 0, b = 0, d = 0;
};

// Your sound going past, with a pink line for how far it is held down, and the shape of the squeeze.
class SqueezeView : public juce::Component, private juce::Timer
{
public:
    // curve: turns a level in dB into the level that comes out. lines: levels to mark, which you can drag.
    struct Line { const char* id; const char* name; };
    SqueezeView (SqueezeStory& s, FxProcessor& p, std::function<float (float)> curveToShow, std::vector<Line> drag = {}) : story (s), proc (p), curve (std::move (curveToShow)), lines (std::move (drag)) { startTimerHz (30); }
    std::function<void()> before;      // called once before each picture
    void paint (juce::Graphics& g) override
    {
        if (before) before();
        auto all = getLocalBounds().toFloat().withTrimmedRight (4.0f); const auto square = curve ? all.removeFromRight (all.getHeight()) : juce::Rectangle<float>(); if (curve) all.removeFromRight (10.0f); const auto r = all.reduced (1.5f); wave = r;
        g.setColour (colours::soft); g.fillRoundedRectangle (r, 12.0f); const int k = story.at.load (std::memory_order_acquire); const float w = r.getWidth() / (float) SqueezeStory::kSize;
        { juce::Graphics::ScopedSaveState save (g); g.reduceClipRegion (r.toNearestInt()); juce::Path a, b, d;
          for (int i = 0; i < SqueezeStory::kSize; ++i)
          {
              const auto q = (size_t) ((k + i) % SqueezeStory::kSize); const float x = r.getX() + w * (float) i, ya = yOf (gainToDb (story.in[q].load() + 1.0e-5f)), yb = yOf (gainToDb (story.out[q].load() + 1.0e-5f)), yd = r.getY() + 4.0f + std::abs (story.down[q].load()) * r.getHeight() / 48.0f;
              a.addRectangle (x, ya, w + 0.4f, r.getBottom() - ya); b.addRectangle (x, yb, w + 0.4f, r.getBottom() - yb); if (i == 0) d.startNewSubPath (x, yd); else d.lineTo (x, yd);
          }
          g.setColour (colours::teal.withAlpha (0.45f)); g.fillPath (a); g.setColour (colours::teal); g.fillPath (b); g.setColour (colours::pink); g.strokePath (d, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved)); }
        for (auto& q : lines) { const float y = yOf (getControl (proc, q.id)); g.setColour (colours::ink); g.fillRect (r.getX(), y - 1.5f, r.getWidth(), 3.0f); g.setFont (font (13.0f, true)); g.drawText (q.name, r.withTrimmedLeft (12.0f).withY (y < r.getY() + 24.0f ? y + 2.0f : y - 19.0f).withHeight (17.0f), juce::Justification::left); }
        g.setColour (colours::ink); g.drawRoundedRectangle (r, 12.0f, 2.5f); g.setFont (font (13.0f, true)); const float now = story.now.load(); if (lines.empty()) g.drawText ("The line shows how much it is holding", r.reduced (12.0f, 8.0f), juce::Justification::bottomLeft); g.drawText (juce::String (now < -0.05f ? "Lifting " : "Holding ") + juce::String (std::abs (now), 1) + " dB", r.reduced (12.0f, 8.0f), juce::Justification::bottomRight);
        if (! curve) return;
        const auto c = square.reduced (1.5f); g.setColour (colours::paper); g.fillRoundedRectangle (c, 12.0f); juce::Path p; auto px = [&] (float db) { return juce::jmap (db, -60.0f, 0.0f, c.getX() + 6.0f, c.getRight() - 6.0f); }; auto py = [&] (float db) { return juce::jmap (juce::jlimit (-60.0f, 0.0f, db), -60.0f, 0.0f, c.getBottom() - 6.0f, c.getY() + 6.0f); };
        g.setColour (colours::mute.withAlpha (0.35f)); g.drawLine (px (-60), py (-60), px (0), py (0), 1.5f); for (int q = -60; q <= 0; ++q) { const float y = py (curve ((float) q)); if (q == -60) p.startNewSubPath (px ((float) q), y); else p.lineTo (px ((float) q), y); }
        g.setColour (colours::pink); g.strokePath (p, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved)); const auto last = (size_t) ((k + SqueezeStory::kSize - 1) % SqueezeStory::kSize); const float in = juce::jlimit (-60.0f, 0.0f, gainToDb (story.in[last].load() + 1.0e-5f));
        g.setColour (colours::yellow); const auto dot = juce::Rectangle<float> (16, 16).withCentre ({ px (in), py (curve (in)) }); g.fillEllipse (dot); g.setColour (colours::ink); g.drawEllipse (dot, 2.5f); g.drawRoundedRectangle (c, 12.0f, 2.5f);
    }
    void mouseDown (const juce::MouseEvent& e) override { held = nullptr; float best = 30.0f; for (auto& q : lines) if (const float d = std::abs (yOf (getControl (proc, q.id)) - (float) e.y); d < best) { best = d; held = &q; } }
    void mouseDrag (const juce::MouseEvent& e) override { if (held != nullptr) setControl (proc, held->id, juce::jmap (juce::jlimit (wave.getY(), wave.getBottom(), (float) e.y), wave.getBottom(), wave.getY(), -60.0f, 0.0f)); }
private:
    float yOf (float db) const { return juce::jmap (juce::jlimit (lowest(), 0.0f, db), lowest(), 0.0f, wave.getBottom(), wave.getY()); }
    float lowest() const { return lines.empty() ? -42.0f : -60.0f; }
    void timerCallback() override { if (! calm::on() || ++tick % 4 == 0) repaint(); }
    SqueezeStory& story; FxProcessor& proc; std::function<float (float)> curve; std::vector<Line> lines; const Line* held = nullptr; juce::Rectangle<float> wave; int tick = 0;
};

// A compressor with the picture above its controls. shape() gives the level that comes out, for the curve.
class Squeezer : public Engine
{
public:
    virtual float shape (float db, const std::vector<float>& values) const = 0;
    std::unique_ptr<juce::Component> createExtra (FxProcessor& p) override
    {
        auto values = std::make_shared<std::vector<float>> (p.info.params.size()); auto w = std::make_unique<SqueezeView> (story, p, [this, values] (float db) { return shape (db, *values); });
        w->before = [values, &p] { for (size_t k = 0; k < values->size(); ++k) (*values)[k] = getControl (p, p.info.params[k].id); }; return w;
    }
    SqueezeStory story;
protected:
    static float loudest (float a, float b) { return std::max (std::abs (a), std::abs (b)); }
    Fair fair;
};
// A soft bend like an old tube. drive 0 is clean. It leaves quiet sounds alone and is gentler on one side, which sounds warm.
inline float tube (float x, float drive) { if (drive < 0.002f) return x; const float d = 1.0f + drive * 3.0f, lean = 0.22f * drive; return lerp (x, (std::tanh (x * d + lean) - std::tanh (lean)) / d * (1.0f + 0.35f * drive), std::min (1.0f, drive * 6.0f)); }
} // namespace msg::fx
