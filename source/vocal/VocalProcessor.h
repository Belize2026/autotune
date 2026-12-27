#pragma once
#include "msg/GlideFilter.h"
#include "msg/Safe.h"
#include "msg/Unlock.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

#include "dsp/FormantShifter.h"
#include "dsp/PitchDetector.h"
#include "NoteTrack.h"
#include "VoiceTuner.h"
#include "dsp/PitchShifter.h"
#include "dsp/Quantizer.h"
#include "msg/AutoEQ.h"
#include "msg/EQ.h"
#include "msg/Glitch.h"
#include "msg/MsgDSP.h"
#include "msg/VoxFx.h"
#include "fx/Tools.h"
#include "vocal/KeyEar.h"
#include "vocal/VocalParams.h"
#include "vocal/VocalPresets.h"

// MSG: autotune, EQ, the vocal chain, effects and glitch, in one plugin.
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
    double getTailLengthSeconds() const override { return 5.0; }

    int getNumPrograms() override { return (int) msg::vocal::kPresets.size(); }
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;
    msg::unlock::Lock lock;

    // Live readouts for the window.
    std::atomic<float> detectedHz { 0.0f };    // 0 = no pitch right now
    std::atomic<float> targetHz { 0.0f };
    std::atomic<bool> glitching { false };
    msg::vocal::KeyEar keyEar;                  // Find my key listens to your notes here
    msg::AutoEQ toneEq;                         // Tone match analysis and gains
    msg::eq::SpectrumTap spectrum;              // after the EQ, for the EQ picture
    double getSampleRateForUi() const { return sr; }

    // Parameters that presets leave alone, because they belong to your song or your mic.
    static bool presetLeavesAlone (const juce::String& id);

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void updateFilters (const float* v, float fxTone);
    void processChunk (const float* inL, const float* inR, float* outL, float* outR, int n, double ppqStart);
    msg::vocal::VoiceTuner::Plan planFor (double moment, bool on);
    void runDetection (bool tuneOn);
    double vibratoRatio();
    float tuneSample (float x, bool on, bool shifting, float formantSemis, const int* harmChoice, const float* harmMix);

    int currentProgram = 0;

    // parameters
    msg::HeldParams held;       // what the pointers below read
    msg::Smoother jumps;
    std::atomic<float>* tuneOnParam = nullptr;
    std::atomic<float>* keyParam = nullptr;
    std::atomic<float>* scaleParam = nullptr;
    std::atomic<float>* cronkParam = nullptr;
    std::atomic<float>* formantParam = nullptr;
    std::atomic<float>* transposeParam = nullptr;
    std::atomic<float>* speedParam = nullptr;
    std::atomic<float>* boostParam = nullptr;
    std::atomic<float>* melodyParam = nullptr;
    std::array<std::atomic<float>*, msg::vocal::kNumHarmonies> harmParams {}, harmMixParams {};
    std::atomic<float>* toneStyleParam = nullptr;
    std::atomic<float>* toneMatchParam = nullptr;
    std::atomic<float>* amountParam = nullptr;
    std::array<std::atomic<float>*, msg::vocal::kVocal.size()> vocalParams {};
    std::array<std::atomic<float>*, msg::vocal::kFx.size()> fxParams {};
    std::atomic<float>* echoTimeParam = nullptr;
    std::array<std::atomic<float>*, msg::vocal::kMoreFx.size()> moreFxParams {};
    std::atomic<float>* vocoderChordParam = nullptr;
    std::atomic<float>* motionRateParam = nullptr;
    std::atomic<float>* outputParam = nullptr;
    std::atomic<float>* glitchParam = nullptr;
    std::atomic<float>* glitchTypeParam = nullptr;
    std::atomic<float>* glitchRateParam = nullptr;
    std::atomic<float>* autoLenParam = nullptr;
    std::atomic<float>* chopRateParam = nullptr;
    std::array<std::atomic<float>*, msg::vocal::kGlitchKnobs.size()> glitchKnobParams {};

    double sr = 44100.0;
    int maxChunk = 512;

    // tempo and position
    double bpm = 120.0, beatsPerSample = 0.0, freePpq = 0.0;

    using Filter = msg::GlideFilter;
    using Coefs = juce::dsp::IIR::ArrayCoefficients<float>;

    // ---- Before the autotune ----
    msg::Gate gate;
    msg::Envelope agcEnv;
    float agcDb = 0.0f;
    Filter hp1, hp2, mud, box;

    // ---- Autotune (the AUTISMIDOL AUTOTUNE engine) ----
    hardtune::PitchDetector detector;
    hardtune::Quantizer quantizer;
    msg::vocal::VoiceTuner tuner;
    hardtune::PitchShifter harmonyShifters[msg::vocal::kNumHarmonies];
    // Ezempic boost: the same small throat on every note, a slim spot that follows the note, thin doubles.
    float boost = 0.0f, throat = 0.0f, slimHz = 250.0f;
    msg::fx::Filter slim, thinDoubles;
    int detectionHop = 144, sinceDetection = 0;
    double lastTargetHz = 0.0;
    int currentNote = -1;
    msg::vocal::NoteTrack notes;
    double vibratoNow = 1.0, heardSoFar = 0.0, lastPlan = 0.0;
    float pull = 0.0f;                  // how far the voice is moved now, in semitones
    int lastKey = -1, lastScale = -1;
    // Keeps total delay the same whatever the Cronk setting, so the vocal stays in time.
    // How much of the voice is hiss, and how loud it is, one reading back so it fits the pitch reading.
    float hissLow = 0.0f, hissAll = 0.0f, hissHigh = 0.0f, hissCoef = 0.3f, hissSlow = 0.004f, hissWas = 0.0f, loudWas = -100.0f;
    std::vector<float> pad;
    bool tuneReady = false;
    float tuneMix = 0.0f;
    std::array<float, msg::vocal::kNumHarmonies> harmGain {};
    int padPos = 0, maxTuneLatency = 0;
    bool smoothersPrimed = false;

    // ---- EQ ----
    msg::AutoEqFilters toneFilters;
    msg::eq::ParamEQ eq;

    // ---- Vocal ----
    Filter body, presence;
    msg::Compressor punch;
    juce::dsp::LinkwitzRileyFilter<float> deessSplit;
    msg::Envelope hfEnv, fullEnv;
    juce::dsp::Oversampling<float> oversampler { 1, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true };
    Filter buzzHp, buzzLp, buzzPost;
    float buzzEnv = 0.0f, buzzSung = 0.0f;
    bool singing = false;
    Filter radioHp1, radioHp2, radioLp1, radioLp2, radioPeak;
    juce::dsp::LinkwitzRileyFilter<float> xLow, xHigh, xAllpass;
    std::array<msg::Envelope, 3> bandEnv;
    Filter airShelf;

    // ---- Effects ----
    msg::Phaser phaser;
    msg::Chorus chorus;
    msg::FixedDelay widthDelay;
    Filter widthHp;
    Filter doublesHp;
    msg::PitchShifter doubleL, doubleR;
    Filter sendTone;
    msg::Envelope duckEnv;
    msg::PingPongDelay echo;
    msg::FixedDelay preDelay;
    Filter spaceHp;
    juce::Reverb reverb;

    // ---- More FX ----
    msg::Vocoder vocoder;
    msg::SubVoice subVoice;
    msg::RingMod ringMod;
    msg::Megaphone megaphone;
    msg::Whisper whisper;
    msg::Flanger flanger;
    msg::PitchShifter shimmerShift;
    Filter shimmerHp;
    msg::MovingLowPass sweepFilter;
    double vibPhase = 0.0;
    float vibDepth = 0.0f;

    // ---- Glitch ----
    msg::GlitchEngine glitch;
    msg::Chopper chopper;
    msg::Crusher crusher;
    msg::TapeWobble tape;
    juce::Random autoRng { 777 };
    long long lastAutoIndex = -1;
    bool autoActive = false;

    msg::LookaheadLimiter limiter;

    juce::SmoothedValue<float> sDoubles, sEcho, sSpace, sOut, sGrit, sBuzz, sSquash, sChorus, sPhaser, sWidth;
    juce::SmoothedValue<float> sVocoder, sSub, sShimmer, sFlanger, sRing, sMega, sWhisper, sTrem, sSweep;
    juce::AudioBuffer<float> mono, wide, verb, duck;

    std::array<float, msg::vocal::kVocal.size()> lastV {};
    float lastFxTone = 0.0f, radioMix = 0.0f;
    bool filtersReady = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VocalProcessor)
};
