#include "master/MasterEditor.h"
#include "BinaryData.h"

using namespace msg;
using namespace msg::master;

//==============================================================================
EqGraph::EqGraph (MasterProcessor& p) : proc (p)
{
    relearn.setTooltip ("Clears what the Auto EQ has heard so it starts listening again. Use it after big changes to your mix.");
    relearn.onClick = [this] { proc.relearnRequest.store (true); };
    addAndMakeVisible (relearn);
}

void EqGraph::resized() { relearn.setBounds (getWidth() - 20 - 130, 12, 130, 34); }

void EqGraph::paint (juce::Graphics& g)
{
    drawCard (g, getLocalBounds().toFloat());
    g.setColour (colours::ink);
    g.setFont (font (18.0f, true));
    g.drawText ("Auto EQ", 16, 12, 200, 24, juce::Justification::left);

    const int genre = juce::jlimit (0, (int) kGenres.size() - 1, (int) proc.apvts.getRawParameterValue (kGenreId)->load());
    const float learned = proc.autoEq.uiLearned.load();
    g.setColour (colours::mute);
    g.setFont (font (14.0f));
    juce::String status = learned < 5.0f ? "Play your song. MSG is listening..."
                        : proc.apvts.getRawParameterValue (kHoldId)->load() > 0.5f ? "EQ is held."
                        : "Following the " + juce::String (kGenres[(size_t) genre].name) + " target.";
    g.drawText (status, 16, 34, 390, 18, juce::Justification::left);

    auto plot = getLocalBounds().toFloat().reduced (18.0f, 0.0f).withTrimmedTop (58.0f).withTrimmedBottom (28.0f).withTrimmedRight (4.0f);
    const float range = 15.0f;
    auto xOf = [&] (float hz) { return plot.getX() + plot.getWidth() * std::log (hz / 20.0f) / std::log (1000.0f); };
    auto yOf = [&] (float db) { return plot.getCentreY() - plot.getHeight() * 0.5f * juce::jlimit (-1.0f, 1.0f, db / range); };

    g.setColour (colours::soft);
    g.fillRoundedRectangle (plot, 8.0f);
    g.setColour (colours::ink.withAlpha (0.15f));
    for (float hz : { 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f })
        g.drawVerticalLine ((int) xOf (hz), plot.getY(), plot.getBottom());
    g.setColour (colours::ink.withAlpha (0.35f));
    g.drawHorizontalLine ((int) yOf (0.0f), plot.getX(), plot.getRight());

    g.setColour (colours::mute);
    g.setFont (font (13.0f));
    const std::pair<float, const char*> labels[] = { { 50.0f, "50" }, { 100.0f, "100" }, { 200.0f, "200" }, { 500.0f, "500" },
                                                     { 1000.0f, "1k" }, { 2000.0f, "2k" }, { 5000.0f, "5k" }, { 10000.0f, "10k Hz" } };
    for (auto& [hz, text] : labels)
        g.drawText (text, (int) xOf (hz) - 30, (int) plot.getBottom() + 4, 60, 18, juce::Justification::centred);

    // Shapes, lined up on their 250 Hz to 4 kHz average
    const auto& target = kGenres[(size_t) genre].target;
    float tMid = 0.0f;
    for (int b = 3; b <= 7; ++b) tMid += target[(size_t) b];
    tMid /= 5.0f;

    auto drawBands = [&] (auto valueOf, juce::Colour c, float thickness, bool dashed)
    {
        juce::Path p;
        for (int b = 0; b < kNumBands; ++b)
        {
            const float x = xOf (kBandHz[(size_t) b] * (b == kNumBands - 1 ? 0.8f : 1.0f));
            const float y = yOf (valueOf (b));
            if (b == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
        }
        p = p.createPathWithRoundedCorners (30.0f);
        g.setColour (c);
        if (dashed)
        {
            juce::Path d;
            const float dash[] = { 8.0f, 6.0f };
            juce::PathStrokeType (thickness).createDashedStroke (d, p, dash, 2);
            g.fillPath (d);
        }
        else g.strokePath (p, juce::PathStrokeType (thickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    };

    drawBands ([&] (int b) { return target[(size_t) b] - tMid; }, colours::teal.darker (0.3f), 3.0f, true);
    if (learned >= 1.0f)
        drawBands ([&] (int b) { return proc.autoEq.uiMeasured[(size_t) b].load(); }, colours::pink, 3.0f, false);

    // The EQ curve itself, from the real filter shapes
    {
        const double sr = std::max (8000.0, proc.getSampleRateForUi());
        using C = juce::dsp::IIR::Coefficients<float>;
        std::array<C::Ptr, kNumBands> fs;
        for (int b = 0; b < kNumBands; ++b)
        {
            const float gDb = proc.autoEq.uiGain[(size_t) b].load();
            const float gl = juce::Decibels::decibelsToGain (gDb);
            if (b == 0) fs[(size_t) b] = C::makeLowShelf (sr, 45.0f, 0.7071f, gl);
            else if (b == kNumBands - 1) fs[(size_t) b] = C::makeHighShelf (sr, std::min (11000.0f, (float) sr * 0.45f), 0.7071f, gl);
            else fs[(size_t) b] = C::makePeakFilter (sr, std::min (kBandHz[(size_t) b], (float) sr * 0.45f), 1.2f, gl);
        }
        juce::Path p;
        for (int px = 0; px <= (int) plot.getWidth(); px += 3)
        {
            const float hz = 20.0f * std::pow (1000.0f, (float) px / plot.getWidth());
            double mag = 1.0;
            for (auto& f : fs) mag *= f->getMagnitudeForFrequency (hz, sr);
            const float y = yOf ((float) juce::Decibels::gainToDecibels (mag));
            if (px == 0) p.startNewSubPath (plot.getX() + (float) px, y); else p.lineTo (plot.getX() + (float) px, y);
        }
        g.setColour (colours::ink);
        g.strokePath (p, juce::PathStrokeType (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // Key, in the header so it never sits on top of a line
    struct Item { const char* text; juce::Colour c; bool dashed; };
    const Item items[] = { { "Genre target", colours::teal.darker (0.3f), true },
                           { "Your song", colours::pink, false },
                           { "EQ MSG is adding", colours::ink, false } };
    float x = 120.0f;
    g.setFont (font (13.5f, true));
    for (auto& it : items)
    {
        g.setColour (it.c);
        if (it.dashed) { g.fillRect (x, 23.0f, 7.0f, 3.0f); g.fillRect (x + 11.0f, 23.0f, 7.0f, 3.0f); }
        else g.fillRect (x, 23.0f, 18.0f, 3.0f);
        g.setColour (colours::ink);
        const int w = juce::GlyphArrangement::getStringWidthInt (g.getCurrentFont(), it.text) + 4;
        g.drawText (it.text, (int) x + 24, 15, w, 18, juce::Justification::left);
        x += 24.0f + (float) w + 18.0f;
    }
}

//==============================================================================
MasterContent::MasterContent (MasterProcessor& p)
    : proc (p),
      top (p, juce::ImageCache::getFromMemory (BinaryData::logo_png, BinaryData::logo_pngSize), "MSG Master"),
      graph (p)
{
    addAndMakeVisible (top);
    top.onPresetChosen = [this] { repaint(); };

    bigKnob.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    bigKnob.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    bigKnob.setTooltip (kAmount.description);
    bigKnob.onValueChange = [this] { repaint (0, 76, 330, 300); };
    addAndMakeVisible (bigKnob);
    bigAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, kAmount.id, bigKnob);
    bigKnob.setDoubleClickReturnValue (true, 100.0);

    addAndMakeVisible (graph);

    auto& s = proc.apvts;
    auto knob = [&] (int i) { return new KnobCell (s, kKnobs[(size_t) i].id, kKnobs[(size_t) i].name, kKnobs[(size_t) i].description, kKnobs[(size_t) i].defaultValue); };
    cells.add (new ChoiceCell (s, kGenreId, "Genre", kGenreDesc));
    cells.add (knob (kAutoEq));
    cells.add (new ToggleCell (s, kHoldId, "Hold EQ", kHoldDesc, "Held", "Learning"));
    cells.add (knob (kLowEnd));
    cells.add (knob (kGlue));
    cells.add (knob (kHype));
    cells.add (knob (kWidth));
    cells.add (knob (kWarmth));
    cells.add (knob (kLoudness));
    cells.add (new ChoiceCell (s, kCeilingId, "Ceiling", kCeilingDesc));
    cells.add (new ToggleCell (s, kMonoId, "Mono check", kMonoDesc, "Mono", "Stereo"));
    cells.add (new KnobCell (s, kOutput.id, kOutput.name, kOutput.description, kOutput.defaultValue));
    for (auto* c : cells)
    {
        addAndMakeVisible (c);
        if (auto* k = dynamic_cast<KnobCell*> (c)) k->setDescriptionSize (13.5f);
        if (auto* k = dynamic_cast<ChoiceCell*> (c)) k->setDescriptionSize (13.5f);
        if (auto* k = dynamic_cast<ToggleCell*> (c)) k->setDescriptionSize (13.5f);
    }

    resetMeter.setTooltip ("Starts measuring the whole song again. Press it, then play the song from the start.");
    resetMeter.onClick = [this] { proc.resetMeterRequest.store (true); };
    addAndMakeVisible (resetMeter);

    setSize (baseW, baseH);
    timerCallback();
    startTimerHz (15);
}

void MasterContent::timerCallback()
{
    const int prog = proc.getCurrentProgram();
    if (prog != shownProgram) { shownProgram = prog; top.refresh(); repaint(); }
    graph.repaint();
    repaint (0, 380, 330, 360);
}

void MasterContent::resized()
{
    top.setBounds (0, 0, baseW, 76);
    bigKnob.setBounds (330 / 2 - 90, 90, 180, 180);
    graph.setBounds (348, 90, baseW - 348 - 14, 186);
    juce::Array<juce::Component*> items;
    for (auto* c : cells) items.add (c);
    layoutGrid (items, { 348, 286, baseW - 348 - 14, baseH - 286 - 12 }, 4, 3);
    resetMeter.setBounds (210, 600, 90, 34);
}

void MasterContent::paint (juce::Graphics& g)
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
    g.setFont (font (13.5f));
    g.setColour (colours::mute);
    g.drawFittedText (pr.description, 24, 326, 282, 40, juce::Justification::centredTop, 2, 1.0f);

    // Loudness meter
    drawCard (g, { 16.0f, 378.0f, 300.0f, 350.0f }, colours::yellow);
    g.setColour (colours::ink);
    g.setFont (font (16.0f, true));
    g.drawText ("Loudness", 32, 390, 260, 22, juce::Justification::left);

    const float now = proc.meter.shortTerm.load(), whole = proc.meter.integrated.load();
    auto fmt = [] (float v) { return v <= -69.0f ? juce::String ("-") : juce::String (v, 1); };
    g.setFont (font (14.0f, true));
    g.drawText ("Now", 32, 418, 120, 18, juce::Justification::left);
    g.setFont (font (44.0f, true));
    g.drawText (fmt (now), 32, 436, 170, 50, juce::Justification::left);
    g.setFont (font (16.0f, true));
    g.drawText ("LUFS", 200, 458, 80, 22, juce::Justification::left);

    // Bar from -24 to -4 LUFS with the genre's usual range marked
    auto bar = juce::Rectangle<float> (32.0f, 496.0f, 268.0f, 22.0f);
    auto xOf = [&] (float lufs) { return bar.getX() + bar.getWidth() * juce::jlimit (0.0f, 1.0f, (lufs + 24.0f) / 20.0f); };
    g.setColour (colours::paper);
    g.fillRoundedRectangle (bar, 11.0f);
    if (now > -69.0f)
    {
        g.setColour (colours::pink);
        g.fillRoundedRectangle (bar.withRight (xOf (now)), 11.0f);
    }
    g.setColour (colours::ink);
    g.drawRoundedRectangle (bar, 11.0f, 2.0f);
    g.setFont (font (12.5f));
    for (float v : { -20.0f, -14.0f, -9.0f, -6.0f })
        g.drawText (juce::String ((int) v), (int) xOf (v) - 20, 520, 40, 16, juce::Justification::centred);

    g.setFont (font (14.0f, true));
    g.drawText ("Whole song", 32, 548, 160, 18, juce::Justification::left);
    g.setFont (font (30.0f, true));
    g.drawText (fmt (whole) + " LUFS", 32, 566, 200, 36, juce::Justification::left);

    const int genre = juce::jlimit (0, (int) kGenres.size() - 1, (int) proc.apvts.getRawParameterValue (kGenreId)->load());
    g.setColour (colours::mute);
    g.setFont (font (13.5f));
    g.drawFittedText (juce::String (kGenres[(size_t) genre].loudnessHint) + " Streaming sites turn every song down to about -14 LUFS, so louder is not always better.",
                      32, 640, 270, 80, juce::Justification::topLeft, 5, 1.0f);
}
