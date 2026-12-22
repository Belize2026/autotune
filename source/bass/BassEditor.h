#pragma once
#include "bass/BassProcessor.h"
#include "msg/EqPanel.h"
#include "msg/Theme.h"

namespace msg::bass
{
// Tips for the EQ tab.
class TipCard : public juce::Component
{
public:
    void paint (juce::Graphics&) override;
};

// Shows whether the kick is coming in, and how far the bass is being turned down.
class KickCard : public juce::Component
{
public:
    explicit KickCard (BassProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
private:
    BassProcessor& proc;
};

class BassContent : public juce::Component, private juce::Timer
{
public:
    static constexpr int baseW = 1100, baseH = 740;
    explicit BassContent (BassProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void showPage (int index);
private:
    void timerCallback() override;

    BassProcessor& proc;
    TopBar top;
    Tabs tabs { { "Bass", "EQ", "Kick and pump" } };
    juce::Slider bigKnob;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> bigAttachment;

    juce::Component bassPage, eqPage, kickPage;
    eq::EqGraph eqGraph;
    eq::EqBandCard eqBand;
    TipCard tips;
    KickCard kickCard;
    juce::OwnedArray<juce::Component> bassCells, kickCells;
    int shownProgram = -1;
    float shownHz = 0.0f, shownShare = -40.0f;
    int holdNote = 0;
    juce::TooltipWindow tooltips { this, 600 };
};
} // namespace msg::bass

class BassEditor : public msg::ScaledEditor<msg::bass::BassContent>
{
public:
    explicit BassEditor (BassProcessor& p) : ScaledEditor (p, p) {}
};
