#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

#include "dsp/FormantShifter.h"
#include "dsp/PitchDetector.h"
#include "dsp/PitchShifter.h"
#include "dsp/Quantizer.h"
#include "msg/MsgDSP.h"
#include "vocal/VocalParams.h"
#include "vocal/VocalPresets.h"

// MSG: autotune + vocal finisher + effects, in one plugin.
class VocalProcessor : public juce::AudioProcessor
{
public:
    VocalProcessor();
    ~VocalProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "MSG"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 4.0; }

    int getNumPrograms() override { return (int) msg::vocal::kPresets.size(); }
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

    // Live readout for the window (0 = no pitch right now).
    std::atomic<float> detectedHz { 0.0f };
    std::atomic<float> targetHz { 0.0f };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void updateFilters (const float* v);
    void processChunk (const float* inL, const float* inR, float* outL, float* outR, int n);
    void runDetection();
    float tuneSample (float x, bool on, float formantSemis, const int* harmChoice, const float* harmMix);

    int currentProgram = 0;

    // parameters
    std::atomic<float>* tuneOnParam = nullptr;
    std::atomic<float>* keyParam = nullptr;
    std::atomic<float>* scaleParam = nullptr;
    std::atomic<float>* cronkParam = nullptr;
    std::atomic<float>* formantParam = nullptr;
    std::array<std::atomic<float>*, msg::vocal::kNumHarmonies> harmParams {}, harmMixParams {};
    std::atomic<float>* amountParam = nullptr;
    std::array<std::atomic<float>*, msg::vocal::kVocal.size()> vocalParams {};
    std::array<std::atomic<float>*, msg::vocal::kFx.size()> fxParams {};
    std::atomic<float>* echoTimeParam = nullptr;
    std::atomic<float>* outputParam = nullptr;

    double sr = 44100.0;
    int maxChunk = 512;

    using Filter = juce::dsp::IIR::Filter<float>;
    using Coefs = juce::dsp::IIR::ArrayCoefficients<float>;

    // Auto level
    msg::Envelope agcEnv;
    float agcDb = 0.0f;

    Filter hp1, hp2, mud, box;

    // ---- Autotune (the AUTISMIDOL AUTOTUNE engine) ----
    hardtune::PitchDetector detector;
    hardtune::Quantizer quantizer;
    hardtune::PitchShifter shifter;
    hardtune::PitchShifter harmonyShifters[msg::vocal::kNumHarmonies];
    hardtune::FormantShifter formantShifter;
    int detectionHop = 144, sinceDetection = 0;
    double currentRatio = 1.0, lastTargetHz = 0.0;
    int currentNote = -1, pendingNote = -1, pendingCount = 0;
    int lastKey = -1, lastScale = -1;
    // Keeps total delay the same whatever the Cronk setting, so the vocal stays in time.
    std::vector<float> pad;
    int padPos = 0, maxTuneLatency = 0;

    // ---- Vocal ----
    msg::Compressor punch;
    juce::dsp::LinkwitzRileyFilter<float> deessSplit;
    msg::Envelope hfEnv, fullEnv;
    juce::dsp::Oversampling<float> oversampler { 1, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true };
    Filter buzzHp, buzzLp, buzzPost;
    Filter radioHp1, radioHp2, radioLp1, radioLp2, radioPeak;
    juce::dsp::LinkwitzRileyFilter<float> xLow, xHigh, xAllpass;
    std::array<msg::Envelope, 3> bandEnv;
    Filter presence, airShelf;

    // ---- Effects ----
    Filter doublesHp;
    msg::PitchShifter doubleL, doubleR;
    msg::PingPongDelay echo;
    msg::FixedDelay preDelay;
    Filter spaceHp;
    juce::Reverb reverb;
    msg::LookaheadLimiter limiter;

    juce::SmoothedValue<float> sDoubles, sEcho, sSpace, sOut, sGrit, sBuzz, sSquash;
    juce::AudioBuffer<float> mono, wide, verb;

    std::array<float, msg::vocal::kVocal.size()> lastV {};
    bool filtersReady = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VocalProcessor)
};
