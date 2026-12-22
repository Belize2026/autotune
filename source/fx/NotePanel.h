#pragma once
#include "fx/Parts.h"
#include "msg/Theme.h"

namespace msg::fx
{
// Shows the notes a plugin heard, and lets you drag them out as MIDI.
class NotePanel : public juce::Component, private juce::Timer
{
public:
    // lanes: names for drum rows, with the MIDI note of each. Leave empty for normal notes.
    NotePanel (NoteLog& l, std::atomic<int>& tidy_, const juce::String& fileName, const juce::String& empty, std::vector<std::pair<juce::String, int>> lanes_ = {})
        : log (l), tidy (tidy_), help (empty), lanes (std::move (lanes_)),
          drag ("Drag MIDI", "Everything it heard, as notes.", [this, fileName] { if (log.size() == 0) return juce::File(); static const double t[] = { 0.0, 0.5, 0.25, 0.125 }; auto m = log.midi (t[tidy.load()], lanes.empty() ? 1 : 10); return writeMidiFile (m, dragFile (fileName + ".mid")); })
    {
        clear.setTooltip ("Forget these notes and start again."); clear.onClick = [this] { log.clear(); repaint(); };
        for (auto* n : { "As you did it", "Tidy to 1/8", "Tidy to 1/16", "Tidy to 1/32" }) grid.addItem (n, grid.getNumItems() + 1);
        grid.setTooltip ("Moves the notes onto the beat when you drag them out."); grid.setSelectedId (tidy.load() + 1, juce::dontSendNotification);
        grid.onChange = [this] { tidy = grid.getSelectedId() - 1; };
        for (auto* c : std::initializer_list<juce::Component*> { &clear, &grid, &drag }) addAndMakeVisible (c);
        startTimerHz (20);
    }
    void resized() override { auto r = getLocalBounds().withTrimmedRight (4); auto low = r.removeFromBottom (36); r.removeFromBottom (8); area = r; layRow (low, { &clear, &grid, &drag }, 10); }
    void paint (juce::Graphics& g) override
    {
        g.setColour (colours::soft); g.fillRoundedRectangle (area.toFloat(), 12.0f);
        const auto notes = log.all();
        auto r = area.toFloat().reduced (10.0f, 8.0f);
        if (notes.empty()) { g.setColour (colours::ink); g.setFont (font (18.0f, true)); g.drawFittedText (help, r.toNearestInt(), juce::Justification::centred, 3, 1.0f); }
        else
        {
            double first = notes.front().start, last = first + 1.0; int lo = 127, hi = 0;
            for (auto& n : notes) { first = std::min (first, n.start); last = std::max (last, n.start + n.length); lo = std::min (lo, n.pitch); hi = std::max (hi, n.pitch); }
            first = std::max (std::floor (first / 4.0) * 4.0, std::ceil (last / 4.0) * 4.0 - 32.0); last = std::max (first + 16.0, std::ceil (last / 4.0) * 4.0);
            const bool drums = ! lanes.empty(); if (drums) r.removeFromLeft (64.0f);
            while (hi - lo < 11) { ++hi; if (hi - lo < 11) --lo; }
            const float rows = drums ? (float) lanes.size() : (float) (hi - lo + 1), h = r.getHeight() / rows;
            auto x = [&] (double b) { return r.getX() + r.getWidth() * (float) ((b - first) / (last - first)); };
            for (double b = first; b < last + 0.01; b += 1.0) { g.setColour (colours::ink.withAlpha (std::fmod (b, 4.0) < 0.01 ? 0.35f : 0.1f)); g.fillRect (x (b), r.getY(), 1.5f, r.getHeight()); }
            if (drums) { g.setFont (font (14.0f, true)); g.setColour (colours::ink); for (size_t k = 0; k < lanes.size(); ++k) g.drawText (lanes[k].first, (int) r.getX() - 64, (int) (r.getY() + h * (float) k), 60, (int) h, juce::Justification::centredLeft); }
            for (auto& n : notes)
            {
                if (n.start + n.length < first) continue;
                float row = (float) (hi - n.pitch);
                if (drums) for (size_t k = 0; k < lanes.size(); ++k) if (lanes[k].second == n.pitch) row = (float) k;
                const float a = std::max (r.getX(), x (n.start)); const juce::Rectangle<float> b (a, r.getY() + row * h + 1.0f, std::max (5.0f, x (n.start + std::max (0.12, n.length)) - a), std::max (4.0f, h - 2.0f));
                g.setColour (colours::pink); g.fillRoundedRectangle (b, 3.0f); g.setColour (colours::ink); g.drawRoundedRectangle (b, 3.0f, 1.5f);
                if (! drums && h > 11.0f && b.getWidth() > 24.0f) { g.setFont (font (std::min (13.0f, h), true)); g.drawText (noteName (n.pitch), b.reduced (3.0f, 0.0f), juce::Justification::centredLeft); }
            }
        }
        g.setColour (colours::ink); g.drawRoundedRectangle (area.toFloat().reduced (1.0f), 12.0f, 2.5f);
    }
private:
    void timerCallback() override { const bool any = log.size() > 0; drag.setEnabled (any); drag.setAlpha (any ? 1.0f : 0.4f); if (grid.getSelectedId() != tidy.load() + 1) grid.setSelectedId (tidy.load() + 1, juce::dontSendNotification); repaint(); }
    NoteLog& log; std::atomic<int>& tidy; juce::String help; std::vector<std::pair<juce::String, int>> lanes;
    juce::TextButton clear { "Clear" }; juce::ComboBox grid; DragButton drag; juce::Rectangle<int> area;
};
} // namespace msg::fx
