#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

// Shared look for MSG, MSG Doubler and the Master Enhancer: pink, teal and yellow cards with ink outlines.
namespace msg
{
// Not constant, because Calm View swaps them all. Only the screen uses them.
namespace colours
{
    inline juce::Colour pink   { 0xffff3d9a };
    inline juce::Colour teal   { 0xff45cdb9 };
    inline juce::Colour tealLt { 0xffa9ece1 };
    inline juce::Colour yellow { 0xfffff13b };
    inline juce::Colour ink    { 0xff1c0a19 };
    inline juce::Colour paper  { 0xffffffff };
    inline juce::Colour soft   { 0xffffe6f2 };
    inline juce::Colour mute   { 0xff5f4a59 };
}

// Calm View: softer colours, less movement and fewer controls. One switch for every MSG plugin on this computer.
namespace calm
{
    inline bool now = false;
    inline bool on() { return now; }
    inline juce::File file() { return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("AutismIdol").getChildFile ("calm view.txt"); }
    inline void apply (bool wanted)
    {
        now = wanted; struct Pair { juce::Colour& c; juce::uint32 loud, quiet; };
        const Pair all[] = { { colours::pink, 0xffff3d9a, 0xff8f78a3 }, { colours::teal, 0xff45cdb9, 0xff7fa8a1 }, { colours::tealLt, 0xffa9ece1, 0xffdde7e3 }, { colours::yellow, 0xfffff13b, 0xffeee5cf },
                             { colours::ink, 0xff1c0a19, 0xff35333e }, { colours::paper, 0xffffffff, 0xfff7f5f0 }, { colours::soft, 0xffffe6f2, 0xffe9e5ec }, { colours::mute, 0xff5f4a59, 0xff5b5964 } };
        for (auto& p : all) p.c = juce::Colour (wanted ? p.quiet : p.loud);
    }
    inline void load() { apply (file().loadFileAsString().trim() == "on"); }
    inline void save() { file().getParentDirectory().createDirectory(); file().replaceWithText (now ? "on" : "off"); }
    inline juce::Array<juce::Component*>& windows() { static juce::Array<juce::Component*> w; return w; }
}

inline juce::Font font (float size, bool bold = false)
{
    return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
}

inline void drawCard (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour fill = colours::paper)
{
    r = r.withTrimmedRight (4.0f).withTrimmedBottom (4.0f).reduced (1.5f);
    g.setColour (colours::ink);
    g.fillRoundedRectangle (r.translated (4.0f, 4.0f), 16.0f);
    g.setColour (fill);
    g.fillRoundedRectangle (r, 16.0f);
    g.setColour (colours::ink);
    g.drawRoundedRectangle (r, 16.0f, 2.5f);
}

//==============================================================================
class Look : public juce::LookAndFeel_V4
{
public:
    Look() { refresh(); }
    void refresh()
    {
        setColour (juce::ComboBox::backgroundColourId, colours::paper);
        setColour (juce::ComboBox::textColourId, colours::ink);
        setColour (juce::ComboBox::outlineColourId, colours::ink);
        setColour (juce::ComboBox::arrowColourId, colours::ink);
        setColour (juce::PopupMenu::backgroundColourId, colours::paper);
        setColour (juce::PopupMenu::textColourId, colours::ink);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, colours::yellow);
        setColour (juce::PopupMenu::highlightedTextColourId, colours::ink);
        setColour (juce::TextButton::buttonColourId, colours::paper);
        setColour (juce::TextButton::buttonOnColourId, colours::yellow);
        setColour (juce::TextButton::textColourOffId, colours::ink);
        setColour (juce::TextButton::textColourOnId, colours::ink);
        setColour (juce::TooltipWindow::backgroundColourId, colours::ink);
        setColour (juce::TooltipWindow::textColourId, colours::paper);
        setColour (juce::TooltipWindow::outlineColourId, colours::ink);
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider& s) override
    {
        const auto area = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (2.0f);
        const float size = std::min (area.getWidth(), area.getHeight());
        const auto c = area.getCentre();
        const float ringR = size * 0.47f, ringW = std::max (3.0f, size * 0.06f);
        const float angle = startAngle + pos * (endAngle - startAngle);
        const bool bipolar = s.getMinimum() < 0.0 && s.getMaximum() > 0.0;
        const float fromAngle = bipolar ? (startAngle + endAngle) * 0.5f : startAngle;

        juce::Path track;
        track.addCentredArc (c.x, c.y, ringR - ringW * 0.5f, ringR - ringW * 0.5f, 0.0f, startAngle, endAngle, true);
        g.setColour (colours::ink.withAlpha (0.18f));
        g.strokePath (track, juce::PathStrokeType (ringW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        juce::Path value;
        value.addCentredArc (c.x, c.y, ringR - ringW * 0.5f, ringR - ringW * 0.5f, 0.0f,
                             std::min (fromAngle, angle), std::max (fromAngle, angle), true);
        g.setColour (colours::pink);
        g.strokePath (value, juce::PathStrokeType (ringW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        const float bodyR = size * 0.34f, off = size * 0.035f;
        g.setColour (colours::ink);
        g.fillEllipse (c.x - bodyR + off, c.y - bodyR + off, bodyR * 2.0f, bodyR * 2.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colours::white, c.x - bodyR, c.y - bodyR,
                                                 juce::Colour (0xff9aa3ad), c.x + bodyR, c.y + bodyR, false));
        g.fillEllipse (c.x - bodyR, c.y - bodyR, bodyR * 2.0f, bodyR * 2.0f);
        g.setColour (colours::ink);
        g.drawEllipse (c.x - bodyR, c.y - bodyR, bodyR * 2.0f, bodyR * 2.0f, std::max (1.5f, size * 0.015f));

        const float pw = std::max (3.0f, bodyR * 0.2f);
        juce::Path pointer;
        pointer.addRoundedRectangle (-pw * 0.5f, -bodyR * 0.92f, pw, bodyR * 0.55f, pw * 0.5f);
        pointer.applyTransform (juce::AffineTransform::rotation (angle).translated (c.x, c.y));
        g.setColour (colours::pink);
        g.fillPath (pointer);
        g.setColour (colours::ink);
        g.strokePath (pointer, juce::PathStrokeType (std::max (1.2f, size * 0.012f)));
    }

    void drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox&) override
    {
        auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (1.5f);
        g.setColour (colours::paper);
        g.fillRoundedRectangle (r, 10.0f);
        g.setColour (colours::ink);
        g.drawRoundedRectangle (r, 10.0f, 2.5f);
        juce::Path arrow;
        const float ax = (float) w - 20.0f, ay = (float) h * 0.5f;
        arrow.addTriangle (ax - 6.0f, ay - 3.0f, ax + 6.0f, ay - 3.0f, ax, ay + 4.0f);
        g.fillPath (arrow);
    }

    void positionComboBoxText (juce::ComboBox& box, juce::Label& label) override
    {
        label.setBounds (8, 1, box.getWidth() - 34, box.getHeight() - 2);
        label.setFont (getComboBoxFont (box));
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down) override
    {
        auto r = b.getLocalBounds().toFloat().reduced (1.5f);
        const bool on = b.getToggleState();
        const float radius = std::min (r.getHeight() * 0.5f, 14.0f);
        g.setColour (on ? colours::yellow : down ? colours::yellow : over ? colours::soft : colours::paper);
        g.fillRoundedRectangle (r, radius);
        g.setColour (colours::ink);
        g.drawRoundedRectangle (r, radius, on ? 3.0f : 2.0f);
    }

    juce::Font getComboBoxFont (juce::ComboBox&) override { return font (16.0f, true); }
    juce::Font getTextButtonFont (juce::TextButton&, int h) override { return font (std::min (17.0f, h * 0.5f), true); }
    juce::Font getPopupMenuFont() override { return font (16.0f); }
};

//==============================================================================
// A card with a knob, its name, its value and a plain description.
class KnobCell : public juce::Component
{
public:
    KnobCell (juce::AudioProcessorValueTreeState& state, const juce::String& paramId,
              const juce::String& title, const juce::String& desc, double defaultValue)
        : name (title), description (desc)
    {
        knob.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        knob.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        knob.setTooltip (description);
        knob.onValueChange = [this] { repaint(); };
        addAndMakeVisible (knob);
        attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (state, paramId, knob);
        knob.setDoubleClickReturnValue (true, defaultValue);
    }

    void resized() override
    {
        const int k = juce::jlimit (46, 72, (int) (getHeight() * 0.38f));
        if (narrow()) knob.setBounds (10, 32, 50, 50); else knob.setBounds (12, 12, k, k);
        if (over != nullptr) over->setBounds (knob.getBounds().expanded (6));
    }
    // Something that sits on top of the knob and moves with it.
    void putOver (std::unique_ptr<juce::Component> c) { over = std::move (c); addAndMakeVisible (*over); resized(); }

    void paint (juce::Graphics& g) override
    {
        drawCard (g, getLocalBounds().toFloat());
        if (narrow()) { paintNarrow (g); return; }
        const int k = knob.getWidth();
        const int tx = 12 + k + 10, tw = getWidth() - tx - 12;
        // Shrink long names to fit beside the knob, or let them use two lines.
        auto widthAt = [] (const juce::String& text, float size)
        {
            return juce::GlyphArrangement::getStringWidth (font (size, true), text);
        };
        float ts = 18.0f;
        while (ts > 14.0f && widthAt (name, ts) > (float) tw) ts -= 0.5f;
        const bool twoLines = widthAt (name, ts) > (float) tw;
        const auto valueText = knob.getTextFromValue (knob.getValue());
        float vs = twoLines ? 19.0f : 23.0f;
        while (vs > 15.0f && widthAt (valueText, vs) > (float) tw) vs -= 0.5f;

        g.setColour (colours::ink);
        if (twoLines)
        {
            g.setFont (font (15.0f, true));
            g.drawFittedText (name, tx, 10, tw, 38, juce::Justification::topLeft, 2, 0.9f);
        }
        else
        {
            g.setFont (font (ts, true));
            g.drawText (name, tx, 14, tw, 22, juce::Justification::left);
        }
        g.setFont (font (vs, true));
        g.setColour (colours::pink.darker (0.4f));
        g.drawText (valueText, tx, twoLines ? 48 : 38, tw, 26, juce::Justification::left);
        g.setColour (colours::mute);
        g.setFont (font (descSize));
        const int dy = std::max (12 + k + 8, 72);
        g.drawFittedText (description, 14, dy, getWidth() - 28, getHeight() - dy - 8,
                          juce::Justification::topLeft, 7, 1.0f);
    }

    void setDescriptionSize (float s) { descSize = s; repaint(); }

private:
    // Not enough room for the name next to the knob, so it goes on top.
    bool narrow() const { return getWidth() < 150; }
    void paintNarrow (juce::Graphics& g)
    {
        const auto valueText = knob.getTextFromValue (knob.getValue()); const int w = getWidth(), tx = knob.getRight() + 6;
        g.setColour (colours::ink); g.setFont (font (16.0f, true)); g.drawFittedText (name, 12, 9, w - 20, 20, juce::Justification::left, 1, 0.8f);
        g.setColour (colours::pink.darker (0.4f)); g.setFont (font (19.0f, true)); g.drawFittedText (valueText, tx, knob.getY(), w - tx - 6, knob.getHeight(), juce::Justification::centredLeft, 1, 0.75f);
        g.setColour (colours::mute); g.setFont (font (14.0f)); const int dy = knob.getBottom() + 6; g.drawFittedText (description, 12, dy, w - 20, getHeight() - dy - 8, juce::Justification::topLeft, 6, 1.0f);
    }

    juce::String name, description;
    float descSize = 14.5f;
    juce::Slider knob;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    std::unique_ptr<juce::Component> over;
};

// A card with a drop-down list.
class ChoiceCell : public juce::Component
{
public:
    ChoiceCell (juce::AudioProcessorValueTreeState& state, const juce::String& paramId,
                const juce::String& title, const juce::String& desc)
        : name (title), description (desc)
    {
        if (auto* p = dynamic_cast<juce::AudioParameterChoice*> (state.getParameter (paramId)))
            box.addItemList (p->choices, 1);
        box.setTooltip (description);
        addAndMakeVisible (box);
        attachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (state, paramId, box);
    }

    juce::ComboBox& getBox() { return box; }

    void resized() override { box.setBounds (14, getHeight() < 130 ? 38 : 42, getWidth() - 34, getHeight() < 130 ? 32 : 36); }

    void paint (juce::Graphics& g) override
    {
        drawCard (g, getLocalBounds().toFloat());
        g.setColour (colours::ink);
        g.setFont (font (18.0f, true));
        g.drawText (name, 14, 12, getWidth() - 28, 24, juce::Justification::left);
        g.setColour (colours::mute);
        g.setFont (font (descSize));
        g.drawFittedText (description, 14, getHeight() < 130 ? 74 : 86, getWidth() - 28, getHeight() - (getHeight() < 130 ? 80 : 94), juce::Justification::topLeft, 7, 1.0f);
    }

    void setDescriptionSize (float s) { descSize = s; repaint(); }

private:
    juce::String name, description;
    float descSize = 14.5f;
    juce::ComboBox box;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> attachment;
};

// A card with an on/off button.
class ToggleCell : public juce::Component
{
public:
    ToggleCell (juce::AudioProcessorValueTreeState& state, const juce::String& paramId,
                const juce::String& title, const juce::String& desc,
                const juce::String& onText, const juce::String& offText)
        : name (title), description (desc), textOn (onText), textOff (offText)
    {
        button.setClickingTogglesState (true);
        button.setTooltip (description);
        button.onStateChange = [this] { button.setButtonText (button.getToggleState() ? textOn : textOff); };
        addAndMakeVisible (button);
        attachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (state, paramId, button);
        button.setButtonText (button.getToggleState() ? textOn : textOff);
    }

    void resized() override { button.setBounds (14, getHeight() < 130 ? 38 : 42, getWidth() - 34, getHeight() < 130 ? 32 : 36); }

    void paint (juce::Graphics& g) override
    {
        drawCard (g, getLocalBounds().toFloat());
        g.setColour (colours::ink);
        g.setFont (font (18.0f, true));
        g.drawText (name, 14, 12, getWidth() - 28, 24, juce::Justification::left);
        g.setColour (colours::mute);
        g.setFont (font (descSize));
        g.drawFittedText (description, 14, getHeight() < 130 ? 74 : 86, getWidth() - 28, getHeight() - (getHeight() < 130 ? 80 : 94), juce::Justification::topLeft, 7, 1.0f);
    }

    void setDescriptionSize (float s) { descSize = s; repaint(); }

private:
    juce::String name, description, textOn, textOff;
    float descSize = 14.5f;
    juce::TextButton button;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attachment;
};

//==============================================================================
// Top bar with the logo, the plugin name, and the preset picker.
class TopBar : public juce::Component
{
public:
    TopBar (juce::AudioProcessor& p, const juce::Image& logoImage, const juce::String& productName)
        : proc (p), logo (logoImage), product (productName)
    {
        for (int i = 0; i < proc.getNumPrograms(); ++i)
            presets.addItem (proc.getProgramName (i), i + 1);
        presets.onChange = [this] { choose (presets.getSelectedId() - 1); };
        presets.setTooltip ("Pick a starting sound. Then change anything you like.");
        prev.onClick = [this] { choose ((proc.getCurrentProgram() + proc.getNumPrograms() - 1) % proc.getNumPrograms()); };
        next.onClick = [this] { choose ((proc.getCurrentProgram() + 1) % proc.getNumPrograms()); };
        prev.setTooltip ("Previous preset");
        next.setTooltip ("Next preset");
        addAndMakeVisible (presets);
        addAndMakeVisible (prev);
        addAndMakeVisible (next);
        calmButton.setTooltip ("Calm View: softer colours, less movement and fewer controls. It works in every MSG plugin.");
        calmButton.onClick = [] { calm::apply (! calm::on()); calm::save(); for (auto* w : calm::windows()) { if (auto* look = dynamic_cast<Look*> (&w->getLookAndFeel())) look->refresh(); w->sendLookAndFeelChange(); w->repaint(); } };
        addAndMakeVisible (calmButton);
    }

    void refresh()
    {
        presets.setSelectedId (proc.getCurrentProgram() + 1, juce::dontSendNotification);
    }

    void resized() override
    {
        const int w = getWidth();
        next.setBounds (w - 20 - 44, 17, 44, 42);
        prev.setBounds (w - 20 - 44 - 8 - 44, 17, 44, 42);
        presets.setBounds (prev.getX() - 8 - 300, 17, 300, 42);
        calmButton.setBounds (presets.getX() - 8 - 84, 17, 84, 42);
    }

    void lookAndFeelChanged() override { calmButton.setToggleState (calm::on(), juce::dontSendNotification); }

    void paint (juce::Graphics& g) override
    {
        // Dark bar so both the teal and the pink in the logo stand out.
        g.fillAll (colours::ink);
        g.setColour (colours::pink);
        g.fillRect (0, getHeight() - 4, getWidth() / 2, 4);
        g.setColour (colours::teal);
        g.fillRect (getWidth() / 2, getHeight() - 4, getWidth() - getWidth() / 2, 4);
        float x = 18.0f;
        if (logo.isValid())
        {
            const float h = 58.0f, w = h * (float) logo.getWidth() / (float) logo.getHeight();
            g.setOpacity (calm::on() ? 0.55f : 1.0f);
            g.drawImage (logo, juce::Rectangle<float> (x, 8.0f, w, h), juce::RectanglePlacement::centred);
            x += w + 14.0f;
        }
        g.setColour (colours::paper);
        g.setFont (font (38.0f, true));
        g.drawFittedText (product, (int) x, 10, calmButton.getX() - 10 - (int) x, 52, juce::Justification::left, 1, 0.7f);
    }

    std::function<void()> onPresetChosen;
    std::function<void()> onLogo;               // your product key lives behind the logo
    void mouseUp (const juce::MouseEvent& e) override { if (onLogo && e.mouseWasClicked() && e.x < 160) onLogo(); }

private:
    void choose (int index)
    {
        if (index < 0 || index >= proc.getNumPrograms()) return;
        proc.setCurrentProgram (index);
        proc.updateHostDisplay (juce::AudioProcessor::ChangeDetails().withProgramChanged (true));
        refresh();
        if (onPresetChosen) onPresetChosen();
    }

    juce::AudioProcessor& proc;
    juce::Image logo;
    juce::String product;
    juce::ComboBox presets;
    juce::TextButton prev { "<" }, next { ">" }, calmButton { "Calm" };
};

//==============================================================================
// Row of section tabs.
class Tabs : public juce::Component
{
public:
    explicit Tabs (const juce::StringArray& names)
    {
        for (int i = 0; i < names.size(); ++i)
        {
            auto* b = buttons.add (new juce::TextButton (names[i]));
            b->setClickingTogglesState (true);
            b->setRadioGroupId (7001);
            b->onClick = [this, i] { if (onChange) onChange (i); };
            addAndMakeVisible (b);
        }
        buttons[0]->setToggleState (true, juce::dontSendNotification);
    }

    void select (int i) { buttons[i]->setToggleState (true, juce::sendNotification); }

    void resized() override
    {
        const int gap = 10, w = (getWidth() - gap * (buttons.size() - 1)) / buttons.size();
        for (int i = 0; i < buttons.size(); ++i)
            buttons[i]->setBounds (i * (w + gap), 0, w, getHeight());
    }

    std::function<void (int)> onChange;

private:
    juce::OwnedArray<juce::TextButton> buttons;
};

// Lays cards out in a grid.
inline void layoutGrid (juce::Array<juce::Component*> items, juce::Rectangle<int> area, int cols, int rows, int gap = 10)
{
    const int cw = (area.getWidth() - gap * (cols - 1)) / cols;
    const int ch = (area.getHeight() - gap * (rows - 1)) / rows;
    for (int i = 0; i < items.size(); ++i)
        items[i]->setBounds (area.getX() + (i % cols) * (cw + gap), area.getY() + (i / cols) * (ch + gap), cw, ch);
}

} // namespace msg

#include "msg/KeyPanel.h"

namespace msg
{
// Scales a fixed-size layout to whatever size the plugin window is.
template <typename ContentType>
class ScaledEditor : public juce::AudioProcessorEditor
{
public:
    template <typename... Args>
    ScaledEditor (juce::AudioProcessor& p, Args&&... args)
        : juce::AudioProcessorEditor (p), content (std::forward<Args> (args)...)
    {
        setLookAndFeel (&look);
        addAndMakeVisible (content);
        if (unlock::needsKey())
        {
            keyPanel = std::make_unique<KeyPanel>();
            addAndMakeVisible (*keyPanel);
            for (auto* c : content.getChildren()) if (auto* bar = dynamic_cast<TopBar*> (c)) bar->onLogo = [this] { keyPanel->show(); };
        }
        calm::windows().add (this);
        sendLookAndFeelChange();
        setResizable (true, true);
        setResizeLimits (content.baseW * 6 / 10, content.baseH * 6 / 10,
                         content.baseW * 3 / 2, content.baseH * 3 / 2);
        if (auto* c = getConstrainer())
            c->setFixedAspectRatio ((double) content.baseW / content.baseH);
        setSize (content.baseW * 9 / 10, content.baseH * 9 / 10);
    }
    ~ScaledEditor() override { calm::windows().removeFirstMatchingValue (this); setLookAndFeel (nullptr); }

    void resized() override
    {
        content.setTransform (juce::AffineTransform::scale ((float) getWidth() / (float) content.baseW));
        content.setBounds (0, 0, content.baseW, content.baseH);
        if (keyPanel != nullptr) { keyPanel->setTransform (content.getTransform()); keyPanel->setBounds (content.getBounds()); }
    }
    void paint (juce::Graphics& g) override { g.fillAll (colours::ink); }

    ContentType& getContent() { return content; }
    KeyPanel* getKeyPanel() { return keyPanel.get(); }      // only when this copy needs a key

private:
    struct Start { Start() { calm::load(); } } start;     // first, so everything is made in the right colours
    Look look;
    ContentType content;
    std::unique_ptr<KeyPanel> keyPanel;
};
} // namespace msg
