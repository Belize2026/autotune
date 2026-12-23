#pragma once
#include "fx/Parts.h"
#include "lab/SongFacts.h"
#include "msg/HeardKey.h"
#include "msg/Theme.h"
#include "vocal/KeyEar.h"
#include "vocal/VocalParams.h"

// Find my key: works out the key of your song and sets the autotune for you.
// It listens to a beat you drop in, or to the notes you sing.
namespace msg::vocal
{
class KeyFinder : public juce::Component, public juce::FileDragAndDropTarget, private juce::Timer
{
public:
    KeyFinder (juce::AudioProcessorValueTreeState&, KeyEar&);
    ~KeyFinder() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void visibilityChanged() override;

    bool isInterestedInFileDrag (const juce::StringArray& f) override { return f.size() == 1 && fx::isSoundFile (f[0]); }
    void fileDragEnter (const juce::StringArray&, int, int) override { over = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override { over = false; repaint(); }
    void filesDropped (const juce::StringArray& f, int, int) override { over = false; read (juce::File (f[0])); }

    // Reads a beat in the background. The answer shows up in the window.
    void read (const juce::File&);
    struct Reading { bool opened = false; lab::KeyGuess guess; };
    static Reading readBeat (const juce::File&);          // slow
    void show (const juce::String& name, const Reading&);
    bool isReading() const { return busy; }
    const lab::KeyGuess& answer() const { return guess; }
    void choose (int key, bool minor);        // sets Key and Scale
    void refresh();
    void listen (bool);

    std::function<void()> onClose;

private:
    enum class From { nothing, beat, voice };
    void timerCallback() override { refresh(); }

    juce::AudioProcessorValueTreeState& state;
    KeyEar& ear;
    juce::TextButton close { "Close" }, open { "Open a beat" }, sing { "Listen to me" }, use { "Use this" }, useNext { "Try this" }, useBuddy { "Use it" };
    std::unique_ptr<juce::FileChooser> chooser;
    juce::ThreadPool pool { 1 };
    lab::KeyGuess guess;
    heardkey::Note buddy;
    From from = From::nothing;
    juce::String fileName, problem, chosen;
    bool busy = false, over = false;
    int ticks = 0;
};
} // namespace msg::vocal
