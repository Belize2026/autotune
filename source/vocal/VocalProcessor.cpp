#include "vocal/VocalProcessor.h"
#include "vocal/VocalEditor.h"

using namespace msg;
using namespace msg::vocal;

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout VocalProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    auto addKnob = [&] (const KnobInfo& p)
    {
        const juce::String unit (p.unit);
        auto attrs = juce::AudioParameterFloatAttributes()
                         .withLabel (unit)
                         .withStringFromValueFunction ([unit] (float v, int)
                         {
                             if (unit == "dB") return (v > 0.05f ? "+" : "") + juce::String (v, 1) + " dB";
                             if (unit == "st") return (v > 0.05f ? "+" : "") + juce::String (v, 1) + " st";
                             return juce::String (juce::roundToInt (v));
                         });
        layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { p.id, 1 }, p.name,
                        juce::NormalisableRange<float> (p.minValue, p.maxValue, 0.1f), p.defaultValue, attrs));
    };
    auto choices = [] (const auto& arr) { juce::StringArray s; for (auto* c : arr) s.add (c); return s; };

    // Autotune (same IDs as AUTISMIDOL AUTOTUNE)
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { kTuneOnId, 1 }, "Tune On", true));
    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { kKeyId, 1 }, "Key", choices (kKeyNames), 0));
    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { kScaleId, 1 }, "Scale", choices (kScaleNames), 0));
    addKnob (kCronk);
    addKnob (kFormant);
    for (int v = 0; v < kNumHarmonies; ++v)
    {
        const auto num = juce::String (v + 1);
        layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "harm" + num, 1 }, "Harmony " + num,
                        choices (kHarmonyNames), 0));
        layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "mix" + num, 1 }, "Harmony " + num + " Level",
                        juce::NormalisableRange<float> (0.0f, 100.0f, 1.0f), 50.0f,
                        juce::AudioParameterFloatAttributes().withLabel ("%")));
    }

    addKnob (kAmount);
    for (auto& p : kVocal) addKnob (p);
    for (auto& p : kFx) addKnob (p);
    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { kEchoTimeId, 1 }, "Echo Timing",
                    choices (kEchoTimeNames), 0));
    addKnob (kOutput);
    return layout;
}

VocalProcessor::VocalProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "MSG", createLayout())
{
    tuneOnParam = apvts.getRawParameterValue (kTuneOnId);
    keyParam = apvts.getRawParameterValue (kKeyId);
    scaleParam = apvts.getRawParameterValue (kScaleId);
    cronkParam = apvts.getRawParameterValue (kCronk.id);
    formantParam = apvts.getRawParameterValue (kFormant.id);
    for (int v = 0; v < kNumHarmonies; ++v)
    {
        harmParams[(size_t) v] = apvts.getRawParameterValue ("harm" + juce::String (v + 1));
        harmMixParams[(size_t) v] = apvts.getRawParameterValue ("mix" + juce::String (v + 1));
    }
    amountParam = apvts.getRawParameterValue (kAmount.id);
    for (size_t i = 0; i < kVocal.size(); ++i) vocalParams[i] = apvts.getRawParameterValue (kVocal[i].id);
    for (size_t i = 0; i < kFx.size(); ++i) fxParams[i] = apvts.getRawParameterValue (kFx[i].id);
    echoTimeParam = apvts.getRawParameterValue (kEchoTimeId);
    outputParam = apvts.getRawParameterValue (kOutput.id);
    setCurrentProgram (0);
}

bool VocalProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    auto ok = [] (const juce::AudioChannelSet& s) { return s == juce::AudioChannelSet::mono() || s == juce::AudioChannelSet::stereo(); };
    return ok (in) && ok (out);
}

//==============================================================================
void VocalProcessor::setCurrentProgram (int index)
{
    index = juce::jlimit (0, (int) kPresets.size() - 1, index);
    currentProgram = index;
    const auto& pr = kPresets[(size_t) index];

    auto set = [this] (const juce::String& id, float value)
    {
        if (auto* p = apvts.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
    };
    set (kCronk.id, pr.cronk);
    set (kFormant.id, pr.formant);
    for (int v = 0; v < kNumHarmonies; ++v)
    {
        set ("harm" + juce::String (v + 1), (float) pr.harmonies[(size_t) v].interval);
        set ("mix" + juce::String (v + 1), pr.harmonies[(size_t) v].level);
    }
    for (size_t i = 0; i < kVocal.size(); ++i) set (kVocal[i].id, pr.vocal[i]);
    for (size_t i = 0; i < kFx.size(); ++i) set (kFx[i].id, pr.fx[i]);
    set (kEchoTimeId, (float) pr.echoTime);
    set (kAmount.id, 100.0f);
    set (kOutput.id, 0.0f);
}

const juce::String VocalProcessor::getProgramName (int index)
{
    if (index < 0 || index >= (int) kPresets.size()) return {};
    return kPresets[(size_t) index].name;
}

void VocalProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("program", currentProgram, nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void VocalProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto state = juce::ValueTree::fromXml (*xml);
            currentProgram = juce::jlimit (0, (int) kPresets.size() - 1, (int) state.getProperty ("program", 0));
            apvts.replaceState (state);
        }
}

//==============================================================================
void VocalProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    maxChunk = std::max (64, std::min (samplesPerBlock, 2048));

    juce::dsp::ProcessSpec monoSpec { sr, (juce::uint32) maxChunk, 1 };
    juce::dsp::ProcessSpec osSpec { sr * 2.0, (juce::uint32) maxChunk * 2, 1 };

    auto prep = [] (Filter& f, const juce::dsp::ProcessSpec& s, const std::array<float, 6>& c)
    {
        f.coefficients = new juce::dsp::IIR::Coefficients<float> (c);
        f.prepare (s);
        f.reset();
    };
    const auto flat = Coefs::makePeakFilter (sr, 1000.0f, 1.0f, 1.0f);
    for (auto* f : { &hp1, &hp2, &mud, &box, &radioHp1, &radioHp2, &radioLp1, &radioLp2, &radioPeak,
                     &presence, &airShelf, &doublesHp, &spaceHp })
        prep (*f, monoSpec, flat);
    for (auto* f : { &buzzHp, &buzzLp, &buzzPost })
        prep (*f, osSpec, flat);

    *doublesHp.coefficients = Coefs::makeHighPass (sr, 220.0f, 0.7071f);
    *spaceHp.coefficients   = Coefs::makeHighPass (sr, 280.0f, 0.7071f);
    *buzzHp.coefficients    = Coefs::makeHighPass (sr * 2.0, 1500.0f, 0.7071f);
    *buzzLp.coefficients    = Coefs::makeLowPass (sr * 2.0, 7000.0f, 0.7071f);
    *buzzPost.coefficients  = Coefs::makeHighPass (sr * 2.0, 2500.0f, 0.7071f);

    agcEnv.setup (sr, 300.0f, 1500.0f); agcEnv.reset(); agcDb = 0.0f;

    // Autotune, set up the same way as AUTISMIDOL AUTOTUNE
    detector.prepare (sr);
    shifter.prepare (sr);
    for (int v = 0; v < kNumHarmonies; ++v)
    {
        harmonyShifters[v].prepare (sr);
        harmonyShifters[v].setWindowSeconds (0.035);
        harmonyShifters[v].setPhase (0.125 + 0.25 * (double) v);
    }
    formantShifter.prepare (sr);
    detectionHop = std::max (32, (int) std::lround (sr * 0.003));
    sinceDetection = detectionHop;
    currentRatio = 1.0; lastTargetHz = 0.0;
    currentNote = pendingNote = -1; pendingCount = 0;
    lastKey = lastScale = -1;
    maxTuneLatency = (int) (hardtune::PitchShifter::cronkToWindowSeconds (0.0) * sr * 0.5);
    pad.assign ((size_t) maxTuneLatency + 2, 0.0f);
    padPos = 0;

    punch.env.setup (sr, 5.0f, 110.0f); punch.env.reset();

    deessSplit.setType (juce::dsp::LinkwitzRileyFilterType::lowpass);
    deessSplit.setCutoffFrequency ((float) std::min (6000.0, sr * 0.4));
    deessSplit.prepare (monoSpec); deessSplit.reset();
    hfEnv.setup (sr, 1.0f, 50.0f); hfEnv.reset();
    fullEnv.setup (sr, 1.0f, 50.0f); fullEnv.reset();

    oversampler.initProcessing ((size_t) maxChunk);
    oversampler.reset();

    xLow.setType (juce::dsp::LinkwitzRileyFilterType::lowpass);     xLow.setCutoffFrequency (200.0f);
    xHigh.setType (juce::dsp::LinkwitzRileyFilterType::lowpass);    xHigh.setCutoffFrequency (2500.0f);
    xAllpass.setType (juce::dsp::LinkwitzRileyFilterType::allpass); xAllpass.setCutoffFrequency (2500.0f);
    for (auto* x : { &xLow, &xHigh, &xAllpass }) { x->prepare (monoSpec); x->reset(); }
    bandEnv[0].setup (sr, 4.0f, 140.0f);
    bandEnv[1].setup (sr, 3.0f, 90.0f);
    bandEnv[2].setup (sr, 2.0f, 70.0f);
    for (auto& e : bandEnv) e.reset();

    doubleL.prepare (sr, 14.0f, 10.0f, 8.0f);
    doubleR.prepare (sr, 22.0f, 10.0f, 8.0f);
    echo.prepare (sr);
    preDelay.prepare ((int) (sr * 0.022));
    reverb.setSampleRate (sr);
    reverb.reset();
    limiter.prepare (sr, -1.0f);

    for (auto* s : { &sDoubles, &sEcho, &sSpace, &sOut, &sGrit, &sBuzz, &sSquash })
        s->reset (sr, 0.05);

    mono.setSize (1, maxChunk);
    wide.setSize (2, maxChunk);
    verb.setSize (2, maxChunk);
    filtersReady = false;

    setLatencySamples (maxTuneLatency + (int) std::round (oversampler.getLatencyInSamples()) + limiter.latencySamples());
}

//==============================================================================
void VocalProcessor::updateFilters (const float* v)
{
    auto changed = [&] (int i) { return ! filtersReady || std::abs (v[i] - lastV[(size_t) i]) > 0.001f; };
    const float nyq = (float) sr * 0.45f;

    if (changed (kClean))
    {
        const float c = v[kClean], f = 70.0f + c * 70.0f;
        *hp1.coefficients = Coefs::makeHighPass (sr, f, 0.5412f);
        *hp2.coefficients = Coefs::makeHighPass (sr, f, 1.3066f);
        *mud.coefficients = Coefs::makePeakFilter (sr, 280.0f, 1.1f, dbToGain (-c * 5.0f));
        *box.coefficients = Coefs::makePeakFilter (sr, 850.0f, 1.4f, dbToGain (-c * 2.0f));
    }
    if (changed (kRadio))
    {
        const float r = v[kRadio];
        const float hf = 20.0f * std::pow (25.0f, r);
        const float lf = std::min (nyq, 20000.0f * std::pow (3500.0f / 20000.0f, r));
        *radioHp1.coefficients = Coefs::makeHighPass (sr, hf, 0.5412f);
        *radioHp2.coefficients = Coefs::makeHighPass (sr, hf, 1.3066f);
        *radioLp1.coefficients = Coefs::makeLowPass (sr, lf, 0.5412f);
        *radioLp2.coefficients = Coefs::makeLowPass (sr, lf, 1.3066f);
        *radioPeak.coefficients = Coefs::makePeakFilter (sr, 1500.0f, 1.0f, dbToGain (r * 4.0f));
    }
    if (changed (kAir))
    {
        const float a = v[kAir];
        *presence.coefficients = Coefs::makePeakFilter (sr, 3000.0f, 0.8f, dbToGain (a * 3.0f));
        *airShelf.coefficients = Coefs::makeHighShelf (sr, std::min (10000.0f, nyq), 0.7071f, dbToGain (a * 8.0f));
    }
    if (changed (kPunch))
    {
        const float u = v[kPunch];
        punch.threshold = -14.0f - u * 16.0f;
        punch.ratio = 1.0f + u * 5.0f;
        punch.knee = 6.0f;
        punch.makeup = -punch.curveDb (-10.0f) * 0.7f;
    }
    for (size_t i = 0; i < lastV.size(); ++i) lastV[i] = v[i];
    filtersReady = true;
}

//==============================================================================
// The autotune's note decision, ported from AUTISMIDOL AUTOTUNE.
void VocalProcessor::runDetection()
{
    const auto result = detector.detect();
    if (result.voiced)
    {
        const int key = (int) keyParam->load(), scale = (int) scaleParam->load();
        if (key != lastKey || scale != lastScale)
        {
            quantizer.set (key, (hardtune::Scale) scale);
            lastKey = key; lastScale = scale;
        }
        const float detectedMidi = hardtune::Quantizer::frequencyToMidi (result.frequencyHz);
        const int snapped = quantizer.snapMidi (detectedMidi);

        // Two detections in a row confirm a note change (clean steps, no chatter).
        if (currentNote < 0 || snapped == currentNote) { currentNote = snapped; pendingNote = -1; pendingCount = 0; }
        else if (snapped == pendingNote && ++pendingCount >= 2) { currentNote = snapped; pendingNote = -1; pendingCount = 0; }
        else if (snapped != pendingNote) { pendingNote = snapped; pendingCount = 1; }

        const float target = hardtune::Quantizer::midiToFrequency ((float) currentNote);
        currentRatio = (double) target / (double) result.frequencyHz;
        lastTargetHz = target;
        detectedHz.store (result.frequencyHz, std::memory_order_relaxed);
        targetHz.store (target, std::memory_order_relaxed);
    }
    else
    {
        // Hold the last ratio: the tuner never lets go mid-phrase.
        detectedHz.store (0.0f, std::memory_order_relaxed);
        targetHz.store (0.0f, std::memory_order_relaxed);
    }
    shifter.setRatio (currentRatio);

    if (currentNote >= 0)
    {
        const bool chromatic = lastScale == (int) hardtune::Scale::chromatic;
        for (int v = 0; v < kNumHarmonies; ++v)
        {
            const int c = (int) harmParams[(size_t) v]->load();
            int note = currentNote;
            switch (c)
            {
                case 1: note = chromatic ? currentNote + 4 : quantizer.stepInScale (currentNote, 2); break;
                case 2: note = chromatic ? currentNote + 7 : quantizer.stepInScale (currentNote, 4); break;
                case 3: note = currentNote + 12; break;
                case 4: note = chromatic ? currentNote - 4 : quantizer.stepInScale (currentNote, -2); break;
                case 5: note = chromatic ? currentNote - 7 : quantizer.stepInScale (currentNote, -4); break;
                case 6: note = currentNote - 12; break;
                default: break;
            }
            harmonyShifters[v].setRatio (std::exp2 ((double) (note - currentNote) / 12.0));
        }
    }
}

float VocalProcessor::tuneSample (float x, bool on, float formantSemis, const int* harmChoice, const float* harmMix)
{
    detector.push (&x, 1);
    if (++sinceDetection >= detectionHop)
    {
        sinceDetection = 0;
        if (on) runDetection();
        else
        {
            detectedHz.store (0.0f, std::memory_order_relaxed);
            targetHz.store (0.0f, std::memory_order_relaxed);
        }
    }

    float y;
    int delayNeeded;
    if (on)
    {
        y = shifter.processSample (x);

        if (std::abs (formantSemis) > 0.05f) y = formantShifter.processSample (y);
        else formantShifter.skipSample (y);

        float stack = 0.0f;
        for (int v = 0; v < kNumHarmonies; ++v)
        {
            if (currentNote >= 0 && harmChoice[v] > 0 && harmMix[v] > 0.001f)
                stack += harmMix[v] * harmonyShifters[v].processSample (y);
            else
                harmonyShifters[v].skipSample (y);
        }
        y += stack;
        delayNeeded = maxTuneLatency - shifter.getLatencySamples();
    }
    else
    {
        shifter.skipSample (x);
        formantShifter.skipSample (x);
        for (auto& h : harmonyShifters) h.skipSample (x);
        y = x;
        delayNeeded = maxTuneLatency;
    }

    // Pad delay so the vocal always comes out at the same time.
    const int size = (int) pad.size();
    pad[(size_t) padPos] = y;
    const int readPos = (padPos - juce::jlimit (0, size - 1, delayNeeded) + size) % size;
    const float out = pad[(size_t) readPos];
    padPos = (padPos + 1) % size;
    return out;
}

//==============================================================================
void VocalProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numIn = getTotalNumInputChannels();
    const int numOut = getTotalNumOutputChannels();
    const int n = buffer.getNumSamples();
    if (numOut == 0 || n == 0) return;

    for (int start = 0; start < n; start += maxChunk)
    {
        const int len = std::min (maxChunk, n - start);
        processChunk (buffer.getReadPointer (0, start),
                      numIn > 1 ? buffer.getReadPointer (1, start) : nullptr,
                      buffer.getWritePointer (0, start),
                      numOut > 1 ? buffer.getWritePointer (1, start) : nullptr, len);
    }
}

void VocalProcessor::processChunk (const float* inL, const float* inR, float* outL, float* outR, int n)
{
    const float amount = amountParam->load() / 100.0f;
    float v[kVocal.size()];
    for (size_t i = 0; i < kVocal.size(); ++i)
        v[i] = juce::jlimit (0.0f, 1.0f, vocalParams[i]->load() / 100.0f * amount);
    float fx[kFx.size()];
    for (size_t i = 0; i < kFx.size(); ++i)
        fx[i] = juce::jlimit (0.0f, 1.0f, fxParams[i]->load() / 100.0f * amount);
    fx[kSize] = fxParams[kSize]->load() / 100.0f; // room size is not scaled

    updateFilters (v);

    // Autotune settings
    const bool tuneOn = tuneOnParam->load() > 0.5f;
    shifter.setWindowSeconds (hardtune::PitchShifter::cronkToWindowSeconds ((double) cronkParam->load()));
    const float formantSemis = formantParam->load();
    formantShifter.setRatio (std::exp2 ((double) formantSemis / 12.0));
    int harmChoice[kNumHarmonies];
    float harmMix[kNumHarmonies];
    for (int h = 0; h < kNumHarmonies; ++h)
    {
        harmChoice[h] = (int) harmParams[(size_t) h]->load();
        harmMix[h] = harmMixParams[(size_t) h]->load() * 0.01f;
    }

    double bpm = 120.0;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto b = pos->getBpm())
                if (*b > 20.0 && *b < 400.0) bpm = *b;
    const int echoIndex = juce::jlimit (0, (int) kEchoTimeBeats.size() - 1, (int) echoTimeParam->load());
    const float echoSamples = (float) std::min (sr * 4.0, sr * 60.0 / bpm * kEchoTimeBeats[(size_t) echoIndex]);

    sDoubles.setTargetValue (fx[kDoubles] * 0.45f);
    sEcho.setTargetValue (fx[kEcho] * 0.5f);
    sSpace.setTargetValue (fx[kSpace] * 0.6f);
    sOut.setTargetValue (dbToGain (outputParam->load()));
    sGrit.setTargetValue (v[kGrit]);
    sBuzz.setTargetValue (v[kBuzz]);
    sSquash.setTargetValue (v[kSquash]);

    const float deessAmt = v[kDeess];
    const float deessThr = -7.0f - deessAmt * 9.0f;
    const float echoFb = 0.2f + fx[kEcho] * 0.3f;

    juce::Reverb::Parameters rp;
    rp.roomSize = 0.3f + fx[kSize] * 0.68f;
    rp.damping = 0.55f - fx[kSize] * 0.25f;
    rp.wetLevel = 0.5f;
    rp.dryLevel = 0.0f;
    rp.width = 1.0f;
    rp.freezeMode = 0.0f;
    reverb.setParameters (rp);

    float* m = mono.getWritePointer (0);

    // ---- Stage 1: level, Clean, Autotune, Punch, De-ess ----
    for (int i = 0; i < n; ++i)
    {
        float x = inR != nullptr ? 0.5f * (inL[i] + inR[i]) : inL[i];

        const float ms = agcEnv.process (x * x);
        const float lvl = 10.0f * std::log10 (std::max (ms, 1.0e-12f));
        if (lvl > -55.0f)
        {
            const float target = juce::jlimit (-12.0f, 24.0f, -20.0f - lvl);
            const float rate = std::abs (target - agcDb) > 6.0f ? 0.0002f : 0.00003f;
            agcDb += (target - agcDb) * rate;
        }
        x *= dbToGain (agcDb);

        x = box.processSample (mud.processSample (hp2.processSample (hp1.processSample (x))));

        x = tuneSample (x, tuneOn, formantSemis, harmChoice, harmMix);

        x *= punch.process (std::abs (x));

        float lo, hi;
        deessSplit.processSample (0, x, lo, hi);
        const float diff = gainToDb (hfEnv.process (std::abs (hi))) - gainToDb (fullEnv.process (std::abs (x)));
        const float reduce = std::min (18.0f, std::max (0.0f, diff - deessThr) * deessAmt * 1.5f);
        x = lo + hi * dbToGain (-reduce);

        m[i] = x;
    }

    // ---- Stage 2: Buzz and Grit at double rate ----
    {
        juce::dsp::AudioBlock<float> block (mono.getArrayOfWritePointers(), 1, 0, (size_t) n);
        auto up = oversampler.processSamplesUp (block);
        float* u = up.getChannelPointer (0);
        const int un = (int) up.getNumSamples();
        for (int j = 0; j < un; ++j)
        {
            const float g = sGrit.getCurrentValue();
            const float bz = sBuzz.getCurrentValue();
            if ((j & 1) == 1) { sGrit.getNextValue(); sBuzz.getNextValue(); }

            float y = u[j];
            float b = buzzLp.processSample (buzzHp.processSample (y));
            b = std::tanh (b * 7.0f) * 0.35f;
            y += buzzPost.processSample (b) * bz * 1.2f;

            const float k = 0.05f + g * 4.0f;
            y = std::tanh (k * y) / std::sqrt (k * std::tanh (k));
            u[j] = y;
        }
        oversampler.processSamplesDown (block);
    }

    // ---- Stage 3: Radio, Squash, Air, then effects ----
    float* wl = wide.getWritePointer (0);
    float* wr = wide.getWritePointer (1);
    float* vl = verb.getWritePointer (0);
    float* vr = verb.getWritePointer (1);
    const bool radioOn = v[kRadio] > 0.001f;
    const double period = lastTargetHz > 0.0 ? sr / lastTargetHz : 0.0;

    for (int i = 0; i < n; ++i)
    {
        float x = m[i];

        if (radioOn)
            x = radioPeak.processSample (radioLp2.processSample (radioLp1.processSample (
                    radioHp2.processSample (radioHp1.processSample (x)))));

        const float s = sSquash.getNextValue();
        float low, rest, mid, high;
        xLow.processSample (0, x, low, rest);
        xHigh.processSample (0, rest, mid, high);
        low = xAllpass.processSample (0, low);
        if (s > 0.001f)
        {
            float bands[3] = { low, mid, high };
            const float tilt[3] = { -1.0f * s, 0.0f, 2.5f * s };
            for (int b = 0; b < 3; ++b)
            {
                const float lv = gainToDb (bandEnv[(size_t) b].process (std::abs (bands[b])));
                float gDb = 0.0f;
                const float downThr = -18.0f, upThr = -34.0f;
                if (lv > downThr) gDb -= (lv - downThr) * (1.0f - 1.0f / (1.0f + s * 6.0f));
                else if (lv < upThr && lv > -62.0f)
                {
                    const float fade = juce::jlimit (0.0f, 1.0f, (lv + 62.0f) / 10.0f);
                    gDb += std::min (s * 18.0f, (upThr - lv) * (1.0f - 1.0f / (1.0f + s * 3.0f))) * fade;
                }
                bands[b] *= dbToGain (gDb * s + tilt[b] + s * 4.0f);
            }
            x = bands[0] + bands[1] + bands[2];
        }
        else
        {
            for (auto& e : bandEnv) e.process (0.0f);
            x = low + mid + high;
        }

        x = airShelf.processSample (presence.processSample (x));

        const float dblLvl = sDoubles.getNextValue();
        const float dIn = doublesHp.processSample (x);
        const float dl = doubleL.process (dIn, 1.0058, period) * dblLvl;
        const float dr = doubleR.process (dIn, 0.9942, period) * dblLvl;

        float el, er;
        echo.process (x * sEcho.getNextValue(), echoSamples, echoFb, el, er);

        const float send = preDelay.process (spaceHp.processSample (x)) * sSpace.getNextValue();
        vl[i] = send; vr[i] = send;

        wl[i] = x + dl + el;
        wr[i] = x + dr + er;
    }

    reverb.processStereo (vl, vr, n);

    for (int i = 0; i < n; ++i)
    {
        float l = wl[i] + vl[i], r = wr[i] + vr[i];
        limiter.process (l, r);
        const float g = sOut.getNextValue();
        l *= g; r *= g;
        if (outR != nullptr) { outL[i] = l; outR[i] = r; }
        else outL[i] = 0.5f * (l + r);
    }
}

juce::AudioProcessorEditor* VocalProcessor::createEditor() { return new VocalEditor (*this); }
