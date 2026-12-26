#include "msg/State.h"
#include "bass/BassProcessor.h"
#include "bass/BassEditor.h"

using namespace msg;
using namespace msg::bass;

namespace
{
// Your own EQ belongs to your song, so presets do not touch it.
bool presetLeavesAlone (const juce::String& id)
{
    for (auto& b : eq::kBands)
        if (id == b.freqId || (b.gainId != nullptr && id == b.gainId) || (b.qId != nullptr && id == b.qId)) return true;
    return false;
}
} // namespace

juce::AudioProcessorValueTreeState::ParameterLayout BassProcessor::createLayout()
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
                             return (bipolar && juce::roundToInt (v) > 0 ? "+" : "") + juce::String (juce::roundToInt (v))
                                    + (unit == "%" ? "%" : "");
                         });
        layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { p.id, 1 }, p.name,
                        juce::NormalisableRange<float> (p.minValue, p.maxValue, 0.1f), p.defaultValue, attrs));
    };
    auto choices = [] (const auto& arr) { juce::StringArray s; for (auto* c : arr) s.add (c); return s; };

    addKnob (kAmount);
    for (auto& k : kKnobs) addKnob (k);
    eq::addParams (layout);
    addKnob (kDuck);
    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { kDuckWhereId, 1 }, "Duck Where", choices (kDuckWhereNames), 0));
    addKnob (kDuckSpeed);
    addKnob (kPump);
    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { kPumpRateId, 1 }, "Pump Rate", choices (kPumpRateNames), 1));
    addKnob (kPumpLength);
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { kPhoneCheckId, 1 }, "Phone Check", false));
    addKnob (kOutput);
    return layout;
}

BassProcessor::BassProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)
                          .withInput ("Sidechain", juce::AudioChannelSet::stereo(), false)),
      apvts (*this, nullptr, "MSGBass", createLayout())
{
    auto raw = [this] (const char* id) { return held.add (apvts.getRawParameterValue (id), dynamic_cast<juce::AudioParameterFloat*> (apvts.getParameter (id)) == nullptr); };
    amountParam = raw (kAmount.id);
    for (size_t i = 0; i < kKnobs.size(); ++i) knobParams[i] = raw (kKnobs[i].id);
    duckParam = raw (kDuck.id);
    duckSpeedParam = raw (kDuckSpeed.id);
    duckWhereParam = raw (kDuckWhereId);
    pumpParam = raw (kPump.id);
    pumpLengthParam = raw (kPumpLength.id);
    pumpRateParam = raw (kPumpRateId);
    phoneCheckParam = raw (kPhoneCheckId);
    outputParam = raw (kOutput.id);
    eq.attach (apvts);
    setCurrentProgram (0);
}

bool BassProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet();
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo()) return false;
    if (in != juce::AudioChannelSet::stereo() && in != juce::AudioChannelSet::mono()) return false;
    if (layouts.inputBuses.size() > 1)
    {
        const auto sc = layouts.getChannelSet (true, 1);
        if (! sc.isDisabled() && sc != juce::AudioChannelSet::stereo() && sc != juce::AudioChannelSet::mono()) return false;
    }
    return true;
}

void BassProcessor::setCurrentProgram (int index)
{
    index = juce::jlimit (0, (int) kPresets.size() - 1, index);
    currentProgram = index;
    held.presetStarts();
    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
            if (! presetLeavesAlone (rp->getParameterID()))
                rp->setValueNotifyingHost (rp->getDefaultValue());
    for (auto& s : kPresets[(size_t) index].settings)
        if (auto* p = apvts.getParameter (s.id))
            p->setValueNotifyingHost (p->convertTo0to1 (s.value));
    held.presetDone();
}

const juce::String BassProcessor::getProgramName (int index)
{
    if (index < 0 || index >= (int) kPresets.size()) return {};
    return kPresets[(size_t) index].name;
}

void BassProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("program", currentProgram, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void BassProcessor::setStateInformation (const void* data, int sizeInBytes)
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
void BassProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    spectrum.sampleRate = sr;
    maxChunk = std::max (64, std::min (samplesPerBlock, 2048));
    sidechain.assign ((size_t) std::max (samplesPerBlock, maxChunk) * 2, 0.0f);
    freePpq = 0.0;
    juce::dsp::ProcessSpec mono { sr, (juce::uint32) maxChunk, 1 };
    juce::dsp::ProcessSpec stereo { sr, (juce::uint32) maxChunk, 2 };

    auto set = [this] (Filter& f, const std::array<float, 6>& c) { f.prepare (sr); f.snap (c); };
    const auto flat = Coefs::makePeakFilter (sr, 1000.0f, 1.0f, 1.0f);
    for (int c = 0; c < 2; ++c) { set (rumble[c], flat); set (mud[c], flat); set (toneShelf[c], flat); }
    lastClean = -1.0f; lastTone = -2.0f;

    tracker.prepare (sr);
    followHz = 55.0f; filterCount = 0;
    noteLength.prepare (sr);
    shaper.prepare (sr);
    even.env.setup (sr, 12.0f, 160.0f); even.env.reset();
    eq.prepare (sr);
    for (auto& w : weight) w.prepare (sr);
    octave.prepare (sr);

    sideSplit.setType (juce::dsp::LinkwitzRileyFilterType::lowpass); sideSplit.setCutoffFrequency (140.0f);
    midAllpass.setType (juce::dsp::LinkwitzRileyFilterType::allpass); midAllpass.setCutoffFrequency (140.0f);
    for (auto* x : { &sideSplit, &midAllpass }) { x->prepare (mono); x->reset(); }
    widthDelay.prepare ((int) (sr * 0.009));
    set (widthHp, Coefs::makeHighPass (sr, 300.0f, 0.7071f));

    // These run at double rate.
    const double sr2 = sr * 2.0;
    driveEnv.setup (sr2, 2.0f, 80.0f); driveEnv.reset();
    set (phoneLp, Coefs::makeLowPass (sr2, 140.0f, 0.7071f));
    set (phoneHp, Coefs::makeHighPass (sr2, 150.0f, 0.7071f));
    set (phoneTop, Coefs::makeLowPass (sr2, 1400.0f, 0.7071f));
    set (growlHp, Coefs::makeHighPass (sr2, 140.0f, 0.5412f));
    set (growlHp2, Coefs::makeHighPass (sr2, 140.0f, 1.3066f));
    set (growlTop, Coefs::makeLowPass (sr2, 5000.0f, 0.7071f));

    kickEnv.setup (sr, 1.0f, 30.0f); kickEnv.reset();
    duckEnv.reset(); lastDuckSpeed = -1.0f;
    duckSplit.setType (juce::dsp::LinkwitzRileyFilterType::lowpass); duckSplit.setCutoffFrequency (180.0f);
    duckSplit.prepare (stereo); duckSplit.reset();
    pump.prepare (sr);

    set (smallHp, Coefs::makeHighPass (sr, 220.0f, 0.7071f));
    set (wholeHp, Coefs::makeHighPass (sr, 20.0f, 0.7071f));
    smallEnv.setup (sr, 20.0f, 300.0f); smallEnv.reset();
    wholeEnv.setup (sr, 20.0f, 300.0f); wholeEnv.reset();
    set (checkHp1, Coefs::makeHighPass (sr, 250.0f, 0.5412f));
    set (checkHp2, Coefs::makeHighPass (sr, 250.0f, 1.3066f));

    oversampler.initProcessing ((size_t) maxChunk);
    oversampler.reset();
    limiter.prepare (sr, -1.0f);
    for (auto* s : smoothers) s->reset (sr, 0.04);
    smoothersPrimed = false;

    driveLatency = (int) std::round (oversampler.getLatencyInSamples());
    setLatencySamples (driveLatency + limiter.latencySamples());
    held.prepare (sr, getLatencySamples());
    jumps.prepare (sr);
}

//==============================================================================
void BassProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const msg::unlock::Lock::Quiet quiet (lock, buffer, *this);
    msg::cleanInput (buffer);
    const int n = buffer.getNumSamples();
    if (n == 0 || buffer.getNumChannels() < 2) return;

    // Read the sidechain first: in some hosts it shares channels with the main buffer.
    bool hasSc = false;
    if (auto* scBus = getBus (true, 1); scBus != nullptr && scBus->isEnabled())
    {
        auto sc = getBusBuffer (buffer, true, 1);
        if (sc.getNumChannels() > 0)
        {
            if ((int) sidechain.size() < n) sidechain.resize ((size_t) n); // only if the host breaks its block size promise
            for (int i = 0; i < n; ++i)
            {
                float m = 0.0f;
                for (int c = 0; c < sc.getNumChannels(); ++c) m += sc.getSample (c, i);
                sidechain[(size_t) i] = m / (float) sc.getNumChannels();
            }
            hasSc = true;
        }
    }
    float scPeak = 0.0f;
    if (hasSc) for (int i = 0; i < n; ++i) scPeak = std::max (scPeak, std::abs (sidechain[(size_t) i]));
    sidechainLevel.store (scPeak, std::memory_order_relaxed);

    if (getMainBusNumInputChannels() < 2) buffer.copyFrom (1, 0, buffer, 0, 0, n);

    // Tempo and song position, for the pump.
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
        processChunk (buffer.getWritePointer (0, start), buffer.getWritePointer (1, start),
                      hasSc ? sidechain.data() + start : nullptr, std::min (msg::HeldParams::kStep, n - start), ppq + beatsPerSample * start);
}

void BassProcessor::processChunk (float* L, float* R, const float* sc, int n, double ppqStart)
{
    const bool fresh = held.update();
    if (held.listJumped()) jumps.jump();
    const float amount = amountParam->load() / 100.0f;
    float k[kKnobs.size()];
    for (size_t i = 0; i < kKnobs.size(); ++i)
        k[i] = juce::jlimit (-1.0f, 1.0f, knobParams[i]->load() / 100.0f * amount);

    if (fresh) eq.update();
    if (std::abs (k[kClean] - lastClean) > 0.001f)
    {
        lastClean = k[kClean];
        const auto hp = Coefs::makeHighPass (sr, 12.0f + lastClean * 18.0f, 0.7071f);
        const auto cut = Coefs::makePeakFilter (sr, 260.0f, 0.9f, dbToGain (-7.0f * lastClean));
        for (int c = 0; c < 2; ++c) { rumble[c].set (hp); mud[c].set (cut); }
    }
    if (std::abs (k[kTone] - lastTone) > 0.001f)
    {
        lastTone = k[kTone];
        const auto shelf = Coefs::makeHighShelf (sr, 900.0f, 0.6f, dbToGain (lastTone * (lastTone > 0.0f ? 9.0f : 18.0f)));
        for (auto& f : toneShelf) f.set (shelf);
    }
    const bool evenOn = k[kEven] > 0.001f;
    even.threshold = -14.0f - k[kEven] * 14.0f;
    even.ratio = 1.0f + k[kEven] * 5.0f;
    even.knee = 8.0f;
    even.makeup = -even.curveDb (-12.0f) * 0.8f;

    const float duckSpeed = duckSpeedParam->load() / 100.0f;
    if (std::abs (duckSpeed - lastDuckSpeed) > 0.001f)
    {
        lastDuckSpeed = duckSpeed;
        duckEnv.setup (sr, 2.0f, 30.0f + duckSpeed * 370.0f);
    }
    const bool duckLowOnly = duckWhereParam->load() < 0.5f;
    const double pumpBeats = kPumpRateBeats[(size_t) juce::jlimit (0, (int) kPumpRateBeats.size() - 1, (int) pumpRateParam->load())];
    const float pumpLength = pumpLengthParam->load() / 100.0f;

    sWeight.setTargetValue (k[kWeight] * 9.0f);
    sSub.setTargetValue (k[kSubOct]);
    sPhone.setTargetValue (k[kPhone]);
    sGrowl.setTargetValue (k[kGrowl]);
    sClip.setTargetValue (k[kClip]);
    sTight.setTargetValue (k[kTight]);
    sWidth.setTargetValue (k[kWidth] * 0.6f);
    sDuck.setTargetValue (juce::jlimit (0.0f, 1.0f, duckParam->load() / 100.0f * amount));
    sPump.setTargetValue (juce::jlimit (0.0f, 1.0f, pumpParam->load() / 100.0f * amount));
    sOut.setTargetValue (dbToGain (outputParam->load()));
    sCheck.setTargetValue (phoneCheckParam->load() > 0.5f ? 1.0f : 0.0f);
    if (! smoothersPrimed)
    {
        for (auto* s : smoothers) s->setCurrentAndTargetValue (s->getTargetValue());
        smoothersPrimed = true;
    }

    // ---- Stage 1: clean up, shape each note, EQ, then make the low end bigger
    for (int i = 0; i < n; ++i)
    {
        float l = L[i], r = R[i];
        if (tracker.push (0.5f * (l + r))) noteHz.store (tracker.hz, std::memory_order_relaxed);

        l = mud[0].processSample (rumble[0].processSample (l));
        r = mud[1].processSample (rumble[1].processSample (r));

        const float loud = std::max (std::abs (l), std::abs (r));
        float g = noteLength.process (loud, k[kLength]) * shaper.process (loud, k[kPunch]);
        const float eg = even.process (loud * g);
        if (evenOn) g *= eg;
        l = eq.process (0, l * g);
        r = eq.process (1, r * g);

        const float boost = sWeight.getNextValue();
        if (filterCount-- <= 0)
        {
            // Glide the filters to the note being played. Hold the last note in the gaps.
            filterCount = 15;
            if (tracker.hz > 0.0f) followHz *= std::pow (tracker.hz / followHz, 1.0f - std::exp (-16.0f / (float) (sr * 0.01)));
            for (auto& w : weight) w.setBell (followHz, 1.1f, boost);
            octave.setNote (followHz);
        }
        const float sub = octave.process (0.5f * (l + r)) * sSub.getNextValue();
        l = weight[0].process (l) + sub;
        r = weight[1].process (r) + sub;
        L[i] = l; R[i] = r;
    }

    // ---- Stage 2: Phone bass, Growl and Clip at double rate
    {
        float* chans[2] = { L, R };
        juce::dsp::AudioBlock<float> block (chans, 2, 0, (size_t) n);
        auto up = oversampler.processSamplesUp (block);
        const int un = (int) up.getNumSamples();
        float* ul = up.getChannelPointer (0);
        float* ur = up.getChannelPointer (1);
        for (int j = 0; j < un; ++j)
        {
            const float ph = sPhone.getCurrentValue(), gr = sGrowl.getCurrentValue(), cl = sClip.getCurrentValue();
            if ((j & 1) == 1) { sPhone.getNextValue(); sGrowl.getNextValue(); sClip.getNextValue(); }

            // Both work on a copy at a steady level, so quiet and loud notes get the same character.
            const float m = 0.5f * (ul[j] + ur[j]);
            const float env = driveEnv.process (std::abs (m));
            const float steady = 1.0f / (env + 0.002f);

            const float s = std::tanh (2.5f * phoneLp.processSample (m) * steady);
            const float harmonics = phoneTop.processSample (phoneHp.processSample ((s + 0.4f * s * s) * env));
            const float fold = std::sin (juce::MathConstants<float>::halfPi * (1.0f + 3.0f * gr) * juce::jlimit (-2.0f, 2.0f, m * steady)) * env;
            const float growl = growlTop.processSample (growlHp2.processSample (growlHp.processSample (fold)));
            const float add = harmonics * ph * 1.8f + growl * gr * 1.3f;

            for (float* u : { ul + j, ur + j })
            {
                float y = *u + add;
                if (cl > 0.0001f)
                {
                    const float drive = 1.0f + cl * 11.0f;
                    const float hard = std::tanh (drive * y) * 0.7f / std::tanh (drive * 0.7f);
                    y += (hard - y) * std::min (1.0f, cl * 4.0f);
                }
                *u = y;
            }
        }
        oversampler.processSamplesDown (block);
    }

    // ---- Stage 3: tone, stereo, kick duck, pump and output
    float maxDuck = 0.0f;
    for (int i = 0; i < n; ++i)
    {
        float l = toneShelf[0].processSample (L[i]), r = toneShelf[1].processSample (R[i]);

        // Keep the lowest part in the middle, and spread only the top.
        const float mid = 0.5f * (l + r), side = 0.5f * (l - r);
        float sideLow, sideHigh;
        sideSplit.processSample (0, side, sideLow, sideHigh);
        const float wide = widthHp.processSample (widthDelay.process (mid)) * sWidth.getNextValue();
        const float m = midAllpass.processSample (0, mid);
        const float s = sideHigh + sideLow * (1.0f - sTight.getNextValue()) + wide;
        l = m + s; r = m - s;

        // Kick duck: 0 at -40 dB and below, full at -12 dB and above.
        const float duck = sDuck.getNextValue();
        const float kick = kickEnv.process (sc != nullptr ? std::abs (sc[i]) : 0.0f);
        const float hit = duckEnv.process (juce::jlimit (0.0f, 1.0f, (gainToDb (kick) + 40.0f) / 28.0f));
        if (duck > 0.0001f && sc != nullptr)
        {
            const float down = 24.0f * duck * hit;
            const float g = dbToGain (-down);
            maxDuck = std::max (maxDuck, down);
            if (duckLowOnly)
            {
                float lo, hi;
                duckSplit.processSample (0, l, lo, hi); l = lo * g + hi;
                duckSplit.processSample (1, r, lo, hi); r = lo * g + hi;
            }
            else { l *= g; r *= g; }
        }

        const float pumpAmount = sPump.getNextValue();
        if (pumpAmount > 0.0001f)
        {
            // The sound is a little late here because of the double rate stage, so read the beat that much earlier.
            const double beat = (ppqStart + beatsPerSample * (i - driveLatency)) / pumpBeats;
            const float g = pump.process (beat - std::floor (beat), pumpAmount, pumpLength);
            l *= g; r *= g;
        }

        const float out = sOut.getNextValue();
        l *= out; r *= out;
        limiter.process (l, r);

        const float mono = 0.5f * (l + r);
        spectrum.push (mono);
        const float small = smallEnv.process (std::abs (smallHp.processSample (mono)));
        const float whole = wholeEnv.process (std::abs (wholeHp.processSample (mono)));
        if (i == n - 1) phoneShareDb.store (whole > 0.001f ? gainToDb (small) - gainToDb (whole) : -100.0f, std::memory_order_relaxed);

        const float check = sCheck.getNextValue();
        const float phone = checkHp2.processSample (checkHp1.processSample (mono));
        if (check > 0.0001f) { l += (phone - l) * check; r += (phone - r) * check; }
        L[i] = juce::jlimit (-0.8913f, 0.8913f, l);
        R[i] = juce::jlimit (-0.8913f, 0.8913f, r);
    }
    jumps.process (L, R, n);
    held.fade (L, R, n);
    duckDb.store (maxDuck, std::memory_order_relaxed);
}

juce::AudioProcessorEditor* BassProcessor::createEditor() { return new BassEditor (*this); }
