#include "msg/State.h"
#include "doubler/DoublerProcessor.h"
#include "doubler/DoublerEditor.h"

using namespace msg;
using namespace msg::doubler;

juce::AudioProcessorValueTreeState::ParameterLayout DoublerProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    auto addKnob = [&] (const KnobInfo& p)
    {
        const juce::String unit (p.unit);
        const bool bipolar = p.minValue < 0.0f && unit.isEmpty();
        auto attrs = juce::AudioParameterFloatAttributes()
                         .withLabel (unit)
                         .withStringFromValueFunction ([unit, bipolar] (float v, int)
                         {
                             if (unit == "dB") return (v > 0.05f ? "+" : "") + juce::String (v, 1) + " dB";
                             return (bipolar && juce::roundToInt (v) > 0 ? "+" : "") + juce::String (juce::roundToInt (v));
                         });
        layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { p.id, 1 }, p.name,
                        juce::NormalisableRange<float> (p.minValue, p.maxValue, 0.1f), p.defaultValue, attrs));
    };
    auto choices = [] (const auto& arr) { juce::StringArray s; for (auto* c : arr) s.add (c); return s; };

    addKnob (kLevel);
    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { kVoicesId, 1 }, "Voices", choices (kVoicesNames), 1));
    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { kOctaveId, 1 }, "Octave", choices (kOctaveNames), 0));
    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { kListenId, 1 }, "Listen", choices (kListenNames), 0));
    for (auto& k : kKnobs) addKnob (k);
    return layout;
}

DoublerProcessor::DoublerProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "MSGDoubler", createLayout())
{
    levelParam = apvts.getRawParameterValue (kLevel.id);
    voicesParam = apvts.getRawParameterValue (kVoicesId);
    octaveParam = apvts.getRawParameterValue (kOctaveId);
    listenParam = apvts.getRawParameterValue (kListenId);
    for (size_t i = 0; i < kKnobs.size(); ++i) knobParams[i] = apvts.getRawParameterValue (kKnobs[i].id);
    setCurrentProgram (0);
}

bool DoublerProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo()
        && (in == juce::AudioChannelSet::stereo() || in == juce::AudioChannelSet::mono());
}

void DoublerProcessor::setCurrentProgram (int index)
{
    index = juce::jlimit (0, (int) kPresets.size() - 1, index);
    currentProgram = index;
    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
            rp->setValueNotifyingHost (rp->getDefaultValue());
    for (auto& s : kPresets[(size_t) index].settings)
        if (auto* p = apvts.getParameter (s.id))
            p->setValueNotifyingHost (p->convertTo0to1 (s.value));
}

const juce::String DoublerProcessor::getProgramName (int index)
{
    if (index < 0 || index >= (int) kPresets.size()) return {};
    return kPresets[(size_t) index].name;
}

void DoublerProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("program", currentProgram, nullptr);
    state.setProperty ("take", take.load(), nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void DoublerProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto state = juce::ValueTree::fromXml (*xml);
            currentProgram = juce::jlimit (0, (int) kPresets.size() - 1, (int) state.getProperty ("program", 0));
            take = std::max (1, (int) state.getProperty ("take", 1));
            apvts.replaceState (state);
            msg::snapParametersToState (apvts);
            reseedRequest = true;
        }
}

void DoublerProcessor::newTake()
{
    ++take;
    reseedRequest = true;
}

void DoublerProcessor::reseed()
{
    for (size_t v = 0; v < voices.size(); ++v)
    {
        voices[v].rng.setSeed ((juce::int64) take.load() * 7919 + (juce::int64) v * 104729);
        voices[v].timing = voices[v].timingTarget = 0.0;
        voices[v].cents = voices[v].centsTarget = 0.0;
        voices[v].untilNewTarget = 0;
    }
}

//==============================================================================
void DoublerProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    baseDelay = std::round (sr * 0.040);
    int size = 1;
    while (size < (int) (baseDelay * 2.0 + sr * 0.01)) size <<= 1;
    history.assign ((size_t) size, 0.0f);
    historyMask = size - 1;
    historyPos = 0;

    for (auto& v : voices) v.shifter.prepare (sr, 12.0f, 8.0f, 7.0f);
    latency = (int) baseDelay + voices[0].shifter.latencySamples();

    detector.prepare (sr);
    detectionHop = std::max (32, (int) std::lround (sr * 0.003));
    sinceDetection = 0;
    period = 0.0;

    octaveShifter.prepare (sr);
    octaveShifter.setWindowSeconds (0.035);
    octavePad.prepare (std::max (1, latency - octaveShifter.getLatencySamples()));
    dryDelay.prepare (std::max (1, latency));

    whisperEnv.setup (sr, 6.0f, 90.0f); whisperEnv.reset();
    using C = juce::dsp::IIR::Coefficients<float>;
    whisperHp.coefficients = C::makeHighPass (sr, 1800.0f, 0.7071f);
    whisperLp.coefficients = C::makeLowPass (sr, std::min (9000.0, sr * 0.45), 0.7071f);
    whisperBand.coefficients = C::makePeakFilter (sr, 3200.0f, 1.2f, 2.5f);
    for (auto* f : { &whisperHp, &whisperLp, &whisperBand }) f->reset();

    const auto flat = juce::dsp::IIR::ArrayCoefficients<float>::makePeakFilter (sr, 1000.0f, 1.0f, 1.0f);
    for (int c = 0; c < 2; ++c)
        for (auto* f : { &lowCut[c], &toneLow[c], &toneHigh[c] })
        {
            f->coefficients = new C (flat);
            f->reset();
        }
    lastLowCut = -1.0f; lastTone = -2.0f;

    for (auto* s : { &sLevel, &sOct, &sWhisper }) s->reset (sr, 0.05);
    smoothersPrimed = false;
    capL.assign ((size_t) std::max (1, samplesPerBlock), 0.0f);
    capR.assign ((size_t) std::max (1, samplesPerBlock), 0.0f);
    reseedRequest = true;
    setLatencySamples (latency);
}

void DoublerProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const msg::unlock::Lock::Quiet quiet (lock, buffer, *this);
    const int n = buffer.getNumSamples();
    if (n == 0 || buffer.getNumChannels() < 2) return;
    const bool stereoIn = getTotalNumInputChannels() > 1;
    if (reseedRequest.exchange (false)) reseed();

    using A = juce::dsp::IIR::ArrayCoefficients<float>;
    float k[kKnobs.size()];
    for (size_t i = 0; i < kKnobs.size(); ++i) k[i] = knobParams[i]->load();

    if (std::abs (k[kLowCut] - lastLowCut) > 0.05f)
    {
        lastLowCut = k[kLowCut];
        const auto c = A::makeHighPass (sr, 20.0f * std::pow (30.0f, lastLowCut / 100.0f), 0.7071f);
        for (auto& f : lowCut) *f.coefficients = c;
    }
    if (std::abs (k[kTone] - lastTone) > 0.05f)
    {
        lastTone = k[kTone];
        const float t = lastTone / 100.0f;
        const auto lo = A::makeLowShelf (sr, 300.0f, 0.7071f, dbToGain (-t * 4.0f));
        const auto hi = A::makeHighShelf (sr, std::min (4000.0f, (float) sr * 0.45f), 0.7071f, dbToGain (t * 8.0f));
        for (auto& f : toneLow) *f.coefficients = lo;
        for (auto& f : toneHigh) *f.coefficients = hi;
    }

    const int numVoices = kVoicesCount[(size_t) juce::jlimit (0, 2, (int) voicesParam->load())];
    const int octave = (int) octaveParam->load();
    const bool doubleOnly = (int) listenParam->load() == 0;
    const double tight = k[kTight] / 100.0;
    const double maxDrift = sr * (0.035 - 0.031 * tight);         // 35 ms loose, 4 ms tight
    const double maxCents = 30.0 * (double) k[kPitch] / 100.0;
    const float width = k[kWidth] / 100.0f;
    const float pan = k[kPan] / 100.0f;
    octaveShifter.setRatio (octave == 1 ? 2.0 : 0.5);

    sLevel.setTargetValue (dbToGain (levelParam->load()));
    sOct.setTargetValue (octave == 0 ? 0.0f : k[kOctLevel] / 100.0f);
    sWhisper.setTargetValue (k[kWhisper] / 100.0f);
    if (! smoothersPrimed)
    {
        for (auto* s : { &sLevel, &sOct, &sWhisper }) s->setCurrentAndTargetValue (s->getTargetValue());
        smoothersPrimed = true;
    }

    // Each copy gets its own place in the stereo picture.
    static const float spread[4][4] = { { 0.0f, 0, 0, 0 }, { -1.0f, 1.0f, 0, 0 }, { -1.0f, 1.0f, 0, 0 }, { -1.0f, 1.0f, -0.45f, 0.45f } };
    for (int v = 0; v < numVoices; ++v)
    {
        const float p = juce::jlimit (-1.0f, 1.0f, spread[numVoices - 1][v] * width + pan);
        const float angle = (p + 1.0f) * juce::MathConstants<float>::pi * 0.25f;
        voices[(size_t) v].panL = std::cos (angle);
        voices[(size_t) v].panR = std::sin (angle);
    }
    const float voiceGain = 1.0f / std::sqrt ((float) numVoices);
    const int retargetEvery = (int) (sr * 0.12);
    const double follow = 1.0 - std::exp (-1.0 / (sr * 0.25));
    float peak = 0.0f;

    float* L = buffer.getWritePointer (0);
    float* R = buffer.getWritePointer (1);
    if ((int) capL.size() < n) { capL.resize ((size_t) n); capR.resize ((size_t) n); } // only if the host breaks its block size promise
    for (int i = 0; i < n; ++i)
    {
        const float x = stereoIn ? 0.5f * (L[i] + R[i]) : L[i];
        history[(size_t) historyPos] = x;

        detector.push (&x, 1);
        if (++sinceDetection >= detectionHop)
        {
            sinceDetection = 0;
            const auto res = detector.detect();
            period = res.voiced ? sr / res.frequencyHz : 0.0;
        }

        float dl = 0.0f, dr = 0.0f;
        for (int v = 0; v < numVoices; ++v)
        {
            auto& vc = voices[(size_t) v];
            if (--vc.untilNewTarget <= 0)
            {
                vc.untilNewTarget = retargetEvery + vc.rng.nextInt (retargetEvery * 3);
                vc.timingTarget = (vc.rng.nextDouble() * 2.0 - 1.0);
                vc.centsTarget = (vc.rng.nextDouble() * 2.0 - 1.0);
            }
            vc.timing += (vc.timingTarget - vc.timing) * follow;
            vc.cents += (vc.centsTarget - vc.cents) * follow;

            // read the input a little early or late
            const double d = juce::jlimit (1.0, (double) historyMask - 2.0, baseDelay + vc.timing * maxDrift);
            double rp = (double) historyPos - d;
            if (rp < 0.0) rp += (double) (historyMask + 1);
            const int i0 = (int) rp;
            const float f = (float) (rp - i0);
            const float a = history[(size_t) (i0 & historyMask)], b = history[(size_t) ((i0 + 1) & historyMask)];
            const float late = a + (b - a) * f;

            const float y = vc.shifter.process (late, std::exp2 (vc.cents * maxCents / 1200.0), period) * voiceGain;
            dl += y * vc.panL;
            dr += y * vc.panR;
        }

        // octave copy
        const float oct = sOct.getNextValue();
        const float o = octavePad.process (octaveShifter.processSample (x)) * oct * 0.8f;
        dl += o; dr += o;

        // whisper layer: breathy noise that follows the (delayed) voice, so it lines up with the double
        const float dry = dryDelay.process (x);
        const float wv = sWhisper.getNextValue();
        const float env = whisperEnv.process (std::abs (dry));
        if (wv > 0.001f)
        {
            float w = whisperBand.processSample (whisperLp.processSample (whisperHp.processSample (noise.nextFloat() * 2.0f - 1.0f)));
            w *= env * wv * 2.2f;
            dl += w; dr += w;
        }

        dl = toneHigh[0].processSample (toneLow[0].processSample (lowCut[0].processSample (dl)));
        dr = toneHigh[1].processSample (toneLow[1].processSample (lowCut[1].processSample (dr)));

        const float g = sLevel.getNextValue();
        dl *= g; dr *= g;
        capL[(size_t) i] = dl; capR[(size_t) i] = dr; // the recording is always the double on its own
        L[i] = doubleOnly ? dl : dry + dl;
        R[i] = doubleOnly ? dr : dry + dr;
        peak = std::max (peak, std::max (std::abs (L[i]), std::abs (R[i])));

        historyPos = (historyPos + 1) & historyMask;
    }
    outputLevel.store (peak, std::memory_order_relaxed);

    // Recording for drag-and-drop
    bool playing = false, hasTime = false;
    juce::int64 timeline = 0;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            playing = pos->getIsPlaying();
            if (auto t = pos->getTimeInSamples()) { timeline = *t; hasTime = true; }
        }
    const float* chans[2] = { capL.data(), capR.data() };
    capture.process (chans, n, playing, timeline, hasTime);
}

juce::AudioProcessorEditor* DoublerProcessor::createEditor() { return new DoublerEditor (*this); }
