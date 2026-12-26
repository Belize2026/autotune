#pragma once
#include "msg/GlideFilter.h"
#include "msg/Safe.h"
#include "msg/Unlock.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "bass/BassDSP.h"
#include "bass/BassParams.h"
#include "msg/EQ.h"
#include "msg/MsgDSP.h"

// Bass Enhancer: makes an 808 or bass deeper, louder, crunchier and easier to hear on small speakers.
class BassProcessor : public juce::AudioProcessor
{
public:
    BassProcessor();
    ~BassProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Bass Enhancer"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return (int) msg::bass::kPresets.size(); }
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;
    msg::unlock::Lock lock;
    msg::eq::SpectrumTap spectrum;
    std::atomic<float> noteHz { 0.0f };          // the note being played, 0 if none
    std::atomic<float> phoneShareDb { -100.0f }; // how loud the part a phone can play is, next to the whole bass
    std::atomic<float> sidechainLevel { 0.0f }, duckDb { 0.0f };
    double getSampleRateForUi() const { return sr; }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void processChunk (float* l, float* r, const float* sc, int n, double ppqStart);

    int currentProgram = 0;
    msg::HeldParams held;       // what the pointers below read
    msg::Smoother jumps;
    std::atomic<float>* amountParam = nullptr;
    std::array<std::atomic<float>*, msg::bass::kKnobs.size()> knobParams {};
    std::atomic<float>* duckParam = nullptr;
    std::atomic<float>* duckSpeedParam = nullptr;
    std::atomic<float>* duckWhereParam = nullptr;
    std::atomic<float>* pumpParam = nullptr;
    std::atomic<float>* pumpLengthParam = nullptr;
    std::atomic<float>* pumpRateParam = nullptr;
    std::atomic<float>* phoneCheckParam = nullptr;
    std::atomic<float>* outputParam = nullptr;

    double sr = 44100.0, bpm = 120.0, beatsPerSample = 0.0, freePpq = 0.0;
    int maxChunk = 512, driveLatency = 0;
    std::vector<float> sidechain;

    using Filter = msg::GlideFilter;
    using Coefs = juce::dsp::IIR::ArrayCoefficients<float>;

    msg::bass::BassTracker tracker;
    float followHz = 55.0f;
    int filterCount = 0;

    Filter rumble[2], mud[2], toneShelf[2];
    float lastClean = -1.0f, lastTone = -2.0f;
    msg::bass::NoteLength noteLength;
    msg::TransientShaper shaper;
    msg::Compressor even;
    msg::eq::ParamEQ eq;
    msg::bass::MovingFilter weight[2];
    msg::bass::OctaveDown octave;
    juce::dsp::LinkwitzRileyFilter<float> sideSplit, midAllpass;
    msg::FixedDelay widthDelay;
    Filter widthHp;

    // Distortion runs at double rate so it does not add harsh digital noise.
    juce::dsp::Oversampling<float> oversampler { 2, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true };
    msg::Envelope driveEnv;
    Filter phoneLp, phoneHp, phoneTop, growlHp, growlHp2, growlTop;

    msg::Envelope kickEnv, duckEnv;
    float lastDuckSpeed = -1.0f;
    juce::dsp::LinkwitzRileyFilter<float> duckSplit;
    msg::bass::Pump pump;
    Filter smallHp, wholeHp, checkHp1, checkHp2;
    msg::Envelope smallEnv, wholeEnv;
    msg::LookaheadLimiter limiter;

    juce::SmoothedValue<float> sWeight, sSub, sPhone, sGrowl, sClip, sTight, sWidth, sDuck, sPump, sOut, sCheck;
    std::array<juce::SmoothedValue<float>*, 11> smoothers { &sWeight, &sSub, &sPhone, &sGrowl, &sClip, &sTight, &sWidth,
                                                            &sDuck, &sPump, &sOut, &sCheck };
    bool smoothersPrimed = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BassProcessor)
};
