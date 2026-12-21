#include "doubler/DoublerEditor.h"
#include "BinaryData.h"

using namespace msg;
using namespace msg::doubler;

//==============================================================================
void DragTile::paint (juce::Graphics& g)
{
    const bool ready = file.existsAsFile();
    auto r = getLocalBounds().toFloat().reduced (1.5f);
    g.setColour (ready ? colours::pink : colours::paper.withAlpha (0.6f));
    g.fillRoundedRectangle (r, 12.0f);
    g.setColour (colours::ink);
    if (ready) g.drawRoundedRectangle (r, 12.0f, 2.5f);
    else
    {
        juce::Path p, d;
        p.addRoundedRectangle (r, 12.0f);
        const float dash[] = { 6.0f, 4.0f };
        juce::PathStrokeType (2.0f).createDashedStroke (d, p, dash, 2);
        g.fillPath (d);
    }
    g.setFont (font (ready ? 14.5f : 13.0f, ready));
    g.drawFittedText (ready ? "Drag me into your DAW\n" + file.getFileName() : juce::String ("Your double will appear here"),
                      getLocalBounds().reduced (10, 4), juce::Justification::centred, 2, 1.0f);
}

void DragTile::mouseDrag (const juce::MouseEvent&)
{
    if (dragging || ! file.existsAsFile()) return;
    dragging = true;
    if (! juce::DragAndDropContainer::performExternalDragDropOfFiles ({ file.getFullPathName() }, false, this,
                                                                     [this] { dragging = false; }))
        dragging = false;
}

//==============================================================================
TakeCard::TakeCard (DoublerProcessor& p) : proc (p)
{
    button.setTooltip ("Makes the double drift in a new way, like singing it again.");
    button.onClick = [this] { proc.newTake(); repaint(); };
    addAndMakeVisible (button);
}

void TakeCard::resized() { button.setBounds (14, 42, getWidth() - 34, 36); }

void TakeCard::paint (juce::Graphics& g)
{
    drawCard (g, getLocalBounds().toFloat());
    g.setColour (colours::ink);
    g.setFont (font (18.0f, true));
    g.drawText ("Take", 14, 12, 100, 24, juce::Justification::left);
    g.setColour (colours::pink.darker (0.4f));
    g.drawText (juce::String (proc.getTakeNumber()), 14, 12, getWidth() - 34, 24, juce::Justification::right);
    g.setColour (colours::mute);
    g.setFont (font (13.5f));
    g.drawFittedText ("Makes the double drift in a new way, like singing it again.", 14, 86, getWidth() - 28, getHeight() - 94,
                      juce::Justification::topLeft, 4, 1.0f);
}

//==============================================================================
DoublerContent::DoublerContent (DoublerProcessor& p)
    : proc (p),
      top (p, juce::ImageCache::getFromMemory (BinaryData::logo_png, BinaryData::logo_pngSize), "MSG Doubler")
{
    addAndMakeVisible (top);
    top.onPresetChosen = [this] { repaint(); };

    bigKnob.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    bigKnob.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    bigKnob.setTooltip (kLevel.description);
    bigKnob.onValueChange = [this] { repaint (0, 76, 330, 330); };
    addAndMakeVisible (bigKnob);
    bigAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, kLevel.id, bigKnob);
    bigKnob.setDoubleClickReturnValue (true, 0.0);

    auto& s = proc.apvts;
    auto knob = [&s] (int i) { return new KnobCell (s, kKnobs[(size_t) i].id, kKnobs[(size_t) i].name, kKnobs[(size_t) i].description, kKnobs[(size_t) i].defaultValue); };
    cells.add (new ChoiceCell (s, kVoicesId, "Voices", kVoicesDesc));
    cells.add (knob (kTight));
    cells.add (knob (kPitch));
    cells.add (knob (kWidth));
    cells.add (knob (kPan));
    cells.add (new ChoiceCell (s, kOctaveId, "Octave", kOctaveDesc));
    cells.add (knob (kOctLevel));
    cells.add (knob (kWhisper));
    cells.add (knob (kTone));
    cells.add (knob (kLowCut));
    cells.add (new ChoiceCell (s, kListenId, "Listen", kListenDesc));
    cells.add (new TakeCard (proc));
    for (auto* c : cells)
    {
        addAndMakeVisible (c);
        if (auto* k = dynamic_cast<KnobCell*> (c)) k->setDescriptionSize (13.5f);
        if (auto* k = dynamic_cast<ChoiceCell*> (c)) k->setDescriptionSize (13.5f);
    }

    record.setClickingTogglesState (false);
    record.setTooltip ("Press Record, then play your song. When you stop, your double is saved as a WAV file.");
    record.onClick = [this]
    {
        const auto st = proc.capture.getState();
        if (st == Capture::State::waiting || st == Capture::State::recording) proc.capture.stop();
        else proc.capture.start (proc.getSampleRateForUi(), proc.getLatencySamples());
        timerCallback();
    };
    addAndMakeVisible (record);
    showFile.setTooltip ("Opens the folder with your recorded doubles.");
    showFile.onClick = [this]
    {
        const auto f = proc.capture.getResult();
        if (f.existsAsFile()) f.revealToUser();
        else { Capture::folder().createDirectory(); Capture::folder().revealToUser(); }
    };
    addAndMakeVisible (showFile);
    addAndMakeVisible (tile);

    setSize (baseW, baseH);
    timerCallback();
    startTimerHz (10);
}

juce::String DoublerContent::statusText() const
{
    switch (proc.capture.getState())
    {
        case Capture::State::idle:      return "Press Record, then play your song from the start.";
        case Capture::State::waiting:   return "Ready. Press play in your DAW.";
        case Capture::State::recording: return "Recording " + juce::String (proc.capture.secondsRecorded(), 1) + " s. Stop the song when you are done.";
        case Capture::State::finishing: return "Saving your double...";
        case Capture::State::ready:     return "Done! Drop it at the very start of a new track (bar 1) and it lines up.";
        case Capture::State::failed:    return "Something went wrong saving the file. Try again.";
    }
    return {};
}

void DoublerContent::timerCallback()
{
    const int prog = proc.getCurrentProgram();
    if (prog != shownProgram) { shownProgram = prog; top.refresh(); repaint(); }

    const auto st = proc.capture.getState();
    const bool busy = st == Capture::State::waiting || st == Capture::State::recording;
    record.setButtonText (busy ? "Stop" : "Record");
    record.setToggleState (busy, juce::dontSendNotification);
    if (st != shownState || st == Capture::State::recording)
    {
        shownState = st;
        tile.setFile (st == Capture::State::ready ? proc.capture.getResult() : juce::File());
        repaint (0, 520, 330, 220);
    }
}

void DoublerContent::resized()
{
    top.setBounds (0, 0, baseW, 76);
    bigKnob.setBounds (330 / 2 - 95, 90, 190, 190);
    record.setBounds (30, 566, 130, 36);
    showFile.setBounds (172, 566, 128, 36);
    tile.setBounds (30, 652, 270, 62);

    const auto area = juce::Rectangle<int> (350, 204, baseW - 350 - 14, baseH - 204 - 12);
    juce::Array<juce::Component*> items;
    for (auto* c : cells) items.add (c);
    layoutGrid (items, area, 4, 3);
}

void DoublerContent::paint (juce::Graphics& g)
{
    g.fillAll (colours::paper);
    g.setColour (colours::tealLt);
    g.fillRect (0, 76, 330, baseH - 76);
    g.setColour (colours::ink);
    g.fillRect (328, 76, 3, baseH - 76);

    g.setFont (font (32.0f, true));
    g.drawText (bigKnob.getTextFromValue (bigKnob.getValue()), 0, 280, 330, 38, juce::Justification::centred);
    g.setFont (font (15.0f, true));
    g.drawText ("Double level", 0, 316, 330, 20, juce::Justification::centred);

    const auto& pr = kPresets[(size_t) juce::jlimit (0, (int) kPresets.size() - 1, proc.getCurrentProgram())];
    drawCard (g, { 16.0f, 346.0f, 300.0f, 166.0f });
    g.setColour (colours::ink);
    g.setFont (font (16.0f, true));
    g.drawText (pr.name, 30, 356, 270, 20, juce::Justification::left);
    g.setColour (colours::mute);
    g.setFont (font (13.5f));
    g.drawFittedText (pr.description, 30, 378, 270, 120, juce::Justification::topLeft, 6, 1.0f);

    drawCard (g, { 16.0f, 522.0f, 300.0f, 206.0f }, colours::yellow);
    g.setColour (colours::ink);
    g.setFont (font (16.0f, true));
    g.drawText ("Record the double", 30, 532, 270, 22, juce::Justification::left);
    g.setFont (font (13.0f));
    g.drawFittedText (statusText(), 30, 608, 270, 40, juce::Justification::topLeft, 2, 1.0f);

    // How to use
    drawCard (g, { 350.0f, 90.0f, (float) (baseW - 350 - 14), 106.0f });
    g.setColour (colours::ink);
    g.setFont (font (17.0f, true));
    g.drawText ("How to use", 366, 102, 400, 22, juce::Justification::left);
    g.setColour (colours::mute);
    g.setFont (font (14.0f));
    g.drawFittedText ("Option 1: copy your vocal track, put MSG Doubler on the copy, and leave Listen on Double only.\n"
                      "Option 2: press Record on the left and play your song. When it stops, drag the file onto a new track.",
                      366, 126, baseW - 350 - 50, 60, juce::Justification::topLeft, 3, 1.0f);
}
