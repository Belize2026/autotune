#pragma once
#include "msg/GlideFilter.h"
#include "msg/Safe.h"
#include "msg/Unlock.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

#include "dsp/PitchDetector.h"
#include "dsp/PitchShifter.h"
#include "doubler/Capture.h"
#include "doubler/DoublerParams.h"
#include "msg/MsgDSP.h"

// MSG Doubler: makes a realistic double of your vocal. Use it on a copy of your vocal track,
// or record the double to a file and drag it into its own track.
class DoublerProcessor : public juce::AudioProcessor
{
public:
    DoublerProcessor();
    ~DoublerProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "MSG Doubler"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.1; }

    int getNumPrograms() override { return (int) msg::doubler::kPresets.size(); }
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // A new random take: the double drifts in a different way.
    void newTake();
    int getTakeNumber() const { return take.load(); }

    juce::AudioProcessorValueTreeState apvts;
    msg::unlock::Lock lock;
    msg::doubler::Capture capture;
    std::atomic<float> outputLevel { 0.0f };
    double getSampleRateForUi() const { return sr; }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void reseed();

    struct Voice
    {
        msg::PitchShifter shifter;
        double timing = 0.0, timingTarget = 0.0, cents = 0.0, centsTarget = 0.0;
        int untilNewTarget = 0;
        float panL = 0.0f, panR = 0.0f, wantL = 0.0f, wantR = 0.0f;
        int waking = 0;        // a copy that comes back waits until it holds new sound
        juce::Random rng;
    };

    int currentProgram = 0;
    std::atomic<int> take { 1 };
    std::atomic<bool> reseedRequest { true };

    float processChunk (float* L, float* R, float* onlyL, float* onlyR, int n, bool stereoIn);
    msg::HeldParams held;       // what the pointers below read
    msg::Smoother jumps;
    std::atomic<float>* levelParam = nullptr;
    std::atomic<float>* voicesParam = nullptr;
    std::atomic<float>* octaveParam = nullptr;
    std::atomic<float>* listenParam = nullptr;
    std::array<std::atomic<float>*, msg::doubler::kKnobs.size()> knobParams {};

    double sr = 44100.0;
    std::vector<float> history;     // input history for the timing drift
    int historyMask = 0, historyPos = 0;
    double baseDelay = 0.0;         // the double wanders around this delay
    int latency = 0;

    std::array<Voice, 4> voices;
    double driftNow = -1.0;
    hardtune::PitchDetector detector;
    int detectionHop = 144, sinceDetection = 0;
    double period = 0.0;

    hardtune::PitchShifter octaveShifter;
    msg::FixedDelay octavePad, dryDelay;

    msg::Envelope whisperEnv;
    juce::dsp::IIR::Filter<float> whisperHp, whisperLp, whisperBand;
    juce::Random noise { 4242 };

    msg::GlideFilter lowCut[2], toneLow[2], toneHigh[2];
    float lastLowCut = -1.0f, lastTone = -2.0f;
    juce::SmoothedValue<float> sLevel, sOct, sWhisper;
    bool smoothersPrimed = false;
    std::vector<float> capL, capR; // the double on its own, for recording

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DoublerProcessor)
};
