#pragma once
#include "msg/EqPanel.h"
#include "msg/Theme.h"
#include "master/MasterProcessor.h"

namespace msg::master
{
// Picture of the Auto EQ: the target, your track, and the EQ being applied.
class AutoEqView : public juce::Component
{
public:
    explicit AutoEqView (MasterProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    MasterProcessor& proc;
    juce::TextButton relearn { "Learn again" };
};

// Shows the track type tip, whether the sidechain is coming in, and how much room is being made.
class SidechainCard : public juce::Component
{
public:
    explicit SidechainCard (MasterProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
private:
    MasterProcessor& proc;
};

// Simple tips for the EQ tab, changing with the track type.
class EqTipCard : public juce::Component
{
public:
    explicit EqTipCard (MasterProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
private:
    MasterProcessor& proc;
};

class MasterContent : public juce::Component, private juce::Timer
{
public:
    static constexpr int baseW = 1100, baseH = 740;
    explicit MasterContent (MasterProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void showPage (int index);
private:
    void timerCallback() override;

    MasterProcessor& proc;
    TopBar top;
    Tabs tabs { { "Auto EQ", "EQ", "Stem tools", "Finish" } };
    juce::Slider bigKnob;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> bigAttachment;

    juce::Component autoPage, eqPage, stemPage, finishPage;
    AutoEqView autoView;
    eq::EqGraph eqGraph;
    eq::EqBandCard eqBand;
    EqTipCard eqTips;
    SidechainCard scCard;
    juce::OwnedArray<juce::Component> autoCells, stemCells, finishCells;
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
