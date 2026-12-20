#include "vocal/VocalEditor.h"
#include "BinaryData.h"

using namespace msg;
using namespace msg::vocal;

static juce::Image loadLogo()
{
    return juce::ImageCache::getFromMemory (BinaryData::logo_png, BinaryData::logo_pngSize);
}

//==============================================================================
KeyCard::KeyCard (juce::AudioProcessorValueTreeState& state)
{
    auto* param = state.getParameter (kKeyId);
    for (int k = 0; k < 12; ++k)
    {
        auto* b = buttons.add (new juce::TextButton (kKeyNames[(size_t) k]));
        b->setClickingTogglesState (false);
        b->setTooltip (kKeyDesc);
        b->onClick = [this, k] { if (attachment) attachment->setValueAsCompleteGesture ((float) k); };
        addAndMakeVisible (b);
    }
    attachment = std::make_unique<juce::ParameterAttachment> (*param, [this] (float v)
    {
        const int sel = juce::roundToInt (v);
        for (int k = 0; k < buttons.size(); ++k)
            buttons[k]->setToggleState (k == sel, juce::dontSendNotification);
    });
    attachment->sendInitialUpdate();
}

void KeyCard::resized()
{
    const int x0 = 14, y0 = 40, gap = 6;
    const int bw = (getWidth() - 34 - gap * 5) / 6, bh = 34;
    for (int k = 0; k < 12; ++k)
        buttons[k]->setBounds (x0 + (k % 6) * (bw + gap), y0 + (k / 6) * (bh + gap), bw, bh);
}

void KeyCard::paint (juce::Graphics& g)
{
    drawCard (g, getLocalBounds().toFloat());
    g.setColour (colours::ink);
    g.setFont (font (18.0f, true));
    g.drawText ("Key", 14, 10, getWidth() - 28, 24, juce::Justification::left);
    g.setColour (colours::mute);
    g.setFont (font (14.5f));
    g.drawFittedText (kKeyDesc, 14, 120, getWidth() - 32, getHeight() - 128, juce::Justification::topLeft, 3, 1.0f);
}

//==============================================================================
HarmonyCard::HarmonyCard (juce::AudioProcessorValueTreeState& state, int index) : number (index + 1)
{
    for (int i = 0; i < (int) kHarmonyNames.size(); ++i)
        interval.addItem (kHarmonyNames[(size_t) i], i + 1);
    interval.setTooltip (kHarmonyDesc);
    addAndMakeVisible (interval);
    intervalAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (state, "harm" + juce::String (number), interval);

    level.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    level.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    level.setTooltip ("How loud this harmony voice is.");
    level.onValueChange = [this] { repaint(); };
    addAndMakeVisible (level);
    levelAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (state, "mix" + juce::String (number), level);
}

void HarmonyCard::resized()
{
    interval.setBounds (14, 40, getWidth() - 34, 34);
    level.setBounds (14, 84, 56, 56);
}

void HarmonyCard::paint (juce::Graphics& g)
{
    drawCard (g, getLocalBounds().toFloat());
    g.setColour (colours::ink);
    g.setFont (font (18.0f, true));
    g.drawText ("Harmony " + juce::String (number), 14, 10, getWidth() - 28, 24, juce::Justification::left);
    g.setFont (font (14.0f, true));
    g.drawText ("Level", 78, 90, 80, 18, juce::Justification::left);
    g.setColour (colours::pink.darker (0.4f));
    g.setFont (font (20.0f, true));
    g.drawText (juce::String (juce::roundToInt (level.getValue())), 78, 108, 80, 24, juce::Justification::left);
    g.setColour (colours::mute);
    g.setFont (font (14.5f));
    g.drawFittedText (kHarmonyDesc, 14, 148, getWidth() - 32, getHeight() - 156, juce::Justification::topLeft, 4, 1.0f);
}

//==============================================================================
VocalContent::VocalContent (VocalProcessor& p)
    : proc (p),
      top (p, loadLogo(), "MSG")
{
    addAndMakeVisible (top);
    top.onPresetChosen = [this] { repaint(); };

    addAndMakeVisible (tabs);
    tabs.onChange = [this] (int i) { showPage (i); };

    bigKnob.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    bigKnob.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    bigKnob.setTooltip (kAmount.description);
    bigKnob.onValueChange = [this] { repaint (0, 76, 330, 380); };
    addAndMakeVisible (bigKnob);
    bigAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, kAmount.id, bigKnob);
    bigKnob.setDoubleClickReturnValue (true, 100.0);

    auto& s = proc.apvts;
    autotuneCells.add (new ToggleCell (s, kTuneOnId, "Autotune", kTuneOnDesc, "ON", "OFF"));
    autotuneCells.add (new KeyCard (s));
    autotuneCells.add (new ChoiceCell (s, kScaleId, "Scale", kScaleDesc));
    autotuneCells.add (new KnobCell (s, kCronk.id, kCronk.name, kCronk.description, kCronk.defaultValue));
    autotuneCells.add (new KnobCell (s, kFormant.id, kFormant.name, kFormant.description, kFormant.defaultValue));
    for (int h = 0; h < kNumHarmonies; ++h) autotuneCells.add (new HarmonyCard (s, h));

    for (auto& k : kVocal) vocalCells.add (new KnobCell (s, k.id, k.name, k.description, k.defaultValue));

    fxCells.add (new KnobCell (s, kFx[kDoubles].id, kFx[kDoubles].name, kFx[kDoubles].description, kFx[kDoubles].defaultValue));
    fxCells.add (new KnobCell (s, kFx[kEcho].id, kFx[kEcho].name, kFx[kEcho].description, kFx[kEcho].defaultValue));
    fxCells.add (new ChoiceCell (s, kEchoTimeId, "Echo timing", kEchoTimeDesc));
    fxCells.add (new KnobCell (s, kFx[kSpace].id, kFx[kSpace].name, kFx[kSpace].description, kFx[kSpace].defaultValue));
    fxCells.add (new KnobCell (s, kFx[kSize].id, kFx[kSize].name, kFx[kSize].description, kFx[kSize].defaultValue));
    fxCells.add (new KnobCell (s, kOutput.id, kOutput.name, kOutput.description, kOutput.defaultValue));

    for (auto* c : autotuneCells) autotunePage.addAndMakeVisible (c);
    for (auto* c : vocalCells) vocalPage.addAndMakeVisible (c);
    for (auto* c : fxCells) fxPage.addAndMakeVisible (c);
    addChildComponent (autotunePage);
    addChildComponent (vocalPage);
    addChildComponent (fxPage);
    showPage (0);

    setSize (baseW, baseH);
    timerCallback();
    startTimerHz (30);
}

void VocalContent::showPage (int index)
{
    autotunePage.setVisible (index == 0);
    vocalPage.setVisible (index == 1);
    fxPage.setVisible (index == 2);
}

void VocalContent::timerCallback()
{
    const int prog = proc.getCurrentProgram();
    if (prog != shownProgram) { shownProgram = prog; top.refresh(); repaint(); }

    static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    const float det = proc.detectedHz.load (std::memory_order_relaxed);
    const float tgt = proc.targetHz.load (std::memory_order_relaxed);
    hasPitch = det > 0.0f && tgt > 0.0f;
    if (hasPitch)
    {
        const int midi = (int) std::lround (hardtune::Quantizer::frequencyToMidi (tgt));
        noteText = juce::String (names[((midi % 12) + 12) % 12]) + juce::String (midi / 12 - 1);
        const float c = std::min (100.0f, std::abs (1200.0f * std::log2 (tgt / det)));
        meterCents = c > meterCents ? c : meterCents * 0.92f;
    }
    else
    {
        meterCents *= 0.92f;
    }
    repaint (0, 470, 330, 270);
}

void VocalContent::resized()
{
    top.setBounds (0, 0, baseW, 76);
    bigKnob.setBounds (330 / 2 - 105, 92, 210, 210);
    tabs.setBounds (350, 92, baseW - 350 - 18, 46);

    const auto page = juce::Rectangle<int> (350, 152, baseW - 350 - 14, baseH - 152 - 12);
    for (auto* p : { &autotunePage, &vocalPage, &fxPage }) p->setBounds (page);
    const auto area = page.withZeroOrigin();

    // Autotune page: switch, key and scale on top; Cronk and Formant; four harmony voices.
    {
        const int gap = 10, w = area.getWidth();
        const int r1 = 172, r2 = 170;
        const int side = (w - 2 * gap) / 4;
        autotuneCells[0]->setBounds (0, 0, side, r1);
        autotuneCells[1]->setBounds (side + gap, 0, w - 2 * (side + gap), r1);
        autotuneCells[2]->setBounds (w - side, 0, side, r1);
        const int half = (w - gap) / 2;
        autotuneCells[3]->setBounds (0, r1 + gap, half, r2);
        autotuneCells[4]->setBounds (half + gap, r1 + gap, half, r2);
        juce::Array<juce::Component*> harm;
        for (int h = 0; h < kNumHarmonies; ++h) harm.add (autotuneCells[5 + h]);
        layoutGrid (harm, area.withTrimmedTop (r1 + r2 + 2 * gap), 4, 1, gap);
    }
    {
        juce::Array<juce::Component*> items;
        for (auto* c : vocalCells) items.add (c);
        layoutGrid (items, area, 4, 2);
    }
    {
        juce::Array<juce::Component*> items;
        for (auto* c : fxCells) items.add (c);
        layoutGrid (items, area, 3, 2);
    }
}

void VocalContent::paint (juce::Graphics& g)
{
    g.fillAll (colours::paper);

    // Left panel
    g.setColour (colours::tealLt);
    g.fillRect (0, 76, 330, baseH - 76);
    g.setColour (colours::ink);
    g.fillRect (328, 76, 3, baseH - 76);

    g.setFont (font (38.0f, true));
    g.drawText (juce::String (juce::roundToInt (bigKnob.getValue())), 0, 302, 330, 42, juce::Justification::centred);
    g.setFont (font (15.0f, true));
    g.drawText ("MSG amount", 0, 342, 330, 20, juce::Justification::centred);
    g.setFont (font (13.5f));
    g.drawFittedText (kAmount.description, 26, 362, 278, 36, juce::Justification::centredTop, 2, 1.0f);

    const auto& pr = kPresets[(size_t) juce::jlimit (0, (int) kPresets.size() - 1, proc.getCurrentProgram())];
    drawCard (g, { 16.0f, 404.0f, 300.0f, 118.0f });
    g.setColour (colours::ink);
    g.setFont (font (16.0f, true));
    g.drawText (pr.name, 30, 414, 270, 20, juce::Justification::left);
    g.setColour (colours::mute);
    g.setFont (font (13.5f));
    g.drawFittedText (pr.description, 30, 436, 270, 76, juce::Justification::topLeft, 5, 1.0f);

    // Pitch correction meter: green means in tune already, red means the autotune is pulling hard.
    drawCard (g, { 16.0f, 532.0f, 300.0f, 196.0f }, colours::yellow);
    g.setColour (colours::ink);
    g.setFont (font (15.0f, true));
    g.drawText ("Autotune note", 30, 542, 270, 20, juce::Justification::left);
    g.setFont (font (hasPitch ? 52.0f : 30.0f, true));
    g.drawText (hasPitch ? noteText : juce::String ("-"), 30, 562, 270, 64, juce::Justification::centred);

    auto track = juce::Rectangle<float> (30.0f, 642.0f, 270.0f, 26.0f);
    const juce::Colour green (0xff27c46f), amber (0xfff5b840), red (0xffe5484d);
    juce::ColourGradient grad (green, track.getX(), 0.0f, red, track.getRight(), 0.0f, false);
    grad.addColour (0.5, amber);
    g.setColour (colours::paper);
    g.fillRoundedRectangle (track, 13.0f);
    {
        juce::Graphics::ScopedSaveState save (g);
        juce::Path clip;
        clip.addRoundedRectangle (track, 13.0f);
        g.reduceClipRegion (clip);
        g.setGradientFill (grad);
        g.fillRect (track.withWidth (track.getWidth() * juce::jlimit (0.0f, 1.0f, meterCents / 100.0f)));
    }
    g.setColour (colours::ink);
    g.drawRoundedRectangle (track, 13.0f, 2.0f);
    g.setFont (font (13.0f, true));
    g.drawText ("In tune", 30, 672, 130, 18, juce::Justification::left);
    g.drawText ("Way off", 170, 672, 130, 18, juce::Justification::right);
    g.setFont (font (13.0f));
    g.drawText ("How hard the autotune is pulling", 30, 694, 270, 18, juce::Justification::left);
}
