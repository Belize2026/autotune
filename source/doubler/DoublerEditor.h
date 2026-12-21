#pragma once
#include "msg/Theme.h"
#include "doubler/DoublerProcessor.h"

namespace msg::doubler
{
// Drag this into your DAW to drop the recorded double on a track.
class DragTile : public juce::Component
{
public:
    void setFile (const juce::File& f) { file = f; repaint(); }
    void paint (juce::Graphics& g) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override { setMouseCursor (file.existsAsFile() ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor); }
private:
    juce::File file;
    bool dragging = false;
};

// Button that makes the double drift in a new way.
class TakeCard : public juce::Component
{
public:
    explicit TakeCard (DoublerProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    DoublerProcessor& proc;
    juce::TextButton button { "New take" };
};

class DoublerContent : public juce::Component, private juce::Timer
{
public:
    static constexpr int baseW = 1100, baseH = 740;
    explicit DoublerContent (DoublerProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    void timerCallback() override;
    juce::String statusText() const;

    DoublerProcessor& proc;
    TopBar top;
    juce::Slider bigKnob;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> bigAttachment;
    juce::OwnedArray<juce::Component> cells;
    juce::TextButton record { "Record" }, showFile { "Show file" };
    DragTile tile;
    int shownProgram = -1;
    Capture::State shownState = Capture::State::idle;
    juce::TooltipWindow tooltips { this, 600 };
};
} // namespace msg::doubler

class DoublerEditor : public msg::ScaledEditor<msg::doubler::DoublerContent>
{
public:
    explicit DoublerEditor (DoublerProcessor& p) : ScaledEditor (p, p) {}
};
