#include "vocal/VocalEditor.h"
#include "BinaryData.h"

using namespace msg;
using namespace msg::vocal;

static juce::Image loadLogo()
{
    return juce::ImageCache::getFromMemory (BinaryData::logo_png, BinaryData::logo_pngSize);
}

//==============================================================================
// A small round button that uses its whole width for the name, so "C#" fits.
struct KeyButton : juce::TextButton
{
    using juce::TextButton::TextButton;
    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        getLookAndFeel().drawButtonBackground (g, *this, findColour (getToggleState() ? buttonOnColourId : buttonColourId), over, down);
        g.setColour (findColour (getToggleState() ? textColourOnId : textColourOffId));
        g.setFont (font (15.0f, true));
        g.drawText (getButtonText(), getLocalBounds(), juce::Justification::centred, false);
    }
};

KeyCard::KeyCard (juce::AudioProcessorValueTreeState& state)
{
    auto* param = state.getParameter (kKeyId);
    for (int k = 0; k < 12; ++k)
    {
        auto* b = buttons.add (new KeyButton (kKeyNames[(size_t) k]));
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
    find.setTooltip ("Works out the key of your song from your beat or your voice.");
    find.onClick = [this] { if (onFind) onFind(); };
    addAndMakeVisible (find);
}

void KeyCard::resized()
{
    find.setBounds (getWidth() - 20 - 116, 8, 116, 27);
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
    g.drawText ("Key", 14, 10, 90, 24, juce::Justification::left);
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
GlitchCard::GlitchCard (VocalProcessor& p) : proc (p)
{
    hold.setTooltip ("Glitches while you hold it down. If your DAW is recording automation, it records your moves.");
    hold.onHold = [this] (bool down)
    {
        if (auto* param = proc.apvts.getParameter (kGlitchId))
        {
            if (down) param->beginChangeGesture();
            param->setValueNotifyingHost (down ? 1.0f : 0.0f);
            if (! down) param->endChangeGesture();
        }
    };
    addAndMakeVisible (hold);
    stay.setClickingTogglesState (true);
    stay.setTooltip ("Keeps the glitch on until you click again.");
    addAndMakeVisible (stay);
    stayAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, kGlitchId, stay);
    startTimerHz (20);
}

GlitchCard::~GlitchCard() { stopTimer(); }

void GlitchCard::timerCallback()
{
    const bool now = proc.glitching.load (std::memory_order_relaxed);
    if (now != lit) { lit = now; repaint(); }
}

void GlitchCard::resized()
{
    hold.setBounds (14, 40, getWidth() - 34, 44);
    stay.setBounds (14, 92, getWidth() - 34, 30);
}

void GlitchCard::paint (juce::Graphics& g)
{
    drawCard (g, getLocalBounds().toFloat(), lit ? colours::yellow : colours::paper);
    g.setColour (colours::ink);
    g.setFont (font (18.0f, true));
    g.drawText ("Glitch", 14, 10, getWidth() - 28, 24, juce::Justification::left);
    g.setColour (lit ? colours::pink.darker (0.3f) : colours::mute);
    g.setFont (font (12.5f, true));
    g.drawText (lit ? "GLITCHING" : "", 14, 12, getWidth() - 34, 20, juce::Justification::right);
    g.setColour (colours::mute);
    g.setFont (font (12.5f));
    g.drawFittedText (kGlitchDesc, 14, 128, getWidth() - 28, getHeight() - 134, juce::Justification::topLeft, 4, 1.0f);
}

//==============================================================================
VocalContent::VocalContent (VocalProcessor& p)
    : proc (p),
      top (p, loadLogo(), "MSG"),
      keyFinder (p.apvts, p.keyEar),
      eqGraph (p.apvts, p.spectrum, [&p] { return p.getSampleRateForUi(); }),
      eqBand (p.apvts)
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
    auto knob = [&s] (const KnobInfo& k) { return new KnobCell (s, k.id, k.name, k.description, k.defaultValue); };

    // Autotune
    autotuneCells.add (new ToggleCell (s, kTuneOnId, "Autotune", kTuneOnDesc, "ON", "OFF"));
    autotuneCells.add (new KeyCard (s));
    autotuneCells.add (new ChoiceCell (s, kScaleId, "Scale", kScaleDesc));
    autotuneCells.add (knob (kCronk));
    autotuneCells.add (knob (kFormant));
    autotuneCells.add (knob (kTranspose));
    autotuneCells.add (knob (kSpeed));
    autotuneCells.add (knob (kEzBoost));
    autotuneCells.add (knob (kMelody));
    for (int h = 0; h < kNumHarmonies; ++h) autotuneCells.add (new HarmonyCard (s, h));

    // EQ
    eqGraph.overlayName = "what Tone match adds";
    eqGraph.overlay = [this] (double hz)
    {
        msg::Curve gains {};
        for (int b = 0; b < msg::kNumBands; ++b) gains[(size_t) b] = proc.toneEq.uiGain[(size_t) b].load (std::memory_order_relaxed);
        return msg::AutoEqFilters::responseDb (gains, hz, std::max (8000.0, proc.getSampleRateForUi()));
    };
    eqGraph.onSelect = [this] (int b) { eqBand.select (b); };
    eqBand.onSelect = [this] (int b) { eqGraph.select (b); };
    eqCells.add (new ChoiceCell (s, kToneStyleId, "Tone style", kToneStyleDesc));
    eqCells.add (knob (kToneMatch));

    // Vocal, Effects, Glitch
    for (auto& k : kVocal) vocalCells.add (knob (k));

    for (int i : { (int) kDoubles, (int) kWidth, (int) kChorus, (int) kPhaser, (int) kEcho })
        fxCells.add (knob (kFx[(size_t) i]));
    fxCells.add (new ChoiceCell (s, kEchoTimeId, "Echo timing", kEchoTimeDesc));
    for (int i : { (int) kEchoRep, (int) kDuck, (int) kSpace, (int) kSize, (int) kFxTone })
        fxCells.add (knob (kFx[(size_t) i]));
    fxCells.add (knob (kOutput));

    // More FX: rows of voice changers, space and motion
    for (int i : { (int) kVocoder })
        moreFxCells.add (knob (kMoreFx[(size_t) i]));
    moreFxCells.add (new ChoiceCell (s, kVocoderChordId, "Vocoder chord", kVocoderChordDesc));
    for (int i : { (int) kSubVoice, (int) kVibrato, (int) kShimmer, (int) kFlanger, (int) kRingMod, (int) kMegaphone,
                   (int) kWhisper, (int) kTremolo, (int) kSweep })
        moreFxCells.add (knob (kMoreFx[(size_t) i]));
    moreFxCells.add (new ChoiceCell (s, kMotionRateId, "Motion rate", kMotionRateDesc));

    glitchCells.add (new GlitchCard (proc));
    glitchCells.add (new ChoiceCell (s, kGlitchTypeId, "Type", kGlitchTypeDesc));
    glitchCells.add (new ChoiceCell (s, kGlitchRateId, "Rate", kGlitchRateDesc));
    glitchCells.add (knob (kGlitchKnobs[kGMix]));
    glitchCells.add (knob (kGlitchKnobs[kGAuto]));
    glitchCells.add (new ChoiceCell (s, kAutoLenId, "Auto length", kAutoLenDesc));
    glitchCells.add (knob (kGlitchKnobs[kGPitch]));
    glitchCells.add (knob (kGlitchKnobs[kGFilter]));
    glitchCells.add (knob (kGlitchKnobs[kCrush]));
    glitchCells.add (knob (kGlitchKnobs[kChop]));
    glitchCells.add (new ChoiceCell (s, kChopRateId, "Chop rate", kChopRateDesc));
    glitchCells.add (knob (kGlitchKnobs[kTape]));

    // The smaller boxes use slightly smaller description text so it fits.
    for (auto* arr : { &autotuneCells, &eqCells, &vocalCells, &fxCells, &moreFxCells, &glitchCells })
        for (auto* c : *arr)
        {
            if (auto* k = dynamic_cast<KnobCell*> (c)) k->setDescriptionSize (13.5f);
            if (auto* k = dynamic_cast<ChoiceCell*> (c)) k->setDescriptionSize (13.5f);
            if (auto* k = dynamic_cast<ToggleCell*> (c)) k->setDescriptionSize (13.5f);
        }

    for (auto* c : autotuneCells) autotunePage.addAndMakeVisible (c);
    autotunePage.addChildComponent (keyFinder);
    if (auto* k = dynamic_cast<KeyCard*> (autotuneCells[1])) k->onFind = [this] { showKeyFinder (true); };
    keyFinder.onClose = [this] { showKeyFinder (false); };
    eqPage.addAndMakeVisible (eqGraph);
    eqPage.addAndMakeVisible (eqBand);
    for (auto* c : eqCells) eqPage.addAndMakeVisible (c);
    for (auto* c : vocalCells) vocalPage.addAndMakeVisible (c);
    for (auto* c : fxCells) fxPage.addAndMakeVisible (c);
    for (auto* c : moreFxCells) moreFxPage.addAndMakeVisible (c);
    for (auto* c : glitchCells) glitchPage.addAndMakeVisible (c);
    for (auto* pg : { &autotunePage, &eqPage, &vocalPage, &fxPage, &moreFxPage, &glitchPage }) addChildComponent (pg);
    showPage (0);

    setSize (baseW, baseH);
    timerCallback();
    startTimerHz (30);
}

void VocalContent::showPage (int index)
{
    int i = 0;
    for (auto* pg : { &autotunePage, &eqPage, &vocalPage, &fxPage, &moreFxPage, &glitchPage }) pg->setVisible (index == i++);
}

// The key finder takes the place of the Autotune page until you close it.
void VocalContent::showKeyFinder (bool wanted)
{
    for (auto* c : autotuneCells) c->setVisible (! wanted);
    keyFinder.setVisible (wanted);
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
    for (auto* p : { &autotunePage, &eqPage, &vocalPage, &fxPage, &moreFxPage, &glitchPage }) p->setBounds (page);
    const auto area = page.withZeroOrigin();
    const int gap = 10;

    keyFinder.setBounds (area);
    // Autotune: switch, key, scale and Ezempic boost on top; five knobs; four harmony voices.
    {
        const int w = area.getWidth();
        const int r1 = 160, r2 = 176;
        const int onW = 128, scaleW = 152, boostW = (w - 3 * gap) / 4, keyW = w - 3 * gap - onW - scaleW - boostW;
        autotuneCells[0]->setBounds (0, 0, onW, r1);
        autotuneCells[1]->setBounds (onW + gap, 0, keyW, r1);
        autotuneCells[2]->setBounds (onW + keyW + 2 * gap, 0, scaleW, r1);
        autotuneCells[7]->setBounds (w - boostW, 0, boostW, r1);
        juce::Array<juce::Component*> knobs, harm;
        for (int i : { 3, 6, 8, 4, 5 }) knobs.add (autotuneCells[i]);
        for (int h = 0; h < kNumHarmonies; ++h) harm.add (autotuneCells[9 + h]);
        layoutGrid (knobs, { 0, r1 + gap, w, r2 }, 5, 1, gap);
        layoutGrid (harm, area.withTrimmedTop (r1 + r2 + 2 * gap), 4, 1, gap);
    }
    // EQ: the picture on top, then the band knobs and Tone match.
    {
        const int graphH = 326;
        eqGraph.setBounds (0, 0, area.getWidth(), graphH);
        const auto bottom = area.withTrimmedTop (graphH + gap);
        const int cw = (bottom.getWidth() - 3 * gap) / 4;
        eqBand.setBounds (0, bottom.getY(), cw * 2 + gap, bottom.getHeight());
        eqCells[0]->setBounds (cw * 2 + 2 * gap, bottom.getY(), cw, bottom.getHeight());
        eqCells[1]->setBounds (cw * 3 + 3 * gap, bottom.getY(), cw, bottom.getHeight());
    }
    for (auto* arr : { &vocalCells, &fxCells, &moreFxCells, &glitchCells })
    {
        juce::Array<juce::Component*> items;
        for (auto* c : *arr) items.add (c);
        layoutGrid (items, area, 4, 3, gap);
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
