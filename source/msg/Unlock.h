#pragma once
#include <atomic>
#include <juce_audio_processors/juce_audio_processors.h>

// The product key. One key, typed once, unlocks every plugin in the pack on this computer.
// It is switched off when the build has no shop secret, so our own copies never ask for a key.
namespace msg::unlock
{
constexpr int kComputers = 3;               // how many computers one key works on
constexpr int kCheckDays = 14;              // how often we ask the shop if the key is still good

struct Shop
{
    juce::String secret, page, server { "https://payhip.com/api/v2/license/" };
    juce::File file;                        // where the key is saved
    juce::String computer;                  // makes a copied key file useless on another computer. Never sent anywhere.
};
Shop& shop();                               // the tests change this

bool needsKey();                            // false in our own builds
bool unlocked();                            // safe on the sound thread
void look();                                // reads the saved file again
juce::String savedKey();                    // for the text box, also when it belongs to another computer
bool checkIsDue();

struct Answer { bool ok = false; juce::String words; };
// These three talk to the shop. They can take some seconds, so never call them on the screen or sound thread.
Answer enter (const juce::String& key);     // unlocks this computer
Answer leave();                             // gives this computer's place back
void checkAgain();                          // locks only if the shop clearly says the key was switched off

//==============================================================================
// Without a key everything works, but the sound goes quiet for a moment once a minute.
class Lock : private juce::Timer
{
public:
    static constexpr double kEvery = 60.0, kQuietFrom = 57.0, kQuietTo = 58.5;

    Lock();
    ~Lock() override { stopTimer(); }

    // Put one of these at the top of processBlock. It does its work when the block is done.
    struct Quiet
    {
        Quiet (Lock& l, juce::AudioBuffer<float>& b, juce::AudioProcessor& p) : lock (l), buffer (b), proc (p) {}
        ~Quiet() { if (lock.active) lock.process (buffer, proc); }
        Lock& lock; juce::AudioBuffer<float>& buffer; juce::AudioProcessor& proc;
        JUCE_DECLARE_NON_COPYABLE (Quiet)
    };

private:
    void timerCallback() override;
    void process (juce::AudioBuffer<float>&, juce::AudioProcessor&);

    const bool active;
    double clock = 0.0;
    float gain = 1.0f;
};
} // namespace msg::unlock
