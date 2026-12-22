#include "bass/BassEditor.h"
#include "BinaryData.h"

using namespace msg;
using namespace msg::bass;

void TipCard::paint (juce::Graphics& g)
{
    drawCard (g, getLocalBounds().toFloat(), colours::tealLt);
    g.setColour (colours::ink);
    g.setFont (font (16.0f, true));
    g.drawText ("Tips for bass", 16, 12, getWidth() - 32, 22, juce::Justification::left);
    g.setFont (font (14.0f));
    g.drawFittedText ("Sub lives around 30 to 60 Hz. Weight and warmth are around 80 to 120 Hz. Mud builds up around 200 to 350 Hz, so cut a little there. "
                      "Phones only play what is above about 200 Hz. If the kick and bass fight, cut the bass a little at the kick's main note.",
                      16, 42, getWidth() - 32, getHeight() - 50, juce::Justification::topLeft, 10, 1.0f);
}

void KickCard::paint (juce::Graphics& g)
{
    drawCard (g, getLocalBounds().toFloat(), colours::yellow);
    const bool hearing = proc.sidechainLevel.load (std::memory_order_relaxed) > 0.0005f;
    const float down = proc.duckDb.load (std::memory_order_relaxed);
    g.setColour (colours::ink);
    g.setFont (font (16.0f, true));
    g.drawText ("Two ways to make space for the kick", 16, 10, 330, 22, juce::Justification::left);
    g.setFont (font (13.5f));
    g.drawFittedText ("Kick duck listens to your real kick through the sidechain. Pump just follows the beat, so it needs no setup.",
                      16, 34, getWidth() / 2 - 30, 50, juce::Justification::topLeft, 3, 1.0f);

    const int x0 = getWidth() / 2 + 10;
    g.setColour (hearing ? juce::Colour (0xff27c46f) : colours::mute.withAlpha (0.4f));
    g.fillEllipse ((float) x0, 14.0f, 14.0f, 14.0f);
    g.setColour (colours::ink);
    g.drawEllipse ((float) x0, 14.0f, 14.0f, 14.0f, 2.0f);
    g.setFont (font (14.5f, true));
    g.drawText (hearing ? "Hearing the kick" : "No sidechain coming in", x0 + 22, 10, 300, 22, juce::Justification::left);
    auto bar = juce::Rectangle<float> ((float) x0, 40.0f, (float) (getWidth() - x0 - 20), 18.0f);
    g.setColour (colours::paper);
    g.fillRoundedRectangle (bar, 9.0f);
    g.setColour (colours::pink);
    if (down > 0.1f) g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * juce::jlimit (0.0f, 1.0f, down / 24.0f)), 9.0f);
    g.setColour (colours::ink);
    g.drawRoundedRectangle (bar, 9.0f, 2.0f);
    g.setFont (font (13.0f));
    g.drawText ("Kick duck: " + juce::String (down, 1) + " dB", x0, 62, (int) bar.getWidth(), 18, juce::Justification::left);
}

//==============================================================================
BassContent::BassContent (BassProcessor& p)
    : proc (p),
      top (p, juce::ImageCache::getFromMemory (BinaryData::logo_png, BinaryData::logo_pngSize), "Bass Enhancer"),
      eqGraph (p.apvts, p.spectrum, [&p] { return p.getSampleRateForUi(); }),
      eqBand (p.apvts),
      kickCard (p)
{
    addAndMakeVisible (top);
    top.onPresetChosen = [this] { repaint(); };
    addAndMakeVisible (tabs);
    tabs.onChange = [this] (int i) { showPage (i); };

    bigKnob.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    bigKnob.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    bigKnob.setTooltip (kAmount.description);
    bigKnob.onValueChange = [this] { repaint (0, 76, 330, 300); };
    addAndMakeVisible (bigKnob);
    bigAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, kAmount.id, bigKnob);
    bigKnob.setDoubleClickReturnValue (true, 100.0);

    auto& s = proc.apvts;
    auto knob = [&s] (const KnobInfo& k) { return new KnobCell (s, k.id, k.name, k.description, k.defaultValue); };
    for (auto& k : kKnobs) bassCells.add (knob (k));

    kickCells.add (knob (kDuck));
    kickCells.add (new ChoiceCell (s, kDuckWhereId, "Duck where", kDuckWhereDesc));
    kickCells.add (knob (kDuckSpeed));
    kickCells.add (new ToggleCell (s, kPhoneCheckId, "Phone check", kPhoneCheckDesc, "Phone sound", "Off"));
    kickCells.add (knob (kPump));
    kickCells.add (new ChoiceCell (s, kPumpRateId, "Pump rate", kPumpRateDesc));
    kickCells.add (knob (kPumpLength));
    kickCells.add (knob (kOutput));

    for (auto* arr : { &bassCells, &kickCells })
        for (auto* c : *arr)
        {
            if (auto* k = dynamic_cast<KnobCell*> (c)) k->setDescriptionSize (13.5f);
            if (auto* k = dynamic_cast<ChoiceCell*> (c)) k->setDescriptionSize (13.5f);
            if (auto* k = dynamic_cast<ToggleCell*> (c)) k->setDescriptionSize (13.5f);
        }

    eqGraph.onSelect = [this] (int b) { eqBand.select (b); };
    eqBand.onSelect = [this] (int b) { eqGraph.select (b); };

    for (auto* c : bassCells) bassPage.addAndMakeVisible (c);
    eqPage.addAndMakeVisible (eqGraph);
    eqPage.addAndMakeVisible (eqBand);
    eqPage.addAndMakeVisible (tips);
    kickPage.addAndMakeVisible (kickCard);
    for (auto* c : kickCells) kickPage.addAndMakeVisible (c);
    for (auto* pg : { &bassPage, &eqPage, &kickPage }) addChildComponent (pg);
    showPage (0);

    setSize (baseW, baseH);
    timerCallback();
    startTimerHz (15);
}

void BassContent::showPage (int index)
{
    int i = 0;
    for (auto* pg : { &bassPage, &eqPage, &kickPage }) pg->setVisible (index == i++);
}

void BassContent::timerCallback()
{
    const int prog = proc.getCurrentProgram();
    if (prog != shownProgram) { shownProgram = prog; top.refresh(); repaint(); }

    // Hold the last note for about a second so it is easy to read.
    const float hz = proc.noteHz.load (std::memory_order_relaxed);
    if (hz > 0.0f) { shownHz = hz; holdNote = 15; }
    else if (holdNote > 0 && --holdNote == 0) shownHz = 0.0f;
    shownShare = juce::jlimit (-40.0f, 0.0f, proc.phoneShareDb.load (std::memory_order_relaxed));

    if (kickPage.isVisible()) kickCard.repaint();
    repaint (0, 400, 330, 340);
}

void BassContent::resized()
{
    top.setBounds (0, 0, baseW, 76);
    bigKnob.setBounds (330 / 2 - 90, 90, 180, 180);
    tabs.setBounds (350, 92, baseW - 350 - 18, 46);

    const auto page = juce::Rectangle<int> (350, 152, baseW - 350 - 14, baseH - 152 - 12);
    for (auto* p : { &bassPage, &eqPage, &kickPage }) p->setBounds (page);
    const auto area = page.withZeroOrigin();
    const int gap = 10;
    auto grid = [gap] (juce::OwnedArray<juce::Component>& cells, juce::Rectangle<int> r, int cols, int rows)
    {
        juce::Array<juce::Component*> items;
        for (auto* c : cells) items.add (c);
        layoutGrid (items, r, cols, rows, gap);
    };
    grid (bassCells, area, 4, 3);
    {
        const int graphH = 326;
        eqGraph.setBounds (0, 0, area.getWidth(), graphH);
        const auto bottom = area.withTrimmedTop (graphH + gap);
        const int cw = (bottom.getWidth() - 3 * gap) / 4;
        eqBand.setBounds (0, bottom.getY(), cw * 2 + gap, bottom.getHeight());
        tips.setBounds (cw * 2 + 2 * gap, bottom.getY(), bottom.getWidth() - (cw * 2 + 2 * gap), bottom.getHeight());
    }
    const int cardH = 92;
    kickCard.setBounds (0, 0, area.getWidth(), cardH);
    grid (kickCells, area.withTrimmedTop (cardH + gap), 4, 2);
}

void BassContent::paint (juce::Graphics& g)
{
    g.fillAll (colours::paper);
    g.setColour (colours::tealLt);
    g.fillRect (0, 76, 330, baseH - 76);
    g.setColour (colours::ink);
    g.fillRect (328, 76, 3, baseH - 76);

    g.setFont (font (34.0f, true));
    g.drawText (juce::String (juce::roundToInt (bigKnob.getValue())), 0, 268, 330, 38, juce::Justification::centred);
    g.setFont (font (15.0f, true));
    g.drawText ("MSG amount", 0, 304, 330, 20, juce::Justification::centred);

    const auto& pr = kPresets[(size_t) juce::jlimit (0, (int) kPresets.size() - 1, proc.getCurrentProgram())];
    drawCard (g, { 16.0f, 334.0f, 300.0f, 90.0f });
    g.setColour (colours::ink);
    g.setFont (font (16.0f, true));
    g.drawText (pr.name, 30, 343, 270, 20, juce::Justification::left);
    g.setColour (colours::mute);
    g.setFont (font (13.5f));
    g.drawFittedText (pr.description, 30, 365, 270, 52, juce::Justification::topLeft, 3, 1.0f);

    // The note being played, and whether it is in tune.
    drawCard (g, { 16.0f, 434.0f, 300.0f, 156.0f }, colours::yellow);
    g.setColour (colours::ink);
    g.setFont (font (15.0f, true));
    g.drawText ("Your bass is playing", 30, 443, 270, 20, juce::Justification::left);
    juce::String note ("-"), hint ("Play your song to see the note.");
    if (shownHz > 0.0f)
    {
        static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        const float midi = 69.0f + 12.0f * std::log2 (shownHz / 440.0f);
        const int nearest = juce::roundToInt (midi);
        const int off = juce::roundToInt ((midi - (float) nearest) * 100.0f);
        note = juce::String (names[((nearest % 12) + 12) % 12]) + juce::String (nearest / 12 - 1);
        hint = std::abs (off) <= 10 ? juce::String ("In tune.")
                                    : juce::String (std::abs (off)) + (off > 0 ? " cents too high. Tune your 808 down a bit."
                                                                               : " cents too low. Tune your 808 up a bit.");
    }
    g.setFont (font (46.0f, true));
    g.drawText (note, 30, 466, 270, 56, juce::Justification::centred);
    g.setFont (font (13.5f, true));
    g.drawFittedText (hint, 30, 526, 270, 22, juce::Justification::centred, 1, 0.85f);
    g.setFont (font (13.0f));
    g.drawText ("Check that this note is in your song's key.", 30, 554, 270, 18, juce::Justification::centred);

    // How well a phone can play it.
    drawCard (g, { 16.0f, 600.0f, 300.0f, 128.0f });
    g.setColour (colours::ink);
    g.setFont (font (15.0f, true));
    g.drawText ("Can a phone play it?", 30, 609, 270, 20, juce::Justification::left);
    auto bar = juce::Rectangle<float> (30.0f, 636.0f, 270.0f, 22.0f);
    const float fill = (shownShare + 40.0f) / 40.0f;
    g.setColour (colours::soft);
    g.fillRoundedRectangle (bar, 11.0f);
    g.setColour (colours::teal);
    if (fill > 0.02f) g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * fill), 11.0f);
    g.setColour (colours::ink);
    g.drawRoundedRectangle (bar, 11.0f, 2.0f);
    g.setFont (font (13.5f));
    const juce::String verdict = shownShare <= -39.5f ? "Play your song to check."
                               : shownShare < -22.0f ? "Hardly. Turn up Phone bass or Growl."
                               : shownShare < kPhoneOkDb ? "A little. More Phone bass would help."
                                                     : "Yes, this should come through on small speakers.";
    g.drawFittedText (verdict, 30, 664, 270, 40, juce::Justification::topLeft, 2, 1.0f);
}
