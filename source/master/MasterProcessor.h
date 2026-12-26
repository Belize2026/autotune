#pragma once
#include "msg/GlideFilter.h"
#include "msg/Safe.h"
#include "msg/Unlock.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "master/Link.h"
#include "master/MasterParams.h"
#include "msg/AutoEQ.h"
#include "msg/EQ.h"
#include "msg/MsgDSP.h"

// Master Enhancer: Auto EQ, EQ, stem tools, low end, glue, hype, width, warmth and loudness.
// Works on a full mix or on a single stem (vocals, drums, 808, music, adlibs).
class MasterProcessor : public juce::AudioProcessor, private juce::Timer
{
public:
    MasterProcessor();
    ~MasterProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Master Enhancer"; }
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

    // The target the Auto EQ aims for, from the genre and the track type.
    msg::Curve currentTarget() const;

    juce::AudioProcessorValueTreeState apvts;
    msg::unlock::Lock lock;
    msg::AutoEQ autoEq;
    msg::LoudnessMeter meter;
    msg::eq::SpectrumTap spectrum;
    std::atomic<bool> relearnRequest { false }, resetMeterRequest { false };
    std::atomic<float> sidechainLevel { 0.0f }, roomReduction { 0.0f };
    double getSampleRateForUi() const { return sr; }

    // Quick setup
    void applyMagic (int genre, int track);
    std::atomic<bool> setupDone { false };      // false only for a brand new copy
    juce::String magicNote;                     // what the last quick setup did (message thread only)
    int magicGenre = -1, magicTrack = -1;       // the answers it was given

    // Link
    int linkSlot() const { return slot; }
    int linkGroup() const;
    int trackType() const;
    int genreIndex() const;
    void linkTick();                            // runs 4 times a second on the message thread
    // Balances the linked stems against the vocals. Returns how many were changed,
    // 0 if there is nothing to balance yet, or -1 if no vocals are linked.
    int balanceStems();
    std::atomic<float> linkedLevel { -1.0f };   // what Make room hears from a linked track, -1 if none

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void processChunk (float* l, float* r, const float* sc, int n, long long position);
    void timerCallback() override { linkTick(); }
    void publish();
    void updateStemFilters (const float* st);

    int currentProgram = 0;
    msg::HeldParams held;       // what the pointers below read
    msg::Smoother jumps;
    std::atomic<float>* amountParam = nullptr;
    std::atomic<float>* genreParam = nullptr;
    std::atomic<float>* trackParam = nullptr;
    std::array<std::atomic<float>*, msg::master::kKnobs.size()> knobParams {};
    std::array<std::atomic<float>*, msg::master::kStemKnobs.size()> stemParams {};
    std::atomic<float>* roomBandParam = nullptr;
    std::atomic<float>* holdParam = nullptr;
    std::atomic<float>* ceilingParam = nullptr;
    std::atomic<float>* monoParam = nullptr;
    std::atomic<float>* outputParam = nullptr;
    std::atomic<float>* linkParam = nullptr;
    std::atomic<float>* followParam = nullptr;
    std::atomic<float>* trimParam = nullptr;
    int slot = -1;
    msg::Envelope pubEnv, pubLowEnv;
    msg::GlideFilter pubLp;

    double sr = 44100.0;
    int maxChunk = 512;

    using Filter = msg::GlideFilter;
    using Coefs = juce::dsp::IIR::ArrayCoefficients<float>;

    msg::AutoEqFilters autoFilters;
    msg::eq::ParamEQ eq;

    // Stem tools
    msg::Envelope scEnv, mudEnv, fullEnv;
    Filter roomBand[2], mudBand[2], liftMid, bassShelf[2], airShelf[2], phoneLp, phoneHp, phoneTop;
    juce::dsp::LinkwitzRileyFilter<float> roomLow;
    msg::TransientShaper shaper;
    std::array<float, msg::master::kStemKnobs.size()> lastStem {};
    bool stemReady = false;
    std::vector<float> sidechain;

    Filter subL, subR;
    float lastLowEnd = -1.0f;
    juce::dsp::LinkwitzRileyFilter<float> sideSplit, midAllpass;

    msg::Compressor glue;
    float lastGlue = -1.0f;

    juce::dsp::LinkwitzRileyFilter<float> hLow, hHigh, hAllpass; // 2 channels each
    std::array<msg::Envelope, 3> hypeEnv;

    juce::dsp::Oversampling<float> oversampler { 2, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true };
    msg::LookaheadLimiter limiter;

    juce::SmoothedValue<float> sWidth, sLowEnd, sHype, sWarmth, sDrive, sOut, sPhone, sTrim;
    bool smoothersPrimed = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MasterProcessor)
};
