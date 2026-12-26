#include "msg/State.h"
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
        const bool bipolar = p.minValue < 0.0f;
        auto attrs = juce::AudioParameterFloatAttributes()
                         .withLabel (unit)
                         .withStringFromValueFunction ([unit, bipolar] (float v, int)
                         {
                             const juce::String sign = v > 0.05f ? "+" : "";
                             if (unit == "dB") return sign + juce::String (v, 1) + " dB";
                             if (unit == "st") return sign + juce::String (v, 1) + " st";
                             if (unit == "ms") return juce::roundToInt (v) == 0 ? juce::String ("Instant") : juce::String (juce::roundToInt (v)) + " ms";
                             return (bipolar && juce::roundToInt (v) > 0 ? "+" : "") + juce::String (juce::roundToInt (v));
                         });
        layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { p.id, 1 }, p.name,
                        juce::NormalisableRange<float> (p.minValue, p.maxValue, 0.1f), p.defaultValue, attrs));
    };
    auto choices = [] (const auto& arr) { juce::StringArray s; for (auto* c : arr) s.add (c); return s; };
    auto addChoice = [&] (const char* id, const char* name, juce::StringArray list, int def)
    {
        layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { id, 1 }, name, list, def));
    };

    // Autotune (same IDs as AUTISMIDOL AUTOTUNE)
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { kTuneOnId, 1 }, "Tune On", true));
    addChoice (kKeyId, "Key", choices (kKeyNames), 0);
    addChoice (kScaleId, "Scale", choices (kScaleNames), 0);
    addKnob (kCronk);
    addKnob (kFormant);
    addKnob (kTranspose);
    addKnob (kSpeed);
    for (int v = 0; v < kNumHarmonies; ++v)
    {
        const auto num = juce::String (v + 1);
        layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "harm" + num, 1 }, "Harmony " + num,
                        choices (kHarmonyNames), 0));
        layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "mix" + num, 1 }, "Harmony " + num + " Level",
                        juce::NormalisableRange<float> (0.0f, 100.0f, 1.0f), 50.0f,
                        juce::AudioParameterFloatAttributes().withLabel ("%")));
    }

    // EQ
    eq::addParams (layout);
    {
        juce::StringArray styles;
        for (auto& t : kToneStyles) styles.add (t.name);
        addChoice (kToneStyleId, "Tone Style", styles, 0);
    }
    addKnob (kToneMatch);

    // Vocal and effects
    addKnob (kAmount);
    for (auto& p : kVocal) addKnob (p);
    for (auto& p : kFx) addKnob (p);
    addChoice (kEchoTimeId, "Echo Timing", choices (kEchoTimeNames), 0);
    for (auto& p : kMoreFx) addKnob (p);
    addChoice (kVocoderChordId, "Vocoder Chord", choices (kVocoderChordNames), 0);
    addChoice (kMotionRateId, "Motion Rate", choices (kMotionRateNames), 3);
    addKnob (kOutput);

    // Glitch
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { kGlitchId, 1 }, "Glitch", false));
    addChoice (kGlitchTypeId, "Glitch Type", choices (kGlitchTypeNames), 0);
    addChoice (kGlitchRateId, "Glitch Rate", choices (kGlitchRateNames), 3);
    addChoice (kAutoLenId, "Auto Glitch Length", choices (kAutoLenNames), 0);
    addChoice (kChopRateId, "Chop Rate", choices (kChopRateNames), 2);
    for (auto& p : kGlitchKnobs) addKnob (p);

    addKnob (kEzBoost);
    return layout;
}

VocalProcessor::VocalProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "MSG", createLayout())
{
    auto raw = [this] (const juce::String& id) { return held.add (apvts.getRawParameterValue (id), dynamic_cast<juce::AudioParameterFloat*> (apvts.getParameter (id)) == nullptr); };
    tuneOnParam = raw (kTuneOnId);
    keyParam = raw (kKeyId);
    scaleParam = raw (kScaleId);
    cronkParam = raw (kCronk.id);
    formantParam = raw (kFormant.id);
    transposeParam = raw (kTranspose.id);
    speedParam = raw (kSpeed.id);
    boostParam = raw (kEzBoost.id);
    for (int v = 0; v < kNumHarmonies; ++v)
    {
        harmParams[(size_t) v] = raw ("harm" + juce::String (v + 1));
        harmMixParams[(size_t) v] = raw ("mix" + juce::String (v + 1));
    }
    toneStyleParam = raw (kToneStyleId);
    toneMatchParam = raw (kToneMatch.id);
    amountParam = raw (kAmount.id);
    for (size_t i = 0; i < kVocal.size(); ++i) vocalParams[i] = raw (kVocal[i].id);
    for (size_t i = 0; i < kFx.size(); ++i) fxParams[i] = raw (kFx[i].id);
    echoTimeParam = raw (kEchoTimeId);
    for (size_t i = 0; i < kMoreFx.size(); ++i) moreFxParams[i] = raw (kMoreFx[i].id);
    vocoderChordParam = raw (kVocoderChordId);
    motionRateParam = raw (kMotionRateId);
    outputParam = raw (kOutput.id);
    glitchParam = raw (kGlitchId);
    glitchTypeParam = raw (kGlitchTypeId);
    glitchRateParam = raw (kGlitchRateId);
    autoLenParam = raw (kAutoLenId);
    chopRateParam = raw (kChopRateId);
    for (size_t i = 0; i < kGlitchKnobs.size(); ++i) glitchKnobParams[i] = raw (kGlitchKnobs[i].id);
    eq.attach (apvts);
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
bool VocalProcessor::presetLeavesAlone (const juce::String& id)
{
    if (id == kTuneOnId || id == kKeyId || id == kScaleId || id == kToneStyleId || id == kEzBoost.id || id == kToneMatch.id) return true;
    for (auto& b : eq::kBands)
        if (id == b.freqId || (b.gainId != nullptr && id == b.gainId) || (b.qId != nullptr && id == b.qId)) return true;
    return false;
}

void VocalProcessor::setCurrentProgram (int index)
{
    index = juce::jlimit (0, (int) kPresets.size() - 1, index);
    currentProgram = index;
    held.presetStarts();

    // Everything back to default first, except the song and mic settings.
    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
            if (! presetLeavesAlone (rp->getParameterID()))
                rp->setValueNotifyingHost (rp->getDefaultValue());

    for (auto& s : kPresets[(size_t) index].settings)
        if (auto* p = apvts.getParameter (s.id))
            p->setValueNotifyingHost (p->convertTo0to1 (s.value));
    held.presetDone();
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
            msg::snapParametersToState (apvts);
        }
}

//==============================================================================
void VocalProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    maxChunk = std::max (64, std::min (samplesPerBlock, 2048));
    spectrum.sampleRate = sr;

    juce::dsp::ProcessSpec monoSpec { sr, (juce::uint32) maxChunk, 1 };

    auto prep = [this] (Filter& f, const std::array<float, 6>& c) { f.prepare (sr); f.snap (c); };
    const auto flat = Coefs::makePeakFilter (sr, 1000.0f, 1.0f, 1.0f);
    for (auto* f : { &hp1, &hp2, &mud, &box, &radioHp1, &radioHp2, &radioLp1, &radioLp2, &radioPeak,
                     &body, &presence, &airShelf, &doublesHp, &spaceHp, &widthHp, &sendTone,
                     &buzzHp, &buzzLp, &buzzPost })
        prep (*f, flat);

    doublesHp.snap (Coefs::makeHighPass (sr, 220.0f, 0.7071f));
    spaceHp.snap (Coefs::makeHighPass (sr, 280.0f, 0.7071f));
    widthHp.snap (Coefs::makeHighPass (sr, 350.0f, 0.7071f));
    buzzHp.snap (Coefs::makeHighPass (sr * 2.0, 1500.0f, 0.7071f));
    buzzLp.snap (Coefs::makeLowPass (sr * 2.0, 7000.0f, 0.7071f));
    buzzPost.snap (Coefs::makeHighPass (sr * 2.0, 2500.0f, 0.7071f));

    gate.prepare (sr);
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
    throat = 0.0f; slimHz = 250.0f; slim.reset(); thinDoubles.reset();
    detectionHop = std::max (32, (int) std::lround (sr * 0.003));
    sinceDetection = detectionHop;
    currentRatio = 1.0; logRatio = 0.0; lastTargetHz = 0.0;
    currentNote = pendingNote = -1; pendingCount = 0;
    lastKey = lastScale = -1;
    maxTuneLatency = (int) (hardtune::PitchShifter::cronkToWindowSeconds (0.0) * sr * 0.5);
    pad.assign ((size_t) maxTuneLatency + 2, 0.0f);
    plainPad.assign (pad.size(), 0.0f); tunedPad.assign (pad.size(), 0.0f);
    tuneReady = false; harmGain.fill (0.0f);
    padPos = 0;

    toneEq.prepare (sr);
    toneFilters.prepare (sr, 1);
    eq.prepare (sr);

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

    phaser.prepare (sr);
    chorus.prepare (sr);
    widthDelay.prepare ((int) (sr * 0.011));
    doubleL.prepare (sr, 14.0f, 10.0f, 8.0f);
    doubleR.prepare (sr, 22.0f, 10.0f, 8.0f);
    duckEnv.setup (sr, 8.0f, 350.0f); duckEnv.reset();
    echo.prepare (sr);
    preDelay.prepare ((int) (sr * 0.022));
    reverb.setSampleRate (sr);
    reverb.reset();

    vocoder.prepare (sr);
    subVoice.prepare (sr);
    ringMod.prepare (sr);
    megaphone.prepare (sr);
    whisper.prepare (sr);
    flanger.prepare (sr);
    shimmerShift.prepare (sr, 25.0f, 20.0f, 10.0f);
    prep (shimmerHp, Coefs::makeHighPass (sr, 350.0f, 0.7071f));
    sweepFilter.prepare (sr);
    vibPhase = 0.0;

    glitch.prepare (sr);
    chopper.prepare (sr);
    crusher.reset();
    tape.prepare (sr);
    lastAutoIndex = -1; autoActive = false; freePpq = 0.0;

    limiter.prepare (sr, -1.0f);

    for (auto* s : { &sDoubles, &sEcho, &sSpace, &sOut, &sGrit, &sBuzz, &sSquash, &sChorus, &sPhaser, &sWidth,
                     &sVocoder, &sSub, &sShimmer, &sFlanger, &sRing, &sMega, &sWhisper, &sTrem, &sSweep })
        s->reset (sr, 0.05);

    mono.setSize (1, maxChunk);
    wide.setSize (2, maxChunk);
    verb.setSize (2, maxChunk);
    duck.setSize (1, maxChunk);
    filtersReady = false;
    smoothersPrimed = false;

    setLatencySamples (maxTuneLatency + (int) std::round (oversampler.getLatencyInSamples())
                       + tape.latencySamples() + limiter.latencySamples());
    held.prepare (sr, getLatencySamples());
    jumps.prepare (sr);
}

//==============================================================================
void VocalProcessor::updateFilters (const float* v, float fxTone)
{
    auto changed = [&] (int i) { return ! filtersReady || std::abs (v[i] - lastV[(size_t) i]) > 0.001f; };
    const float nyq = (float) sr * 0.45f;

    if (changed (kClean))
    {
        const float c = v[kClean], f = 70.0f + c * 70.0f;
        hp1.set (Coefs::makeHighPass (sr, f, 0.5412f));
        hp2.set (Coefs::makeHighPass (sr, f, 1.3066f));
        mud.set (Coefs::makePeakFilter (sr, 280.0f, 1.1f, dbToGain (-c * 5.0f)));
        box.set (Coefs::makePeakFilter (sr, 850.0f, 1.4f, dbToGain (-c * 2.0f)));
    }
    if (changed (kBody))
        body.set (Coefs::makePeakFilter (sr, 220.0f, 0.9f, dbToGain (v[kBody] * 5.0f)));
    if (changed (kPresence))
        presence.set (Coefs::makePeakFilter (sr, std::min (4000.0f, nyq), 0.8f, dbToGain (v[kPresence] * 6.0f)));
    if (changed (kRadio))
    {
        const float r = v[kRadio];
        const float hf = 20.0f * std::pow (25.0f, r);
        const float lf = std::min (nyq, 20000.0f * std::pow (3500.0f / 20000.0f, r));
        radioHp1.set (Coefs::makeHighPass (sr, hf, 0.5412f));
        radioHp2.set (Coefs::makeHighPass (sr, hf, 1.3066f));
        radioLp1.set (Coefs::makeLowPass (sr, lf, 0.5412f));
        radioLp2.set (Coefs::makeLowPass (sr, lf, 1.3066f));
        radioPeak.set (Coefs::makePeakFilter (sr, 1500.0f, 1.0f, dbToGain (r * 4.0f)));
    }
    if (changed (kAir))
        airShelf.set (Coefs::makeHighShelf (sr, std::min (10000.0f, nyq), 0.7071f, dbToGain (v[kAir] * 8.0f)));
    if (changed (kPunch))
    {
        const float u = v[kPunch];
        punch.threshold = -14.0f - u * 16.0f;
        punch.ratio = 1.0f + u * 5.0f;
        punch.knee = 6.0f;
        punch.makeup = -punch.curveDb (-10.0f) * 0.7f;
    }
    if (! filtersReady || std::abs (fxTone - lastFxTone) > 0.001f)
    {
        lastFxTone = fxTone;
        if (fxTone < -0.01f)
            sendTone.set (Coefs::makeLowPass (sr, std::min (nyq, 14000.0f * std::pow (1500.0f / 14000.0f, -fxTone)), 0.7071f));
        else if (fxTone > 0.01f)
            sendTone.set (Coefs::makeHighShelf (sr, std::min (nyq, 4000.0f), 0.7071f, dbToGain (fxTone * 9.0f)));
        else
            sendTone.set (Coefs::makePeakFilter (sr, 1000.0f, 1.0f, 1.0f));
    }
    for (size_t i = 0; i < lastV.size(); ++i) lastV[i] = v[i];
    filtersReady = true;
}

//==============================================================================
// The autotune's note decision, ported from AUTISMIDOL AUTOTUNE, plus Transpose and Retune speed.
void VocalProcessor::runDetection (bool tuneOn)
{
    const auto result = detector.detect();
    keyEar.heard (result.voiced, result.voiced ? hardtune::Quantizer::frequencyToMidi (result.frequencyHz) : 0.0f, (double) detectionHop / sr);
    const double transposeRatio = std::exp2 ((double) transposeParam->load() / 12.0);

    if (! tuneOn)
    {
        // Plain transpose (if any). Pitch is still tracked so Formant and Doubles stay smooth.
        currentRatio = transposeRatio;
        logRatio = std::log (currentRatio);
        if (result.voiced) lastTargetHz = result.frequencyHz * transposeRatio;
        detectedHz.store (0.0f, std::memory_order_relaxed);
        targetHz.store (0.0f, std::memory_order_relaxed);
        shifter.setRatio (currentRatio * vibratoRatio());
        formantShifter.setFundamental (lastTargetHz);
        return;
    }

    if (result.voiced)
    {
        const int key = (int) keyParam->load(), scale = (int) scaleParam->load();
        if (key != lastKey || scale != lastScale)
        {
            quantizer.set (key, (hardtune::Scale) scale);
            lastKey = key; lastScale = scale;
        }
        // Transpose first, then snap, so the result always lands in the key.
        const float detectedMidi = hardtune::Quantizer::frequencyToMidi (result.frequencyHz)
                                   + (float) (12.0 * std::log2 (transposeRatio));
        int snapped = quantizer.snapMidi (detectedMidi);
        // Stick with the current note until the voice is clearly nearer another one.
        // Without this, a note right between two key notes (easy with Transpose) wobbles between them.
        if (currentNote >= 0 && snapped != currentNote && quantizer.isAllowed (currentNote)
            && std::abs (detectedMidi - (float) currentNote) < std::abs (detectedMidi - (float) snapped) + 0.3f)
            snapped = currentNote;

        // Two detections in a row confirm a note change (clean steps, no chatter).
        if (currentNote < 0 || snapped == currentNote) { currentNote = snapped; pendingNote = -1; pendingCount = 0; }
        else if (snapped == pendingNote && ++pendingCount >= 2) { currentNote = snapped; pendingNote = -1; pendingCount = 0; }
        else if (snapped != pendingNote) { pendingNote = snapped; pendingCount = 1; }

        const float target = hardtune::Quantizer::midiToFrequency ((float) currentNote);
        const double wanted = std::log ((double) target / (double) result.frequencyHz);
        const double speedMs = (double) speedParam->load();
        if (speedMs < 0.5) logRatio = wanted;
        else logRatio += (wanted - logRatio) * (1.0 - std::exp (-(double) detectionHop / (speedMs * 0.001 * sr)));
        currentRatio = std::exp (logRatio);
        lastTargetHz = result.frequencyHz * currentRatio;
        detectedHz.store (result.frequencyHz, std::memory_order_relaxed);
        targetHz.store (target, std::memory_order_relaxed);
    }
    else
    {
        // Hold the last ratio: the tuner never lets go mid-phrase.
        detectedHz.store (0.0f, std::memory_order_relaxed);
        targetHz.store (0.0f, std::memory_order_relaxed);
    }
    shifter.setRatio (currentRatio * vibratoRatio());
    formantShifter.setFundamental (lastTargetHz);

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

// Vibrato: a gentle wobble of up to 0.8 semitones at about 5.5 times a second.
double VocalProcessor::vibratoRatio()
{
    if (vibDepth <= 0.001f) { vibPhase = 0.0; return 1.0; }
    vibPhase += (double) detectionHop * 5.5 / sr;
    vibPhase -= std::floor (vibPhase);
    return std::exp2 ((double) vibDepth * 0.8 / 12.0 * std::sin (juce::MathConstants<double>::twoPi * vibPhase));
}

float VocalProcessor::tuneSample (float x, bool on, bool shifting, float formantSemis, const int* harmChoice, const float* harmMix)
{
    detector.push (&x, 1);
    if (++sinceDetection >= detectionHop)
    {
        sinceDetection = 0;
        runDetection (on);
        if (boost > 0.001f)
        {
            // Pulling a note down also makes the throat bigger, and pulling it up makes it smaller.
            // This takes that back, so every note has the same small throat.
            const float undo = shifting ? (float) (-12.0 * std::log2 (currentRatio)) : 0.0f;
            throat += (juce::jlimit (-9.0f, 9.0f, boost * (undo + 1.6f)) - throat) * 0.25f;
            formantShifter.setRatio (std::exp2 ((double) (formantSemis + throat) / 12.0));
            // The thick spot of a voice is the lowest strong part of the note, so it moves with the note.
            float hz = lastTargetHz > 0.0 ? (float) lastTargetHz : 250.0f;
            while (hz < 170.0f) hz *= 2.0f;
            slimHz += (std::min (hz, 420.0f) - slimHz) * 0.3f;
            slim.set (sr, slimHz, 1.1f);
        }
        else throat = 0.0f;
    }

    // Two steps, tuning and voice size. Each one fades between its own sound and the same sound without it, and both
    // are equally late, so switching one on or off never clicks and never moves the voice in time.
    const bool formantOn = std::abs (formantSemis) > 0.05f || boost > 0.001f;
    const float fade = (float) (1.0 / (sr * 0.010));
    const int size = (int) pad.size(), formantLate = formantShifter.getLatencySamples();
    const double lateNow = (double) shifter.getLatencySamples();
    if (! tuneReady) { tuneReady = true; shiftMix = shifting ? 1.0f : 0.0f; formantMix = formantOn ? 1.0f : 0.0f; formantWait = 0; shiftLate = lateNow; }
    if (shiftLate != lateNow) shiftLate += juce::jlimit (-hardtune::PitchShifter::latencySlide, hardtune::PitchShifter::latencySlide, lateNow - shiftLate);
    auto ago = [this, size] (const std::vector<float>& line, double samples)
    {
        samples = juce::jlimit (0.0, (double) (size - 1), samples);
        const int whole = (int) samples; const float part = (float) (samples - whole);
        const float now = line[(size_t) ((padPos - whole + size) % size)];
        return part > 0.0f ? now + part * (line[(size_t) ((padPos - std::min (whole + 1, size - 1) + size) % size)] - now) : now;
    };

    plainPad[(size_t) padPos] = x;
    shiftMix = juce::jlimit (0.0f, 1.0f, shiftMix + (shifting ? fade : -fade));
    float y = 0.0f;
    if (shiftMix > 0.0f) y = shifter.processSample (x); else shifter.skipSample (x);
    if (shiftMix < 1.0f) { const float plain = ago (plainPad, shiftLate); y = plain + (y - plain) * shiftMix; }

    // The voice size step needs a moment before it has a full sound.
    tunedPad[(size_t) padPos] = y;
    const double spare = std::max (0.0, (double) maxTuneLatency - shiftLate), step = std::min ((double) formantLate, spare);
    if (! formantOn && formantMix <= 0.0f) formantWait = (int) (sr * 0.035);
    if (formantOn && formantWait > 0) --formantWait; else formantMix = juce::jlimit (0.0f, 1.0f, formantMix + (formantOn ? fade : -fade));
    if (formantOn || formantMix > 0.0f)
    {
        const float sized = formantShifter.processSample (y), same = formantMix < 1.0f ? ago (tunedPad, step) : 0.0f;
        y = same + (sized - same) * formantMix;
    }
    else { formantShifter.skipSample (y); y = ago (tunedPad, step); }
    if (boost > 0.001f) y = slim.bell (y, dbToGain (-7.0f * boost));

    // Harmonies fade in and out with your notes.
    float stack = 0.0f;
    for (int v = 0; v < kNumHarmonies; ++v)
    {
        const float want = on && shifting && currentNote >= 0 && harmChoice[v] > 0 ? harmMix[v] : 0.0f;
        auto& g = harmGain[(size_t) v];
        g = std::abs (want - g) <= fade ? want : g + (want > g ? fade : -fade);
        if (g > 0.0f) stack += g * harmonyShifters[v].processSample (y); else harmonyShifters[v].skipSample (y);
    }
    y += stack;

    // Pad delay so the vocal always comes out at the same time.
    pad[(size_t) padPos] = y;
    y = ago (pad, spare - step);
    padPos = (padPos + 1) % size;
    return y;
}

//==============================================================================
void VocalProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const msg::unlock::Lock::Quiet quiet (lock, buffer, *this);
    msg::cleanInput (buffer);
    const int numIn = getTotalNumInputChannels();
    const int numOut = getTotalNumOutputChannels();
    const int n = buffer.getNumSamples();
    if (numOut == 0 || n == 0) return;

    // Tempo and song position, for the echo, glitch and chop.
    bpm = 120.0;
    bool playing = false;
    double ppq = 0.0;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) if (*b > 20.0 && *b < 400.0) bpm = *b;
            playing = pos->getIsPlaying();
            if (auto p = pos->getPpqPosition()) ppq = *p; else playing = false;
        }
    beatsPerSample = bpm / (60.0 * sr);
    if (! playing) ppq = freePpq;
    freePpq = ppq + beatsPerSample * n;

    for (int start = 0; start < n; start += msg::HeldParams::kStep)
    {
        const int len = std::min (msg::HeldParams::kStep, n - start);
        processChunk (buffer.getReadPointer (0, start),
                      numIn > 1 ? buffer.getReadPointer (1, start) : nullptr,
                      buffer.getWritePointer (0, start),
                      numOut > 1 ? buffer.getWritePointer (1, start) : nullptr, len,
                      ppq + beatsPerSample * start);
    }
}

void VocalProcessor::processChunk (const float* inL, const float* inR, float* outL, float* outR, int n, double ppqStart)
{
    const bool fresh = held.update();
    if (held.moved()) jumps.jump();
    const float amount = amountParam->load() / 100.0f;
    float v[kVocal.size()];
    for (size_t i = 0; i < kVocal.size(); ++i)
        v[i] = juce::jlimit (0.0f, 1.0f, vocalParams[i]->load() / 100.0f * amount);
    float fx[kFx.size()];
    for (size_t i = 0; i < kFx.size(); ++i)
        fx[i] = juce::jlimit (0.0f, 1.0f, fxParams[i]->load() / 100.0f * amount);
    fx[kSize] = fxParams[kSize]->load() / 100.0f; // room size is not scaled
    const float fxTone = juce::jlimit (-1.0f, 1.0f, fxParams[kFxTone]->load() / 100.0f * amount);
    float mf[kMoreFx.size()];
    for (size_t i = 0; i < kMoreFx.size(); ++i)
        mf[i] = juce::jlimit (0.0f, 1.0f, moreFxParams[i]->load() / 100.0f * amount);
    vibDepth = mf[kVibrato];
    const int vocoderChord = (int) vocoderChordParam->load();
    const double motionBeats = kMotionRateBeats[(size_t) juce::jlimit (0, (int) kMotionRateBeats.size() - 1, (int) motionRateParam->load())];

    updateFilters (v, fxTone);
    if (fresh) eq.update();
    {
        const int style = juce::jlimit (0, (int) kToneStyles.size() - 1, (int) toneStyleParam->load());
        toneEq.update (kToneStyles[(size_t) style].target, toneMatchParam->load() / 100.0f, false, n);
        toneFilters.update (toneEq);
    }
    const bool toneActive = ! toneFilters.isFlat();

    // Autotune settings
    const bool tuneOn = tuneOnParam->load() > 0.5f;
    const bool shifting = tuneOn || std::abs (transposeParam->load()) > 0.05f || vibDepth > 0.001f;
    shifter.setWindowSeconds (hardtune::PitchShifter::cronkToWindowSeconds ((double) cronkParam->load()));
    const float formantSemis = formantParam->load();
    boost = juce::jlimit (0.0f, 1.0f, boostParam->load() / 100.0f);
    formantShifter.setRatio (std::exp2 ((double) (formantSemis + (boost > 0.001f ? throat : 0.0f)) / 12.0));
    thinDoubles.set (sr, 220.0f + 430.0f * boost);
    int harmChoice[kNumHarmonies];
    float harmMix[kNumHarmonies];
    for (int h = 0; h < kNumHarmonies; ++h)
    {
        harmChoice[h] = (int) harmParams[(size_t) h]->load();
        harmMix[h] = harmMixParams[(size_t) h]->load() * 0.01f;
    }

    const int echoIndex = juce::jlimit (0, (int) kEchoTimeBeats.size() - 1, (int) echoTimeParam->load());
    const float echoSamples = (float) std::min (sr * 4.0, sr * 60.0 / bpm * kEchoTimeBeats[(size_t) echoIndex]);

    sDoubles.setTargetValue (fx[kDoubles] * 0.45f);
    sEcho.setTargetValue (fx[kEcho] * 0.5f);
    sSpace.setTargetValue (fx[kSpace] * 0.6f);
    sChorus.setTargetValue (fx[kChorus] * 0.6f);
    sPhaser.setTargetValue (fx[kPhaser]);
    sWidth.setTargetValue (fx[kWidth] * 0.45f);
    sOut.setTargetValue (dbToGain (outputParam->load()));
    sGrit.setTargetValue (v[kGrit]);
    sBuzz.setTargetValue (v[kBuzz]);
    sSquash.setTargetValue (v[kSquash]);
    sVocoder.setTargetValue (mf[kVocoder]);
    sSub.setTargetValue (mf[kSubVoice] * 0.7f);
    sShimmer.setTargetValue (mf[kShimmer] * 0.9f);
    sFlanger.setTargetValue (mf[kFlanger] * 0.8f);
    sRing.setTargetValue (mf[kRingMod]);
    sMega.setTargetValue (mf[kMegaphone]);
    sWhisper.setTargetValue (mf[kWhisper] * 0.6f);
    sTrem.setTargetValue (mf[kTremolo]);
    sSweep.setTargetValue (mf[kSweep]);
    if (! smoothersPrimed)
    {
        // Start exactly at the settings, so every bounce sounds the same from the first sample.
        for (auto* s : { &sDoubles, &sEcho, &sSpace, &sOut, &sGrit, &sBuzz, &sSquash, &sChorus, &sPhaser, &sWidth,
                         &sVocoder, &sSub, &sShimmer, &sFlanger, &sRing, &sMega, &sWhisper, &sTrem, &sSweep })
            s->setCurrentAndTargetValue (s->getTargetValue());
        smoothersPrimed = true;
        radioMix = v[kRadio] > 0.001f ? 1.0f : 0.0f;
    }

    const float deessAmt = v[kDeess];
    const float deessThr = -7.0f - deessAmt * 9.0f;
    const float echoFb = std::min (0.85f, 0.1f + juce::jlimit (0.0f, 1.0f, fxParams[kEchoRep]->load() / 100.0f) * 0.75f);
    const float duckAmt = fx[kDuck];

    juce::Reverb::Parameters rp;
    rp.roomSize = 0.3f + fx[kSize] * 0.68f;
    rp.damping = 0.55f - fx[kSize] * 0.25f;
    rp.wetLevel = 0.5f;
    rp.dryLevel = 0.0f;
    rp.width = 1.0f;
    rp.freezeMode = 0.0f;
    reverb.setParameters (rp);

    // Glitch settings (not scaled by the MSG knob: glitch is a performance effect)
    float gk[kGlitchKnobs.size()];
    for (size_t i = 0; i < kGlitchKnobs.size(); ++i) gk[i] = glitchKnobParams[i]->load();
    const int gRate = juce::jlimit (0, (int) kGlitchRateBeats.size() - 1, (int) glitchRateParam->load());
    glitch.setBlock ((int) glitchTypeParam->load(), kGlitchRateBeats[(size_t) gRate] * 60.0 / bpm * sr,
                     gk[kGPitch], gk[kGMix] / 100.0f, gk[kGFilter] / 100.0f);
    const bool glitchSwitch = glitchParam->load() > 0.5f;
    const float autoChance = gk[kGAuto] / 100.0f;
    const double autoLen = kAutoLenBeats[(size_t) juce::jlimit (0, 2, (int) autoLenParam->load())];
    const double chopBeats = kChopRateBeats[(size_t) juce::jlimit (0, (int) kChopRateBeats.size() - 1, (int) chopRateParam->load())];
    const float chopDepth = gk[kChop] / 100.0f;
    const float crushAmt = gk[kCrush] / 100.0f;
    const float tapeAmt = gk[kTape] / 100.0f;

    float* m = mono.getWritePointer (0);

    // ---- Stage 1: gate, level, Clean, Autotune, Tone match, EQ, Body, Presence, Punch, De-ess ----
    for (int i = 0; i < n; ++i)
    {
        float x = inR != nullptr ? 0.5f * (inL[i] + inR[i]) : inL[i];

        if (v[kGate] > 0.001f) x = gate.process (x, v[kGate]);

        const float ms = agcEnv.process (x * x);
        const float lvl = 10.0f * std::log10 (std::max (ms, 1.0e-12f));
        if (lvl > -55.0f)
        {
            const float target = juce::jlimit (-12.0f, 24.0f, -20.0f - lvl);
            const float rate = std::abs (target - agcDb) > 6.0f ? 0.0002f : 0.00003f;
            agcDb += (target - agcDb) * rate;
        }
        x *= dbToGain (agcDb * v[kLevel]);

        x = box.processSample (mud.processSample (hp2.processSample (hp1.processSample (x))));

        m[i] = tuneSample (x, tuneOn, shifting, formantSemis, harmChoice, harmMix);
    }
    jumps.process (m, nullptr, n);       // turning the tune or a harmony on does not click
    for (int i = 0; i < n; ++i)
    {
        float x = m[i];
        toneEq.push (x);
        if (toneActive) x = toneFilters.process (0, x);
        x = eq.process (0, x);
        spectrum.push (x);

        x = presence.processSample (body.processSample (x));

        x *= punch.process (std::abs (x));

        float lo, hi;
        deessSplit.processSample (0, x, lo, hi);
        const float diff = gainToDb (hfEnv.process (std::abs (hi))) - gainToDb (fullEnv.process (std::abs (x)));
        const float reduce = std::min (18.0f, std::max (0.0f, diff - deessThr) * deessAmt * 1.5f);
        x = lo + hi * dbToGain (-reduce);

        // More FX that change the voice itself
        const float voc = sVocoder.getNextValue();
        if (voc > 0.0001f) x += (vocoder.process (x, lastTargetHz, vocoderChord) - x) * voc;
        const float ring = sRing.getNextValue();
        if (ring > 0.0001f) x += (ringMod.process (x, lastTargetHz) - x) * ring;
        const float mega = sMega.getNextValue();
        if (mega > 0.0001f) x += (megaphone.process (x) * 1.6f - x) * mega;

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
    float* dk = duck.getWritePointer (0);
    const float radioWant = v[kRadio] > 0.001f ? 1.0f : 0.0f, radioStep = (float) (1.0 / (sr * 0.012));
    const double period = lastTargetHz > 0.0 ? sr / lastTargetHz : 0.0;

    for (int i = 0; i < n; ++i)
    {
        float x = m[i];

        radioMix += juce::jlimit (-radioStep, radioStep, radioWant - radioMix);
        if (radioMix > 0.0f)
            x += (radioPeak.processSample (radioLp2.processSample (radioLp1.processSample (
                      radioHp2.processSample (radioHp1.processSample (x))))) - x) * radioMix;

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

        x = airShelf.processSample (x);

        const float sub = sSub.getNextValue();
        if (sub > 0.0001f) x += subVoice.process (x, lastTargetHz) * sub;
        const float wsp = sWhisper.getNextValue();
        if (wsp > 0.0001f) x += whisper.process (x) * wsp;

        // Stereo effects on the voice itself
        float l = x, r = x;
        const float ph = sPhaser.getNextValue();
        if (ph > 0.001f) phaser.process (x, ph, l, r);
        float cl, cr;
        chorus.process (x, cl, cr);
        const float ch = sChorus.getNextValue();
        l += cl * ch; r += cr * ch;
        const float side = widthHp.processSample (widthDelay.process (x)) * sWidth.getNextValue();
        l += side; r -= side;

        const float fla = sFlanger.getNextValue();
        if (fla > 0.0001f)
        {
            float fl, fr;
            flanger.process (x, fl, fr);
            l += fl * fla; r += fr * fla;
        }

        const float dblLvl = sDoubles.getNextValue();
        float dIn = doublesHp.processSample (x);
        if (boost > 0.001f) dIn = thinDoubles.highpass (dIn) * (1.0f - 0.3f * boost);
        l += doubleL.process (dIn, 1.0058, period) * dblLvl;
        r += doubleR.process (dIn, 0.9942, period) * dblLvl;

        // Echo and reverb, turned down while you sing
        const float d = gainToDb (duckEnv.process (std::abs (x)));
        dk[i] = 1.0f - duckAmt * 0.8f * juce::jlimit (0.0f, 1.0f, (d + 42.0f) / 24.0f);

        const float sendIn = sendTone.processSample (x);
        float el, er;
        echo.process (sendIn * sEcho.getNextValue(), echoSamples, echoFb, el, er);

        float send = preDelay.process (spaceHp.processSample (sendIn)) * sSpace.getNextValue();
        const float shim = sShimmer.getNextValue();
        if (shim > 0.0001f) send += shimmerShift.process (shimmerHp.processSample (sendIn), 2.0, 0.0) * shim;
        vl[i] = send; vr[i] = send;

        wl[i] = l + el * dk[i];
        wr[i] = r + er * dk[i];
    }

    reverb.processStereo (vl, vr, n);

    // ---- Stage 4: glitch, chop, crush, tape, limiter ----
    bool anyGlitch = false;
    const int gridDelay = getLatencySamples() - tape.latencySamples() - limiter.latencySamples();
    for (int i = 0; i < n; ++i)
    {
        float l = wl[i] + vl[i] * dk[i], r = wr[i] + vr[i] * dk[i];

        // The sound here is already late by the tuning and oversampling delay. The host moves
        // our output earlier by the full latency, so look at the grid that much earlier too.
        // That way chops and glitches land right on the beat in the song.
        const double ppq = ppqStart + beatsPerSample * (i - gridDelay);
        if (autoChance > 0.0f)
        {
            const auto idx = (long long) std::floor (ppq / autoLen);
            if (idx != lastAutoIndex)
            {
                lastAutoIndex = idx;
                autoActive = autoRng.nextFloat() < autoChance;
            }
        }
        else autoActive = false;

        const bool on = glitchSwitch || autoActive;
        glitch.process (l, r, on);
        anyGlitch = anyGlitch || on;

        if (chopDepth > 0.001f)
        {
            const double phase = ppq / chopBeats - std::floor (ppq / chopBeats);
            const float g = chopper.next (phase < 0.5, chopDepth);
            l *= g; r *= g;
        }
        else chopper.gain = 1.0f;

        // Tremolo and filter sweep, in time with the song
        const float trem = sTrem.getNextValue(), swp = sSweep.getNextValue();
        if (trem > 0.0001f || swp > 0.0001f)
        {
            const double mp = ppq / motionBeats - std::floor (ppq / motionBeats);
            const float wave = 0.5f - 0.5f * (float) std::cos (juce::MathConstants<double>::twoPi * mp);
            if (trem > 0.0001f)
            {
                const float tg = 1.0f - trem * 0.9f * wave;
                l *= tg; r *= tg;
            }
            if (swp > 0.0001f)
            {
                sweepFilter.setCutoff (350.0f * std::pow (24.0f, 1.0f - wave));
                l += (sweepFilter.process (0, l) - l) * swp;
                r += (sweepFilter.process (1, r) - r) * swp;
            }
        }

        crusher.process (l, r, crushAmt);
        tape.process (l, r, tapeAmt);

        limiter.process (l, r);
        const float g = sOut.getNextValue();
        l *= g; r *= g;
        if (outR != nullptr) { outL[i] = l; outR[i] = r; }
        else outL[i] = 0.5f * (l + r);
    }
    held.fade (outL, outR != nullptr ? outR : outL, n);
    glitching.store (anyGlitch, std::memory_order_relaxed);
}

juce::AudioProcessorEditor* VocalProcessor::createEditor() { return new VocalEditor (*this); }
