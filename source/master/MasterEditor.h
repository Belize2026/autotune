#pragma once
#include "msg/Theme.h"
#include "master/MasterProcessor.h"

namespace msg::master
{
// Picture of the Auto EQ: the genre target, your song, and the EQ MSG is applying.
class EqGraph : public juce::Component
{
public:
    explicit EqGraph (MasterProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    MasterProcessor& proc;
    juce::TextButton relearn { "Learn again" };
};

class MasterContent : public juce::Component, private juce::Timer
{
public:
    static constexpr int baseW = 1100, baseH = 740;
    explicit MasterContent (MasterProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    void timerCallback() override;

    MasterProcessor& proc;
    TopBar top;
    juce::Slider bigKnob;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> bigAttachment;
    EqGraph graph;
    juce::OwnedArray<juce::Component> cells;
    juce::TextButton resetMeter { "Reset" };
    int shownProgram = -1;
    juce::TooltipWindow tooltips { this, 600 };
};
} // namespace msg::master

class MasterEditor : public msg::ScaledEditor<msg::master::MasterContent>
{
public:
    explicit MasterEditor (MasterProcessor& p) : ScaledEditor (p, p) {}
};
