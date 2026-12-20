#pragma once
#include "msg/Theme.h"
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
private:
    juce::OwnedArray<juce::TextButton> buttons;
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

class VocalContent : public juce::Component, private juce::Timer
{
public:
    static constexpr int baseW = 1100, baseH = 740;
    explicit VocalContent (VocalProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void showPage (int index);
private:
    void timerCallback() override;

    VocalProcessor& proc;
    TopBar top;
    Tabs tabs { { "Autotune", "Vocal", "Effects" } };
    juce::Slider bigKnob;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> bigAttachment;

    juce::Component autotunePage, vocalPage, fxPage;
    juce::OwnedArray<juce::Component> autotuneCells, vocalCells, fxCells;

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
