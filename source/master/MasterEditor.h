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

// The Link tab: which copies are linked, how loud each one is, and "Balance my stems".
class LinkView : public juce::Component
{
public:
    explicit LinkView (MasterProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    MasterProcessor& proc;
    juce::TextButton balance { "Balance my stems" };
    juce::String status;
};

// Quick setup: "What genre is your song?" then "What am I on?", then the magic.
class SetupPanel : public juce::Component
{
public:
    explicit SetupPanel (MasterProcessor&);
    void open();                       // shows it, with the current answers picked
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override {} // clicks do not fall through to the plugin
    std::function<void()> onDone;
private:
    void update();
    MasterProcessor& proc;
    juce::OwnedArray<juce::TextButton> genreButtons, trackButtons;
    juce::TextButton go { "Do the magic" }, skip { "Skip" };
    int genre = -1, track = -1;
    juce::Rectangle<int> card;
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
    Tabs tabs { { "Auto EQ", "EQ", "Stem tools", "Finish", "Link" } };
    juce::TextButton setupButton { "Quick setup" };
    juce::Slider bigKnob;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> bigAttachment;

    juce::Component autoPage, eqPage, stemPage, finishPage, linkPage;
    LinkView linkView;
    SetupPanel setup;
    AutoEqView autoView;
    eq::EqGraph eqGraph;
    eq::EqBandCard eqBand;
    EqTipCard eqTips;
    SidechainCard scCard;
    juce::OwnedArray<juce::Component> autoCells, stemCells, finishCells, linkCells;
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
