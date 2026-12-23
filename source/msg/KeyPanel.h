#pragma once
#include "msg/Unlock.h"

namespace msg
{
// The window where you type your key. It lies on top of the plugin until you close it.
class KeyPanel : public juce::Component, private juce::Timer
{
public:
    KeyPanel()
    {
        for (auto* b : { &unlockIt, &paste, &buy, &close, &freeUp }) addAndMakeVisible (b);
        addAndMakeVisible (box);
        addAndMakeVisible (small);
        box.setFont (font (20.0f)); box.setJustification (juce::Justification::centredLeft); box.setIndents (12, 0);
        box.setColour (juce::TextEditor::backgroundColourId, juce::Colours::white); box.setColour (juce::TextEditor::textColourId, juce::Colours::black);
        box.setColour (juce::TextEditor::outlineColourId, juce::Colours::black); box.setColour (juce::TextEditor::focusedOutlineColourId, juce::Colours::black);
        box.setInputRestrictions (100);
        box.onReturnKey = [this] { unlockIt.triggerClick(); };
        paste.onClick = [this] { box.setText (juce::SystemClipboard::getTextFromClipboard().trim()); };
        unlockIt.onClick = [this] { const auto key = box.getText(); run ([key] { return unlock::enter (key); }); };
        freeUp.onClick = [this] { if (! sure) { sure = true; words = "This computer will need the key again. Press it once more if you are sure."; refresh(); return; } run ([] { return unlock::leave(); }); };
        buy.onClick = [] { juce::URL (unlock::shop().page).launchInDefaultBrowser(); };
        close.onClick = [this] { shut(); };
        small.onClick = [this] { show(); };
        paste.setTooltip ("Puts in what you copied.");
        small.setTooltip ("Put in your key.");
        freeUp.setTooltip ("Takes your key off this computer, so you can use it on another one.");
        box.setText (unlock::savedKey(), false);
        if (unlock::checkIsDue()) pool.addJob ([] { unlock::checkAgain(); });
        // Every plugin asks once, not each time you open its window.
        static bool asked = false;
        full = ! unlock::unlocked() && ! asked; asked = true;
        setInterceptsMouseClicks (true, true);
        refresh();
        startTimerHz (2);
    }
    ~KeyPanel() override { stopTimer(); pool.removeAllJobs (true, 30000); }

    void show() { full = true; sure = false; words.clear(); refresh(); }
    void shut() { full = false; sure = false; refresh(); }
    bool isFull() const { return full; }
    bool isBusy() const { return busy; }
    juce::String getWords() const { return words; }
    void type (const juce::String& s) { box.setText (s); }
    void pressUnlock() { unlockIt.onClick(); }
    void pressFreeUp() { freeUp.onClick(); }

    bool hitTest (int x, int y) override { return full || (small.isVisible() && small.getBounds().contains (x, y)); }

    void resized() override
    {
        const auto c = card();
        small.setBounds (8, 82, 112, 26);      // the corner above the big knob
        box.setBounds (c.getX() + 30, c.getY() + 150, c.getWidth() - 190, 44);
        paste.setBounds (box.getRight() + 10, box.getY(), 120, 44);
        const int w = (c.getWidth() - 80) / 3, y = c.getBottom() - 78;
        unlockIt.setBounds (c.getX() + 30, y, w, 48);
        buy.setBounds (unlockIt.getRight() + 10, y, w, 48);
        close.setBounds (buy.getRight() + 10, y, w, 48);
        freeUp.setBounds (c.getX() + 30, y, w * 2 + 10, 48);
    }

    void paint (juce::Graphics& g) override
    {
        if (! full) return;
        g.fillAll (colours::ink.withAlpha (0.75f));
        const auto c = card();
        drawCard (g, c.toFloat());
        const bool open = unlock::unlocked();
        const int x = c.getX() + 30, w = c.getWidth() - 60;
        g.setColour (colours::ink); g.setFont (font (30.0f, true));
        g.drawText (open ? "MSG is unlocked" : "Put in your key", x, c.getY() + 24, w, 38, juce::Justification::left);
        g.setColour (colours::mute); g.setFont (font (17.0f));
        g.drawFittedText (open ? "Every MSG plugin on this computer works. You do not need internet."
                               : "It is in the email you got when you bought MSG. You do this once, and it unlocks every MSG plugin. You need internet for this one step.",
                          x, c.getY() + 68, w, 66, juce::Justification::topLeft, 3, 1.0f);
        const auto say = busy ? juce::String ("One moment.") : words.isNotEmpty() ? words : open ? juce::String() : juce::String ("No key yet? You can try everything. The sound goes quiet for a moment once a minute.");
        g.setColour (colours::ink); g.setFont (font (17.0f, words.isNotEmpty()));
        g.drawFittedText (say, x, c.getY() + 206, w, 62, juce::Justification::centredLeft, 3, 1.0f);
    }

private:
    juce::Rectangle<int> card() const { return getLocalBounds().withSizeKeepingCentre (680, 370); }

    void run (std::function<unlock::Answer()> job)
    {
        if (busy) return;
        busy = true; sure = false; refresh();
        pool.addJob ([job, safe = juce::Component::SafePointer<KeyPanel> (this)]
        {
            const auto a = job();
            juce::MessageManager::callAsync ([safe, a] { if (safe != nullptr) { safe->busy = false; safe->words = a.words; safe->refresh(); } });
        });
    }

    void timerCallback() override { if (unlock::unlocked() != was) refresh(); }

    void refresh()
    {
        const bool open = was = unlock::unlocked();
        box.setVisible (full && ! open); paste.setVisible (full && ! open); unlockIt.setVisible (full && ! open);
        buy.setVisible (full && ! open && unlock::shop().page.isNotEmpty());
        freeUp.setVisible (full && open); close.setVisible (full);
        close.setButtonText (open ? "Close" : "Try it first");
        small.setVisible (! full && ! open);
        for (auto* b : { &unlockIt, &paste, &freeUp }) b->setEnabled (! busy);
        repaint();
    }

    juce::TextEditor box;
    juce::TextButton unlockIt { "Unlock" }, paste { "Paste" }, buy { "Buy a key" }, close { "Try it first" }, freeUp { "Free up this computer" }, small { "Add your key" };
    juce::ThreadPool pool { 1 };
    juce::String words;
    bool full = false, busy = false, sure = false, was = false;
};
} // namespace msg
