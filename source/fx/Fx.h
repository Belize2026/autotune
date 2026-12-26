#pragma once
#include "msg/Safe.h"
#include "msg/Unlock.h"
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include "msg/MsgDSP.h"

// The shared base for the smaller MSG plugins.
// Each plugin is one header in source/plugins: a list of controls, some presets, and an Engine that makes the sound.
namespace msg::fx
{
struct Param
{
    const char* id;
    const char* name;
    const char* description;
    float minValue = 0.0f, maxValue = 100.0f, defaultValue = 0.0f;
    const char* unit = "";                 // "", "%", "dB", "Hz", "ms", "st"
    std::vector<const char*> choices {};   // a list instead of a knob. { "Off", "On" } makes a button.
    int tab = 0;
};

// A list or an on/off button.
inline Param choice (const char* id, const char* name, const char* description, std::vector<const char*> choices, int defaultIndex = 0, int tab = 0)
{
    return { id, name, description, 0.0f, (float) choices.size() - 1.0f, (float) defaultIndex, "", choices, tab };
}
inline Param onOff (const char* id, const char* name, const char* description, bool on = false, int tab = 0)
{
    return choice (id, name, description, { "Off", "On" }, on ? 1 : 0, tab);
}

struct Preset
{
    const char* name;
    const char* description;
    std::vector<std::pair<const char*, float>> settings;
};

struct Info
{
    const char* name;            // product name
    const char* tagline;         // what it does, in one or two short sentences
    std::vector<Param> params;   // the first one is the big knob
    std::vector<Preset> presets;
    std::vector<const char*> tabs { "Controls" };
    bool instrument = false;     // played with notes, has no audio input
    int mix = 1;                 // 0: none. 1: adds a Mix knob. 2: the big knob is the mix.
    int extraHeight = 0;         // room for the engine's own picture or editor above the controls
    int extraTab = 0;            // the tab that shows it
    bool surprise = true;        // shows the "Surprise me" button
    int width = 1100;            // how wide the window is
};

struct Transport
{
    double bpm = 120.0, ppq = 0.0, beatsPerSample = 0.0;   // ppq counts beats
    bool playing = false;
    double seconds = 0.0;        // where the song is, in seconds from its start
};

class FxProcessor;

// The part that makes the sound. process() gets at most 32 samples at a time, with the knobs already smoothed.
class Engine
{
public:
    static constexpr int kChunk = 32;
    virtual ~Engine() = default;
    virtual void prepare (double sampleRate) = 0;
    virtual void process (float* left, float* right, int n, const float* values, const Transport& t) = 0;
    virtual int latency() const { return 0; }
    // How many dB louder than your own sound this effect is with these knobs. Only the effect is turned down by that
    // much, so "on" is not simply louder than "off", and turned all the way down it is exactly your own sound.
    virtual float louder (const float* /*values*/) const { return 0.0f; }
    // Notes, for instruments. Called between chunks.
    virtual void noteOn (int /*note*/, float /*velocity*/) {}
    virtual void noteOff (int /*note*/) {}
    virtual void pitchBend (float /*semitones*/) {}
    virtual void allNotesOff() {}
    // Anything that is not a knob, such as a drawn pattern. Called on the message thread.
    virtual void save (juce::ValueTree&) {}
    virtual void load (const juce::ValueTree&) {}
    virtual void presetChosen (int /*index*/) {}
    virtual bool belongsToSong (const juce::String& /*id*/) const { return false; }     // presets leave these controls alone
    virtual void surprise (juce::Random&) {}
    // The picture in the left panel. Return false to show the normal wave.
    virtual bool draw (juce::Graphics&, juce::Rectangle<float>) { return false; }
    // The engine's own editor, above the controls.
    virtual std::unique_ptr<juce::Component> createExtra (FxProcessor&) { return nullptr; }

    double sr = 44100.0;
    std::atomic<bool> exporting { false };      // true while the DAW is saving the song to a file
};

class FxProcessor : public juce::AudioProcessor
{
public:
    FxProcessor (const Info&, std::unique_ptr<Engine>);

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;
    bool isBusesLayoutSupported (const BusesLayout&) const override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return info.name; }
    bool acceptsMidi() const override { return info.instrument; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }
    int getNumPrograms() override { return (int) info.presets.size(); }
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    void surpriseMe();
    int indexOf (const juce::String& id) const;

    // Strings: another MSG plugin can move a knob here. See fx/Strings.h.
    // The slots are the controls in order, then Mix, then Output.
    struct Tie { std::atomic<int> string { -1 }; std::atomic<float> reach { 0.5f }, shown { 0.0f }; };
    int numSlots() const { return (int) info.params.size() + 2; }
    int slotOf (const juce::String& id) const;
    juce::RangedAudioParameter* parameterOf (int slot) const { return knobs[(size_t) slot]; }
    bool canTie (int slot) const { return slot >= 0 && slot < numSlots() && knobs[(size_t) slot] != nullptr && ties != nullptr && ! isList[(size_t) slot]; }
    void tie (int slot, int string, float reach);      // string -1 unties it. reach goes from -1 to 1.
    Tie& tieOf (int slot) { return ties[(size_t) slot]; }

    const Info& info;
    std::unique_ptr<Engine> engine;
    juce::AudioProcessorValueTreeState apvts;
    msg::unlock::Lock lock;
    juce::MidiKeyboardState keyboard;   // the on-screen keys

    // For the picture: a short history of the output.
    static constexpr int kScope = 1024;
    std::array<std::atomic<float>, kScope> scope {};
    std::atomic<int> scopePos { 0 };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout (const Info&);

    std::vector<std::atomic<float>*> raw;
    std::vector<float> smooth;
    std::vector<bool> stepped, isList;
    std::vector<juce::RangedAudioParameter*> knobs;
    std::unique_ptr<Tie[]> ties;
    std::atomic<bool> anyTied { false };
    std::atomic<float>*mixParam = nullptr, *outParam = nullptr;
    float evenNow = 1.0f, mixNow = 1.0f, outNow = 1.0f, smoothing = 0.05f, smoothingQuick = 0.2f;
    bool primed = false;
    double freePpq = 0.0;
    Smoother smoother;
    float dcIn[2] {}, dcOut[2] {}, dcKeep = 0.999f;
    int healWait = 0;
    // A preset, or a list, changes in a tiny quiet moment: 5 ms down, the change, 10 ms up.
    bool dipping (const float* wanted, bool pulled);
    std::vector<float> wants;
    std::atomic<int> presetStarted { 0 }, presetDone { 0 };
    int presetSeen = 0;
    float dip = 1.0f, dipDown = 0.1f, dipUp = 0.05f, lately = 0.0f;
    std::vector<float> dry[2];
    int dryPos = 0, scopeCount = 0;
    float scopePeak = 0.0f;
    int currentProgram = 0;
};

// Every parameter as it should be shown.
juce::String showValue (const Param&, float value);
} // namespace msg::fx
