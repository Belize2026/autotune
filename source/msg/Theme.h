#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

// Shared look for MSG, MSG Doubler and the Master Enhancer: pink, teal and yellow cards with ink outlines.
namespace msg
{
namespace colours
{
    const juce::Colour pink   { 0xffff3d9a };
    const juce::Colour teal   { 0xff45cdb9 };
    const juce::Colour tealLt { 0xffa9ece1 };
    const juce::Colour yellow { 0xfffff13b };
    const juce::Colour ink    { 0xff1c0a19 };
    const juce::Colour paper  { 0xffffffff };
    const juce::Colour soft   { 0xffffe6f2 };
    const juce::Colour mute   { 0xff5f4a59 };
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
    Look()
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
        knob.setBounds (12, 12, k, k);
    }

    void paint (juce::Graphics& g) override
    {
        drawCard (g, getLocalBounds().toFloat());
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
                          juce::Justification::topLeft, 6, 1.0f);
    }

    void setDescriptionSize (float s) { descSize = s; repaint(); }

private:
    juce::String name, description;
    float descSize = 14.5f;
    juce::Slider knob;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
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

    void resized() override { box.setBounds (14, 42, getWidth() - 34, 36); }

    void paint (juce::Graphics& g) override
    {
        drawCard (g, getLocalBounds().toFloat());
        g.setColour (colours::ink);
        g.setFont (font (18.0f, true));
        g.drawText (name, 14, 12, getWidth() - 28, 24, juce::Justification::left);
        g.setColour (colours::mute);
        g.setFont (font (descSize));
        g.drawFittedText (description, 14, 86, getWidth() - 28, getHeight() - 94, juce::Justification::topLeft, 6, 1.0f);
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

    void resized() override { button.setBounds (14, 42, getWidth() - 34, 36); }

    void paint (juce::Graphics& g) override
    {
        drawCard (g, getLocalBounds().toFloat());
        g.setColour (colours::ink);
        g.setFont (font (18.0f, true));
        g.drawText (name, 14, 12, getWidth() - 28, 24, juce::Justification::left);
        g.setColour (colours::mute);
        g.setFont (font (descSize));
        g.drawFittedText (description, 14, 86, getWidth() - 28, getHeight() - 94, juce::Justification::topLeft, 6, 1.0f);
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
        presets.setBounds (prev.getX() - 8 - 330, 17, 330, 42);
    }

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
            g.drawImage (logo, juce::Rectangle<float> (x, 8.0f, w, h), juce::RectanglePlacement::centred);
            x += w + 14.0f;
        }
        g.setColour (colours::paper);
        g.setFont (font (38.0f, true));
        g.drawText (product, (int) x, 10, 420, 52, juce::Justification::left);
    }

    std::function<void()> onPresetChosen;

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
    juce::TextButton prev { "<" }, next { ">" };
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
        setResizable (true, true);
        setResizeLimits (ContentType::baseW * 6 / 10, ContentType::baseH * 6 / 10,
                         ContentType::baseW * 3 / 2, ContentType::baseH * 3 / 2);
        if (auto* c = getConstrainer())
            c->setFixedAspectRatio ((double) ContentType::baseW / ContentType::baseH);
        setSize (ContentType::baseW * 9 / 10, ContentType::baseH * 9 / 10);
    }
    ~ScaledEditor() override { setLookAndFeel (nullptr); }

    void resized() override
    {
        content.setTransform (juce::AffineTransform::scale ((float) getWidth() / (float) ContentType::baseW));
        content.setBounds (0, 0, ContentType::baseW, ContentType::baseH);
    }
    void paint (juce::Graphics& g) override { g.fillAll (colours::ink); }

    ContentType& getContent() { return content; }

private:
    Look look;
    ContentType content;
};
} // namespace msg
