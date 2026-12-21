#include "master/MasterEditor.h"
#include "BinaryData.h"

using namespace msg;
using namespace msg::master;

namespace
{
int trackOf (MasterProcessor& p)
{
    return juce::jlimit (0, (int) kTrackTypes.size() - 1, (int) p.apvts.getRawParameterValue (kTrackId)->load());
}
int genreOf (MasterProcessor& p)
{
    return juce::jlimit (0, (int) kGenres.size() - 1, (int) p.apvts.getRawParameterValue (kGenreId)->load());
}
} // namespace

//==============================================================================
AutoEqView::AutoEqView (MasterProcessor& p) : proc (p)
{
    relearn.setTooltip ("Clears what the Auto EQ has heard so it starts listening again. Use it after big changes to your mix.");
    relearn.onClick = [this] { proc.relearnRequest.store (true); };
    addAndMakeVisible (relearn);
}

void AutoEqView::resized() { relearn.setBounds (getWidth() - 20 - 130, 12, 130, 34); }

void AutoEqView::paint (juce::Graphics& g)
{
    drawCard (g, getLocalBounds().toFloat());
    g.setColour (colours::ink);
    g.setFont (font (18.0f, true));
    g.drawText ("Auto EQ", 16, 12, 200, 24, juce::Justification::left);

    const int track = trackOf (proc), genre = genreOf (proc);
    const juce::String targetName = track == 0 ? juce::String (kGenres[(size_t) genre].name) + " target"
                                               : juce::String (kTrackTypes[(size_t) track].name) + " stem target";
    const float learned = proc.autoEq.uiLearned.load();
    g.setColour (colours::mute);
    g.setFont (font (14.0f));
    juce::String status = learned < 5.0f ? "Play your song. It is listening..."
                        : proc.apvts.getRawParameterValue (kHoldId)->load() > 0.5f ? "EQ is held."
                        : "Following the " + targetName + ".";
    g.drawText (status, 16, 34, 420, 18, juce::Justification::left);

    auto plot = getLocalBounds().toFloat().reduced (18.0f, 0.0f).withTrimmedTop (60.0f).withTrimmedBottom (28.0f).withTrimmedRight (4.0f);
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
    const auto target = proc.currentTarget();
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
        Curve gains {};
        for (int b = 0; b < kNumBands; ++b) gains[(size_t) b] = proc.autoEq.uiGain[(size_t) b].load();
        juce::Path p;
        for (int px = 0; px <= (int) plot.getWidth(); px += 3)
        {
            const double hz = 20.0 * std::pow (1000.0, (double) px / plot.getWidth());
            const float y = yOf (AutoEqFilters::responseDb (gains, hz, sr));
            if (px == 0) p.startNewSubPath (plot.getX() + (float) px, y); else p.lineTo (plot.getX() + (float) px, y);
        }
        g.setColour (colours::ink);
        g.strokePath (p, juce::PathStrokeType (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // Key, in the header so it never sits on top of a line
    struct Item { const char* text; juce::Colour c; bool dashed; };
    const Item items[] = { { "Target", colours::teal.darker (0.3f), true },
                           { "Your track", colours::pink, false },
                           { "EQ being added", colours::ink, false } };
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
void SidechainCard::paint (juce::Graphics& g)
{
    drawCard (g, getLocalBounds().toFloat(), colours::yellow);
    const int track = trackOf (proc);
    const float sc = proc.sidechainLevel.load (std::memory_order_relaxed);
    const float room = proc.roomReduction.load (std::memory_order_relaxed);
    const float linked = proc.linkedLevel.load (std::memory_order_relaxed);
    const int source = msg::link::roomSourceFor (track);
    const bool viaLink = sc <= 0.0005f && linked >= 0.0f && source >= 0;
    const bool hearing = sc > 0.0005f || (viaLink && linked > 0.0005f);

    g.setColour (colours::ink);
    g.setFont (font (16.0f, true));
    g.drawText (juce::String ("On: ") + kTrackTypes[(size_t) track].name, 16, 10, 300, 22, juce::Justification::left);
    g.setFont (font (13.5f));
    g.drawFittedText (kTrackTypes[(size_t) track].tip, 16, 32, 330, 52, juce::Justification::topLeft, 3, 1.0f);

    // Sidechain light and the amount of room being made.
    const int x0 = getWidth() / 2 + 10;
    g.setColour (hearing ? juce::Colour (0xff27c46f) : colours::mute.withAlpha (0.4f));
    g.fillEllipse ((float) x0, 14.0f, 14.0f, 14.0f);
    g.setColour (colours::ink);
    g.drawEllipse ((float) x0, 14.0f, 14.0f, 14.0f, 2.0f);
    g.setFont (font (14.5f, true));
    const juce::String what = viaLink ? juce::String ("Listening to the linked ") + kTrackTypes[(size_t) source].name
                            : hearing ? juce::String ("Hearing the sidechain") : juce::String ("No sidechain coming in");
    g.drawFittedText (what, x0 + 22, 10, getWidth() - x0 - 40, 22, juce::Justification::left, 1, 0.8f);

    auto bar = juce::Rectangle<float> ((float) x0, 40.0f, (float) (getWidth() - x0 - 20), 18.0f);
    g.setColour (colours::paper);
    g.fillRoundedRectangle (bar, 9.0f);
    g.setColour (colours::pink);
    g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * juce::jlimit (0.0f, 1.0f, room / 12.0f)), 9.0f);
    g.setColour (colours::ink);
    g.drawRoundedRectangle (bar, 9.0f, 2.0f);
    g.setFont (font (13.0f));
    g.drawText ("Making room: " + juce::String (room, 1) + " dB", x0, 62, (int) bar.getWidth(), 18, juce::Justification::left);
}

//==============================================================================
void EqTipCard::paint (juce::Graphics& g)
{
    static const char* tips[] = {
        "Your EQ comes after the Auto EQ. On a full mix, small moves of 1 to 3 dB are best.",
        "Try a low cut around 80 to 120 Hz to clear rumble. A small cut near 300 Hz takes away boxiness. Turn up High for shine.",
        "Boost Low around 60 to 100 Hz for kick weight and High mid near 5 kHz for snap. Cut near 400 Hz if it sounds like cardboard.",
        "Try a high cut around 5 to 8 kHz to keep the 808 clean. Boost Low around 50 to 80 Hz for weight.",
        "Cut a little around 2 to 4 kHz to make space for the vocal. A low cut near 100 Hz stops it fighting the 808.",
        "A low cut around 200 to 300 Hz keeps adlibs thin and out of the way. A high cut gives a phone or lo-fi feel.",
    };
    drawCard (g, getLocalBounds().toFloat(), colours::tealLt);
    const int track = trackOf (proc);
    g.setColour (colours::ink);
    g.setFont (font (16.0f, true));
    g.drawText (juce::String ("Tips for ") + kTrackTypes[(size_t) track].name, 16, 12, getWidth() - 32, 22, juce::Justification::left);
    g.setFont (font (14.0f));
    g.drawFittedText (tips[track], 16, 42, getWidth() - 32, getHeight() - 50, juce::Justification::topLeft, 8, 1.0f);
}

//==============================================================================
LinkView::LinkView (MasterProcessor& p) : proc (p)
{
    balance.setTooltip ("Sets the level of every linked stem against your vocals. Play the whole song first so it can measure.");
    balance.onClick = [this]
    {
        const int n = proc.balanceStems();
        status = n > 0 ? "Done. " + juce::String (n) + (n == 1 ? " stem was" : " stems were") + " set against your vocals."
               : n < 0 ? juce::String ("Add a Master Enhancer set to Vocals, then play your song.")
                       : juce::String ("Play your song first so every stem can be measured.");
        repaint();
    };
    addAndMakeVisible (balance);
}

void LinkView::resized() { balance.setBounds (getWidth() - 20 - 200, 12, 200, 38); }

void LinkView::paint (juce::Graphics& g)
{
    drawCard (g, getLocalBounds().toFloat());
    const int group = proc.linkGroup(), self = proc.linkSlot(), track = proc.trackType();
    balance.setVisible (track == 0);

    g.setColour (colours::ink);
    g.setFont (font (18.0f, true));
    g.drawText (group == 0 ? juce::String ("Link is off") : "Linked: Group " + juce::String (group), 16, 12, 300, 24, juce::Justification::left);
    g.setColour (colours::mute);
    g.setFont (font (13.5f));
    const juce::String intro = group == 0
        ? juce::String ("Turn Link on to make every Master Enhancer in your song work as a team.")
        : track == 0 ? juce::String ("This is the master. Stems copy its genre, and Balance my stems sets their levels.")
                     : juce::String ("This is a stem. It follows the master and talks to the other stems.");
    g.drawFittedText (intro, 16, 36, getWidth() - (track == 0 ? 260 : 32), 36, juce::Justification::topLeft, 2, 1.0f);

    // Table of every linked copy
    const int top = 84, rowH = 30;
    const int cx[] = { 16, 220, 380, 490, 610 };
    g.setColour (colours::ink);
    g.setFont (font (13.5f, true));
    const char* heads[] = { "On", "Genre", "Now", "Whole song", "Level" };
    for (int c = 0; c < 5; ++c) g.drawText (heads[c], cx[c], top, 150, 20, juce::Justification::left);
    g.fillRect (16, top + 22, getWidth() - 32, 2);

    auto fmt = [] (float v) { return v <= -69.0f ? juce::String ("-") : juce::String (v, 1); };
    int row = 0;
    if (group > 0)
    {
        auto& b = msg::link::board();
        // Master first, then the stems in track order.
        for (int t = 0; t < (int) kTrackTypes.size(); ++t)
            for (int i = 0; i < msg::link::kSlots; ++i)
            {
                auto& sl = b[(size_t) i];
                if (! sl.used.load() || sl.group.load() != group || sl.track.load() != t) continue;
                const int y = top + 28 + row * rowH;
                if (y + rowH > getHeight() - 40) break;
                if (i == self)
                {
                    g.setColour (colours::soft);
                    g.fillRoundedRectangle (12.0f, (float) y, (float) getWidth() - 24.0f, (float) rowH - 2.0f, 8.0f);
                }
                g.setColour (t == 0 ? colours::pink : colours::teal.darker (0.2f));
                g.fillEllipse ((float) cx[0], (float) y + 9.0f, 11.0f, 11.0f);
                g.setColour (colours::ink);
                g.setFont (font (14.5f, i == self));
                g.drawText (juce::String (kTrackTypes[(size_t) t].name) + (i == self ? " (this one)" : ""), cx[0] + 18, y, 190, rowH, juce::Justification::left);
                g.setFont (font (14.5f));
                g.drawText (kGenres[(size_t) juce::jlimit (0, (int) kGenres.size() - 1, sl.genre.load())].name, cx[1], y, 150, rowH, juce::Justification::left);
                g.drawText (fmt (sl.shortTerm.load()) + " LUFS", cx[2], y, 110, rowH, juce::Justification::left);
                g.drawText (fmt (sl.integrated.load()) + " LUFS", cx[3], y, 120, rowH, juce::Justification::left);
                const float tr = sl.trimDb.load();
                g.drawText ((tr > 0.05f ? "+" : "") + juce::String (tr, 1) + " dB", cx[4], y, 100, rowH, juce::Justification::left);
                ++row;
            }
    }
    g.setColour (colours::mute);
    g.setFont (font (13.5f));
    if (row <= 1 && group > 0)
        g.drawFittedText ("No other copies found yet. Put a Master Enhancer on your master track and on each stem, all on the same group.",
                          16, top + 28 + row * rowH + 6, getWidth() - 32, 40, juce::Justification::topLeft, 2, 1.0f);

    // What Make room is listening to, and the result of the last balance.
    const int src = msg::link::roomSourceFor (track);
    juce::String foot;
    if (src >= 0 && group > 0)
        foot = juce::String ("Make room listens to the linked ") + kTrackTypes[(size_t) src].name
               + " when no sidechain is plugged in. Turn up Make room on the Stem tools tab.";
    if (status.isNotEmpty()) foot = status;
    g.setColour (status.isNotEmpty() ? colours::ink : colours::mute);
    g.setFont (font (13.5f, status.isNotEmpty()));
    g.drawFittedText (foot, 16, getHeight() - 34, getWidth() - 32, 26, juce::Justification::left, 1, 0.8f);
}

//==============================================================================
SetupPanel::SetupPanel (MasterProcessor& p) : proc (p)
{
    for (int i = 0; i < (int) kGenres.size(); ++i)
    {
        auto* b = genreButtons.add (new juce::TextButton (kGenres[(size_t) i].name));
        b->setClickingTogglesState (true);
        b->setRadioGroupId (7101);
        b->onClick = [this, i] { genre = i; update(); };
        addAndMakeVisible (b);
    }
    static const char* trackNames[] = { "Master track (full mix)", "Vocals", "Drums", "808 / Bass", "Music / Synths", "Adlibs" };
    for (int i = 0; i < (int) kTrackTypes.size(); ++i)
    {
        auto* b = trackButtons.add (new juce::TextButton (trackNames[i]));
        b->setClickingTogglesState (true);
        b->setRadioGroupId (7102);
        b->onClick = [this, i] { track = i; update(); };
        addAndMakeVisible (b);
    }
    go.onClick = [this]
    {
        if (genre < 0 || track < 0) return;
        proc.applyMagic (genre, track);
        setVisible (false);
        if (onDone) onDone();
    };
    skip.onClick = [this]
    {
        proc.setupDone.store (true);
        setVisible (false);
        if (onDone) onDone();
    };
    addAndMakeVisible (go);
    addAndMakeVisible (skip);
}

void SetupPanel::open()
{
    if (proc.setupDone.load())
    {
        genre = proc.genreIndex();
        track = proc.trackType();
    }
    else
    {
        genre = track = -1;
        // A stem linked to a master starts on the master's genre.
        const int m = msg::link::findMaster (proc.linkGroup(), proc.linkSlot());
        if (m >= 0) genre = msg::link::board()[(size_t) m].genre.load();
    }
    for (int i = 0; i < genreButtons.size(); ++i) genreButtons[i]->setToggleState (i == genre, juce::dontSendNotification);
    for (int i = 0; i < trackButtons.size(); ++i) trackButtons[i]->setToggleState (i == track, juce::dontSendNotification);
    update();
    setVisible (true);
    toFront (true);
}

void SetupPanel::update()
{
    for (auto* b : trackButtons) { b->setEnabled (genre >= 0); b->setAlpha (genre >= 0 ? 1.0f : 0.35f); }
    go.setEnabled (genre >= 0 && track >= 0);
    go.setAlpha (go.isEnabled() ? 1.0f : 0.35f);
    repaint();
}

void SetupPanel::resized()
{
    card = getLocalBounds().withSizeKeepingCentre (880, 640);
    const int x0 = card.getX() + 28, w = card.getWidth() - 56, gap = 10;
    {
        const int cols = 4, bw = (w - gap * (cols - 1)) / cols, bh = 44;
        for (int i = 0; i < genreButtons.size(); ++i)
            genreButtons[i]->setBounds (x0 + (i % cols) * (bw + gap), card.getY() + 140 + (i / cols) * (bh + gap), bw, bh);
    }
    {
        const int cols = 3, bw = (w - gap * (cols - 1)) / cols, bh = 52;
        for (int i = 0; i < trackButtons.size(); ++i)
            trackButtons[i]->setBounds (x0 + (i % cols) * (bw + gap), card.getY() + 392 + (i / cols) * (bh + gap), bw, bh);
    }
    go.setBounds (card.getRight() - 28 - 240, card.getBottom() - 28 - 52, 240, 52);
    skip.setBounds (go.getX() - 12 - 120, go.getY(), 120, 52);
}

void SetupPanel::paint (juce::Graphics& g)
{
    g.fillAll (colours::ink.withAlpha (0.55f));
    drawCard (g, card.toFloat(), colours::paper);
    g.setColour (colours::pink);
    g.fillRoundedRectangle (card.toFloat().withHeight (10.0f).reduced (14.0f, 0.0f).translated (0.0f, 2.0f), 4.0f);

    const int x0 = card.getX() + 28, w = card.getWidth() - 56;
    g.setColour (colours::ink);
    g.setFont (font (30.0f, true));
    g.drawText ("Quick setup", x0, card.getY() + 22, w, 38, juce::Justification::left);
    g.setColour (colours::mute);
    g.setFont (font (15.0f));
    g.drawText ("Answer two questions and the Master Enhancer sets itself up for you.", x0, card.getY() + 60, w, 22, juce::Justification::left);

    g.setColour (colours::ink);
    g.setFont (font (20.0f, true));
    g.drawText ("1. What genre is your song?", x0, card.getY() + 104, w, 28, juce::Justification::left);
    g.setColour (genre >= 0 ? colours::ink : colours::ink.withAlpha (0.35f));
    g.drawText ("2. What am I on?", x0, card.getY() + 356, w, 28, juce::Justification::left);

    // A plain hint under the questions.
    juce::String hint;
    const int m = msg::link::findMaster (proc.linkGroup(), proc.linkSlot());
    if (genre < 0) hint = "Pick the closest one. Universal works for anything.";
    else if (track < 0) hint = "Put one Master Enhancer on your master track and one on each stem. They link up by themselves.";
    else if (track == 0) hint = "Last plugin on your master track. It makes the whole song loud and balanced.";
    else if (m >= 0) hint = juce::String ("Linked to your master track (") + kGenres[(size_t) juce::jlimit (0, 11, msg::link::board()[(size_t) m].genre.load())].name + ").";
    else hint = "On a stem it stays gentle, so the master track copy can do the loud part.";
    g.setColour (colours::mute);
    g.setFont (font (14.0f));
    g.drawFittedText (hint, x0, card.getBottom() - 28 - 52, w - 400, 52, juce::Justification::centredLeft, 2, 1.0f);
}

//==============================================================================
MasterContent::MasterContent (MasterProcessor& p)
    : proc (p),
      top (p, juce::ImageCache::getFromMemory (BinaryData::logo_png, BinaryData::logo_pngSize), "Master Enhancer"),
      linkView (p),
      setup (p),
      autoView (p),
      eqGraph (p.apvts, p.spectrum, [&p] { return p.getSampleRateForUi(); }),
      eqBand (p.apvts),
      eqTips (p),
      scCard (p)
{
    addAndMakeVisible (top);
    top.onPresetChosen = [this] { repaint(); };

    addAndMakeVisible (tabs);
    tabs.onChange = [this] (int i) { showPage (i); };
    setupButton.setTooltip ("Answer two questions and it sets itself up: your genre, and what this is on.");
    setupButton.onClick = [this] { setup.open(); };
    addAndMakeVisible (setupButton);

    bigKnob.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    bigKnob.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    bigKnob.setTooltip (kAmount.description);
    bigKnob.onValueChange = [this] { repaint (0, 76, 330, 300); };
    addAndMakeVisible (bigKnob);
    bigAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, kAmount.id, bigKnob);
    bigKnob.setDoubleClickReturnValue (true, 100.0);

    auto& s = proc.apvts;
    auto knob = [&s] (const KnobInfo& k) { return new KnobCell (s, k.id, k.name, k.description, k.defaultValue); };

    autoCells.add (new ChoiceCell (s, kTrackId, "Track type", kTrackDesc));
    autoCells.add (new ChoiceCell (s, kGenreId, "Genre", kGenreDesc));
    autoCells.add (knob (kKnobs[kAutoEq]));
    autoCells.add (new ToggleCell (s, kHoldId, "Hold EQ", kHoldDesc, "Held", "Learning"));

    eqGraph.overlayName = "what Auto EQ adds";
    eqGraph.overlay = [this] (double hz)
    {
        Curve gains {};
        for (int b = 0; b < kNumBands; ++b) gains[(size_t) b] = proc.autoEq.uiGain[(size_t) b].load (std::memory_order_relaxed);
        return AutoEqFilters::responseDb (gains, hz, std::max (8000.0, proc.getSampleRateForUi()));
    };
    eqGraph.onSelect = [this] (int b) { eqBand.select (b); };
    eqBand.onSelect = [this] (int b) { eqGraph.select (b); };

    for (int i : { (int) kPunch, (int) kPhoneBass, (int) kClarity, (int) kVocalLift, (int) kBassLevel, (int) kAir, (int) kRoom })
        stemCells.add (knob (kStemKnobs[(size_t) i]));
    stemCells.add (new ChoiceCell (s, kRoomBandId, "Make room in", kRoomBandDesc));

    for (int i : { (int) kLowEnd, (int) kGlue, (int) kHype, (int) kWidth, (int) kWarmth, (int) kLoudness })
        finishCells.add (knob (kKnobs[(size_t) i]));
    finishCells.add (new ChoiceCell (s, kCeilingId, "Ceiling", kCeilingDesc));
    finishCells.add (new ToggleCell (s, kMonoId, "Mono check", kMonoDesc, "Mono", "Stereo"));
    finishCells.add (knob (kOutput));

    linkCells.add (new ChoiceCell (s, kLinkId, "Link", kLinkDesc));
    linkCells.add (new ToggleCell (s, kFollowId, "Follow master", kFollowDesc, "Following", "Own genre"));
    linkCells.add (knob (kTrim));

    for (auto* arr : { &autoCells, &stemCells, &finishCells, &linkCells })
        for (auto* c : *arr)
        {
            if (auto* k = dynamic_cast<KnobCell*> (c)) k->setDescriptionSize (13.5f);
            if (auto* k = dynamic_cast<ChoiceCell*> (c)) k->setDescriptionSize (13.5f);
            if (auto* k = dynamic_cast<ToggleCell*> (c)) k->setDescriptionSize (13.5f);
        }

    autoPage.addAndMakeVisible (autoView);
    for (auto* c : autoCells) autoPage.addAndMakeVisible (c);
    eqPage.addAndMakeVisible (eqGraph);
    eqPage.addAndMakeVisible (eqBand);
    eqPage.addAndMakeVisible (eqTips);
    stemPage.addAndMakeVisible (scCard);
    for (auto* c : stemCells) stemPage.addAndMakeVisible (c);
    for (auto* c : finishCells) finishPage.addAndMakeVisible (c);
    linkPage.addAndMakeVisible (linkView);
    for (auto* c : linkCells) linkPage.addAndMakeVisible (c);
    for (auto* pg : { &autoPage, &eqPage, &stemPage, &finishPage, &linkPage }) addChildComponent (pg);
    showPage (0);

    resetMeter.setTooltip ("Starts measuring the whole song again. Press it, then play the song from the start.");
    resetMeter.onClick = [this] { proc.resetMeterRequest.store (true); };
    addAndMakeVisible (resetMeter);

    // A brand new copy opens with the quick setup.
    addChildComponent (setup);
    setup.onDone = [this] { shownProgram = -1; top.refresh(); repaint(); };
    if (! proc.setupDone.load()) setup.open();

    setSize (baseW, baseH);
    timerCallback();
    startTimerHz (15);
}

void MasterContent::showPage (int index)
{
    int i = 0;
    for (auto* pg : { &autoPage, &eqPage, &stemPage, &finishPage, &linkPage }) pg->setVisible (index == i++);
}

void MasterContent::timerCallback()
{
    const int prog = proc.getCurrentProgram();
    if (prog != shownProgram) { shownProgram = prog; top.refresh(); repaint(); }
    if (autoPage.isVisible()) autoView.repaint();
    if (stemPage.isVisible()) scCard.repaint();
    if (eqPage.isVisible()) eqTips.repaint();
    if (linkPage.isVisible()) linkView.repaint();
    repaint (0, 370, 330, 370);
}

void MasterContent::resized()
{
    top.setBounds (0, 0, baseW, 76);
    bigKnob.setBounds (330 / 2 - 90, 90, 180, 180);
    tabs.setBounds (350, 92, baseW - 350 - 18 - 150, 46);
    setupButton.setBounds (baseW - 18 - 140, 92, 140, 46);
    setup.setBounds (getLocalBounds());

    const auto page = juce::Rectangle<int> (350, 152, baseW - 350 - 14, baseH - 152 - 12);
    for (auto* p : { &autoPage, &eqPage, &stemPage, &finishPage, &linkPage }) p->setBounds (page);
    const auto area = page.withZeroOrigin();
    const int gap = 10;

    // Auto EQ: the picture, then track type, genre, amount and hold.
    {
        const int graphH = 380;
        autoView.setBounds (0, 0, area.getWidth(), graphH);
        juce::Array<juce::Component*> items;
        for (auto* c : autoCells) items.add (c);
        layoutGrid (items, area.withTrimmedTop (graphH + gap), 4, 1, gap);
    }
    // EQ: the picture, the band controls and tips for this kind of track.
    {
        const int graphH = 326;
        eqGraph.setBounds (0, 0, area.getWidth(), graphH);
        const auto bottom = area.withTrimmedTop (graphH + gap);
        const int cw = (bottom.getWidth() - 3 * gap) / 4;
        eqBand.setBounds (0, bottom.getY(), cw * 2 + gap, bottom.getHeight());
        eqTips.setBounds (cw * 2 + 2 * gap, bottom.getY(), bottom.getWidth() - (cw * 2 + 2 * gap), bottom.getHeight());
    }
    // Stem tools: what it is on and the sidechain, then eight controls.
    {
        const int cardH = 92;
        scCard.setBounds (0, 0, area.getWidth(), cardH);
        juce::Array<juce::Component*> items;
        for (auto* c : stemCells) items.add (c);
        layoutGrid (items, area.withTrimmedTop (cardH + gap), 4, 2, gap);
    }
    {
        juce::Array<juce::Component*> items;
        for (auto* c : finishCells) items.add (c);
        layoutGrid (items, area, 3, 3, gap);
    }
    // Link: the list of linked copies, then the three link controls.
    {
        const int cellH = 170;
        linkView.setBounds (0, 0, area.getWidth(), area.getHeight() - cellH - gap);
        juce::Array<juce::Component*> items;
        for (auto* c : linkCells) items.add (c);
        layoutGrid (items, area.withTrimmedTop (area.getHeight() - cellH), 3, 1, gap);
    }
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
    const juce::String desc = proc.magicNote.isNotEmpty() && proc.magicGenre == genreOf (proc) && proc.magicTrack == trackOf (proc) ? proc.magicNote : juce::String (pr.description);
    g.drawFittedText (desc, 24, 326, 282, 44, juce::Justification::centredTop, 3, 1.0f);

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

    // Bar from -24 to -4 LUFS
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

    g.setColour (colours::mute);
    g.setFont (font (13.5f));
    const juce::String hint = trackOf (proc) == 0
        ? juce::String (kGenres[(size_t) genreOf (proc)].loudnessHint) + " Streaming sites turn every song down to about -14 LUFS, so louder is not always better."
        : juce::String ("This is a stem, so do not worry about loudness here. Leave Loudness low and let the Master Enhancer on your master track do it.");
    g.drawFittedText (hint, 32, 640, 270, 80, juce::Justification::topLeft, 5, 1.0f);
}
