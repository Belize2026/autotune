#include "vocal/KeyFinder.h"

namespace msg::vocal
{
static juce::String twinOf (const lab::KeyGuess& g) { return lab::keyName (g.minor ? g.key + 3 : g.key + 9, ! g.minor); }

KeyFinder::KeyFinder (juce::AudioProcessorValueTreeState& s, KeyEar& e) : state (s), ear (e)
{
    for (auto* b : { &close, &open, &sing, &use, &useNext, &useBuddy }) addAndMakeVisible (b);
    close.onClick = [this] { if (onClose) onClose(); };
    open.setTooltip ("Pick the beat you are singing on. It is only read on this computer.");
    open.onClick = [this]
    {
        chooser = std::make_unique<juce::FileChooser> ("Pick your beat", juce::File::getSpecialLocation (juce::File::userMusicDirectory), fx::soundFiles());
        const juce::Component::SafePointer<KeyFinder> safe (this);      // made here, because the Windows compiler can not make it inside the next brackets
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [safe] (const juce::FileChooser& c)
                              { if (auto* me = safe.getComponent(); me != nullptr && c.getResult().existsAsFile()) me->read (c.getResult()); });
    };
    sing.setTooltip ("Press play and sing, or play a vocal you already recorded.");
    sing.onClick = [this] { listen (! ear.listening()); };
    use.setTooltip ("Sets Key and Scale to this.");
    use.onClick = [this] { choose (guess.key, guess.minor); };
    useNext.setTooltip ("The next best answer. Try it if the first one sounds wrong.");
    useNext.onClick = [this] { choose (guess.nextKey, guess.nextMinor); };
    useBuddy.setTooltip ("Sets Key and Scale to what Key Buddy heard in your beat.");
    useBuddy.onClick = [this] { choose (buddy.key, buddy.minor); };
    refresh();
}

KeyFinder::~KeyFinder() { stopTimer(); ear.stop(); pool.removeAllJobs (true, 20000); }

void KeyFinder::visibilityChanged()
{
    if (isVisible()) { chosen.clear(); ticks = 0; refresh(); startTimerHz (10); }
    else { stopTimer(); ear.stop(); }
}

void KeyFinder::listen (bool wanted)
{
    if (wanted) { ear.start(); guess = {}; from = From::voice; problem.clear(); chosen.clear(); }
    else ear.stop();
    refresh();
}

KeyFinder::Reading KeyFinder::readBeat (const juce::File& f)
{
    juce::AudioBuffer<float> sound;
    Reading r;
    r.opened = fx::readSound (f, sound, 44100.0, 600.0);
    if (r.opened) r.guess = lab::guessKey (sound, 44100.0);
    return r;
}

void KeyFinder::show (const juce::String& name, const Reading& r)
{
    ear.stop();
    busy = false; from = From::beat; guess = r.guess; fileName = name; chosen.clear();
    problem = ! r.opened ? "I can not open that file. Try an MP3 or a WAV." : ! r.guess.ok ? "I can not hear any notes in that file." : "";
    refresh();
}

void KeyFinder::read (const juce::File& f)
{
    if (busy) return;
    ear.stop();
    busy = true; from = From::beat; guess = {}; problem.clear(); chosen.clear(); fileName = f.getFileName();
    refresh();
    pool.addJob ([f, safe = juce::Component::SafePointer<KeyFinder> (this)]
    {
        const auto r = readBeat (f);
        juce::MessageManager::callAsync ([safe, f, r] { if (safe != nullptr) safe->show (f.getFileName(), r); });
    });
}

void KeyFinder::choose (int key, bool minor)
{
    auto set = [this] (const char* id, int index)
    {
        if (auto* p = state.getParameter (id)) { p->beginChangeGesture(); p->setValueNotifyingHost (p->convertTo0to1 ((float) index)); p->endChangeGesture(); }
    };
    set (kKeyId, key);
    set (kScaleId, minor ? 2 : 1);      // Minor and Major in kScaleNames
    ear.stop();
    chosen = lab::keyName (key, minor);
    refresh();
}

void KeyFinder::refresh()
{
    if (from == From::voice && ear.listening()) guess = ear.seconds() >= KeyEar::kFirst ? lab::guessKey (ear.notes()) : lab::KeyGuess();
    if (ticks++ % 20 == 0) buddy = heardkey::read();
    open.setEnabled (! busy); sing.setEnabled (! busy);
    sing.setButtonText (ear.listening() ? "Stop" : "Listen to me");
    use.setVisible (guess.ok); useNext.setVisible (guess.ok); useBuddy.setVisible (buddy.ok);
    use.setButtonText ("Use " + lab::keyName (guess.key, guess.minor));
    useNext.setButtonText ("Try " + lab::keyName (guess.nextKey, guess.nextMinor));
    useBuddy.setButtonText ("Use " + lab::keyName (buddy.key, buddy.minor));
    repaint();
}

void KeyFinder::resized()
{
    const int w = getWidth(), half = (w - 10) / 2;
    close.setBounds (w - 118, 10, 100, 34);
    open.setBounds (18, 212, half - 40, 40);
    sing.setBounds (half + 28, 212, half - 40, 40);
    use.setBounds (w - 232, 326, 210, 44);
    useNext.setBounds (w - 232, 378, 210, 36);
    useBuddy.setBounds (w - 232, 510, 210, 36);
}

void KeyFinder::paint (juce::Graphics& g)
{
    const int w = getWidth(), h = getHeight(), half = (w - 10) / 2;
    g.fillAll (colours::paper);
    auto title = [&] (const juce::String& t, int x, int y, int tw, float size = 18.0f) { g.setColour (colours::ink); g.setFont (font (size, true)); g.drawText (t, x, y, tw, 26, juce::Justification::left); };
    auto words = [&] (const juce::String& t, int x, int y, int tw, int th, float size = 14.5f) { g.setColour (colours::mute); g.setFont (font (size)); g.drawFittedText (t, x, y, tw, th, juce::Justification::topLeft, 4, 1.0f); };
    title ("Find my key", 4, 14, 400, 26.0f);

    // Your beat
    drawCard (g, { 0.0f, 56.0f, (float) half, 210.0f });
    title ("1. Drop your beat", 18, 66, half - 36);
    words ("The best way. MP3 and WAV both work.", 18, 92, half - 36, 20);
    {
        const juce::Rectangle<float> box (18.0f, 122.0f, (float) half - 40.0f, 80.0f);
        g.setColour (over ? colours::yellow : colours::soft); g.fillRoundedRectangle (box, 12.0f);
        juce::Path edge, dashes; edge.addRoundedRectangle (box, 12.0f);
        const float dash[] = { 8.0f, 6.0f }; juce::PathStrokeType (2.0f).createDashedStroke (dashes, edge, dash, 2);
        g.setColour (colours::ink); g.fillPath (dashes);
        g.setFont (font (16.0f, true));
        g.drawFittedText (busy ? "Listening to " + fileName : from == From::beat && fileName.isNotEmpty() ? fileName : juce::String ("Drop it here"), box.reduced (10.0f, 4.0f).toNearestInt(), juce::Justification::centred, 2, 0.8f);
    }

    // Your voice
    const int x = half + 10;
    drawCard (g, { (float) x, 56.0f, (float) half, 210.0f });
    title ("2. Or just sing", x + 18, 66, half - 36);
    const double sung = from == From::voice ? ear.seconds() : 0.0;
    words (ear.listening() ? (sung < 0.3 ? juce::String ("Press play and sing.") : "I heard " + juce::String ((int) sung) + " seconds of singing. " + (sung < KeyEar::kEnough ? "Keep going." : "That is enough."))
                           : juce::String ("Sing your song for " + juce::String ((int) KeyEar::kEnough) + " seconds or more."), x + 18, 92, half - 36, 20);
    {
        // One bar for each note you sang.
        const auto n = ear.notes(); const float most = from == From::voice ? std::max (1.0f, *std::max_element (n.begin(), n.end())) : 1.0f, bw = ((float) half - 40.0f) / 12.0f;
        for (int k = 0; k < 12; ++k)
        {
            const juce::Rectangle<float> slot ((float) x + 18.0f + bw * (float) k, 122.0f, bw - 4.0f, 62.0f);
            g.setColour (colours::soft); g.fillRoundedRectangle (slot, 5.0f);
            const float v = from == From::voice ? n[(size_t) k] / most : 0.0f;
            if (v > 0.02f) { g.setColour (colours::pink); g.fillRoundedRectangle (slot.withTop (slot.getBottom() - std::max (6.0f, slot.getHeight() * v)), 5.0f); }
            g.setColour (colours::ink); g.setFont (font (11.0f, true));
            g.drawText (kKeyNames[(size_t) k], slot.withY (186.0f).withHeight (16.0f).expanded (3.0f, 0.0f), juce::Justification::centred, false);
        }
    }

    // The answer
    drawCard (g, { 0.0f, 276.0f, (float) w, 200.0f }, colours::yellow);
    const int tw = w - 270;
    title ("Your key", 18, 286, 200);
    if (guess.ok)
    {
        const bool enough = from == From::beat || ear.seconds() >= KeyEar::kEnough, sure = enough && guess.lead > 0.1f;
        g.setColour (colours::ink); g.setFont (font (46.0f, true)); g.drawFittedText (lab::keyName (guess.key, guess.minor), 18, 312, tw, 56, juce::Justification::left, 1, 0.8f);
        g.setFont (font (16.0f, true)); g.drawText (sure ? "I am sure." : enough ? "This is my best guess." : "My first guess. Keep singing.", 18, 372, tw, 22, juce::Justification::left);
        juce::String more = "Same notes as " + twinOf (guess) + ", so both sound right.";
        if (from == From::beat && std::abs (guess.cents) > 25.0f) more << " This beat is tuned a bit " << (guess.cents > 0 ? "high" : "low") << ", so autotune can sound slightly off.";
        g.setFont (font (14.5f)); g.drawFittedText (more, 18, 398, tw, 60, juce::Justification::topLeft, 3, 1.0f);
        if (chosen.isNotEmpty()) { g.setFont (font (15.0f, true)); g.drawFittedText ("Set to " + chosen + ".", w - 232, 420, 210, 36, juce::Justification::centred, 2, 0.9f); }
    }
    else
    {
        g.setColour (colours::ink); g.setFont (font (18.0f));
        g.drawFittedText (busy ? "One moment." : problem.isNotEmpty() ? problem : ear.listening() ? "Listening." : "Drop your beat or sing, and the answer shows up here.", 18, 320, w - 50, 60, juce::Justification::topLeft, 2, 1.0f);
    }

    // Key Buddy
    drawCard (g, { 0.0f, 486.0f, (float) w, (float) (h - 486) });
    title ("Key Buddy", 18, 496, 200);
    words (buddy.ok ? "Key Buddy heard " + lab::keyName (buddy.key, buddy.minor) + " in your beat" + (buddy.minutesAgo < 2 ? juce::String (" just now.") : buddy.minutesAgo < 90 ? " " + juce::String (buddy.minutesAgo) + " minutes ago." : " " + juce::String (buddy.minutesAgo / 60) + " hours ago.")
                    : juce::String ("Put the Key Buddy plugin on your beat and press play. What it hears shows up here too."), 18, 522, w - 270, 40);
}
} // namespace msg::vocal
