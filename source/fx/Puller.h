#pragma once
#include "fx/More.h"
#include "fx/Strings.h"

namespace msg::fx
{
inline juce::Colour stringColour (int k) { const juce::Colour c (strings::colourOf (k)); return calm::on() ? c.withMultipliedSaturation (0.45f) : c; }
inline std::vector<const char*> stringNames (bool withNone = false) { std::vector<const char*> n; if (withNone) n.push_back ("Nothing"); for (int k = 0; k < strings::kStrings; ++k) n.push_back (strings::nameOf (k)); return n; }
inline Param hereParam (int tab = 0) { return choice ("here", "Move this track too", "It can also move the sound of the track it is on.", { "No", "Volume", "Brightness", "Left and right" }, 0, tab); }

// The base of the plugins that pull strings. Your sound goes through unchanged, unless "Move this track too" is on.
class Puller : public Engine
{
public:
    static constexpr int kStory = 240;
    std::array<std::atomic<float>, kStory> story {}; std::atomic<int> storyAt { 0 }, colour { 0 };
    virtual bool taken() const = 0;
    void prepare (double) override { for (auto& q : low) q.reset(); was = -1; count = 0; for (auto& s : story) s = 0.0f; }
protected:
    // value goes from 0 to pull.
    void moveHere (float* l, float* r, int n, int mode, float value, float pull)
    {
        if (was < 0) was = value;
        if (mode > 0 && pull > 0.001f)
        {
            const float a = was, d = (value - was) / (float) n;
            if (mode == 1) for (int i = 0; i < n; ++i) { const float g = 1.0f - pull + a + d * (float) (i + 1); l[i] *= g; r[i] *= g; }
            else if (mode == 2) { const float hz = 18000.0f * std::exp2 (-7.0f * (pull - value)); for (auto& q : low) q.set (sr, hz, 0.9f); for (int i = 0; i < n; ++i) { l[i] = low[0].lowpass (l[i]); r[i] = low[1].lowpass (r[i]); } }
            else for (int i = 0; i < n; ++i) { const float p = (a + d * (float) (i + 1)) * 2.0f - pull, m = 0.5f * (l[i] + r[i]), q = std::abs (p); l[i] = lerp (l[i], m, q) * std::min (1.0f, 1.0f - p); r[i] = lerp (r[i], m, q) * std::min (1.0f, 1.0f + p); }
        }
        was = value;
        if ((count += n) >= (int) (sr * 0.018)) { count = 0; const int k = storyAt.load (std::memory_order_relaxed); story[(size_t) k].store (value, std::memory_order_relaxed); storyAt.store ((k + 1) % kStory, std::memory_order_release); }
    }
private:
    Filter low[2]; float was = -1; int count = 0;
};

// A picture of the string, and how to tie it to something.
class StringView : public juce::Component, private juce::Timer
{
public:
    explicit StringView (Puller& p) : engine (p) { startTimerHz (30); }
    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().withTrimmedRight (4.0f).reduced (1.5f); g.setColour (colours::soft); g.fillRoundedRectangle (r, 12.0f); const int c = engine.colour.load(); const auto in = r.reduced (14.0f, 12.0f).withTrimmedBottom (26.0f);
        const int k = engine.storyAt.load (std::memory_order_acquire); juce::Path p; float x = 0, y = 0; for (int i = 0; i < Puller::kStory; ++i) { x = in.getX() + (in.getWidth() - 12.0f) * (float) i / (float) (Puller::kStory - 1); y = in.getBottom() - in.getHeight() * juce::jlimit (0.0f, 1.0f, engine.story[(size_t) ((k + i) % Puller::kStory)].load()); if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y); }
        g.setColour (colours::ink); g.strokePath (p, juce::PathStrokeType (8.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded)); g.setColour (stringColour (c)); g.strokePath (p, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded)); g.fillEllipse (x - 9, y - 9, 18, 18); g.setColour (colours::ink); g.drawEllipse (x - 9, y - 9, 18, 18, 2.5f);
        g.drawRoundedRectangle (r, 12.0f, 2.5f); g.setFont (font (14.5f, true)); const juce::String name (strings::nameOf (c));
        g.drawText (engine.taken() ? "Another plugin already holds the " + name.toLowerCase() + " string. Pick a different colour." : "In another MSG plugin, click the little dot under a knob and pick " + name + ".", r.reduced (14.0f, 7.0f), juce::Justification::bottomLeft);
    }
private:
    void timerCallback() override { if (! calm::on() || ++tick % 4 == 0) repaint(); }
    Puller& engine; int tick = 0;
};
} // namespace msg::fx
