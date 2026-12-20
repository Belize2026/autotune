#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "master/MasterDSP.h"
#include "master/MasterParams.h"
#include "msg/MsgDSP.h"

// MSG Master: Auto EQ, low end, glue, hype, width, warmth and loudness for the whole song.
class MasterProcessor : public juce::AudioProcessor
{
public:
    MasterProcessor();
    ~MasterProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "MSG Master"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return (int) msg::master::kPresets.size(); }
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;
    msg::master::AutoEQ autoEq;
    msg::master::LoudnessMeter meter;
    std::atomic<bool> relearnRequest { false }, resetMeterRequest { false };
    double getSampleRateForUi() const { return sr; }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void processChunk (float* l, float* r, int n, bool stereoIn);
    void updateEqFilters();

    int currentProgram = 0;
    std::atomic<float>* amountParam = nullptr;
    std::atomic<float>* genreParam = nullptr;
    std::array<std::atomic<float>*, msg::master::kKnobs.size()> knobParams {};
    std::atomic<float>* holdParam = nullptr;
    std::atomic<float>* ceilingParam = nullptr;
    std::atomic<float>* monoParam = nullptr;
    std::atomic<float>* outputParam = nullptr;

    double sr = 44100.0;
    int maxChunk = 512;

    using Filter = juce::dsp::IIR::Filter<float>;
    using Coefs = juce::dsp::IIR::ArrayCoefficients<float>;

    std::array<Filter, msg::master::kNumBands> eqL, eqR;
    std::array<float, msg::master::kNumBands> eqShown {};

    Filter subL, subR;
    float lastLowEnd = -1.0f;
    juce::dsp::LinkwitzRileyFilter<float> sideSplit, midAllpass;

    msg::Compressor glue;
    float lastGlue = -1.0f;

    juce::dsp::LinkwitzRileyFilter<float> hLow, hHigh, hAllpass; // 2 channels each
    std::array<msg::Envelope, 3> hypeEnv;

    juce::dsp::Oversampling<float> oversampler { 2, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true };
    msg::LookaheadLimiter limiter;

    juce::SmoothedValue<float> sWidth, sLowEnd, sHype, sWarmth, sDrive, sOut;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MasterProcessor)
};
