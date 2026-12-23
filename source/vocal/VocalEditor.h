#pragma once
#include "msg/EqPanel.h"
#include "msg/Theme.h"
#include "vocal/KeyFinder.h"
#include "vocal/VocalProcessor.h"

namespace msg::vocal
{
// The 12 key buttons.
class KeyCard : public juce::Component
{
public:
    explicit KeyCard (juce::AudioProcessorValueTreeState&);
    void paint (juce::Graphics&) override;
    void resized() override;
    std::function<void()> onFind;
private:
    juce::OwnedArray<juce::TextButton> buttons;
    juce::TextButton find { "Find my key" };
    std::unique_ptr<juce::ParameterAttachment> attachment;
};

// One harmony voice: interval and level.
class HarmonyCard : public juce::Component
{
public:
    HarmonyCard (juce::AudioProcessorValueTreeState&, int index);
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    int number;
    juce::ComboBox interval;
    juce::Slider level;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> intervalAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> levelAttachment;
};

// The Glitch switch: hold the big button to glitch, or click Stay on.
class GlitchCard : public juce::Component, private juce::Timer
{
public:
    explicit GlitchCard (VocalProcessor&);
    ~GlitchCard() override;
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    struct HoldButton : public juce::TextButton
    {
        HoldButton() : juce::TextButton ("HOLD") {}
        std::function<void (bool)> onHold;
        void mouseDown (const juce::MouseEvent& e) override { juce::TextButton::mouseDown (e); if (onHold) onHold (true); }
        void mouseUp (const juce::MouseEvent& e) override   { juce::TextButton::mouseUp (e);   if (onHold) onHold (false); }
    };
    void timerCallback() override;

    VocalProcessor& proc;
    HoldButton hold;
    juce::TextButton stay { "Stay on" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> stayAttachment;
    bool lit = false;
};

class VocalContent : public juce::Component, private juce::Timer
{
public:
    static constexpr int baseW = 1100, baseH = 740;
    explicit VocalContent (VocalProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void showPage (int index);
    void showKeyFinder (bool);
    KeyFinder& getKeyFinder() { return keyFinder; }
private:
    void timerCallback() override;

    VocalProcessor& proc;
    TopBar top;
    Tabs tabs { { "Autotune", "EQ", "Vocal", "Effects", "More FX", "Glitch" } };
    juce::Slider bigKnob;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> bigAttachment;

    juce::Component autotunePage, eqPage, vocalPage, fxPage, moreFxPage, glitchPage;
    juce::OwnedArray<juce::Component> autotuneCells, eqCells, vocalCells, fxCells, moreFxCells, glitchCells;
    KeyFinder keyFinder;
    eq::EqGraph eqGraph;
    eq::EqBandCard eqBand;

    juce::String noteText { "-" };
    float meterCents = 0.0f;
    bool hasPitch = false;
    int shownProgram = -1;
    juce::TooltipWindow tooltips { this, 600 };
};
} // namespace msg::vocal

class VocalEditor : public msg::ScaledEditor<msg::vocal::VocalContent>
{
public:
    explicit VocalEditor (VocalProcessor& p) : ScaledEditor (p, p) {}
};
