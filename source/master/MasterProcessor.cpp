#include "msg/State.h"
#include "master/MasterProcessor.h"
#include "master/MasterEditor.h"

using namespace msg;
using namespace msg::master;

namespace
{
bool presetLeavesAlone (const juce::String& id)
{
    if (id == kLinkId || id == kFollowId || id == kTrim.id) return true;
    for (auto& b : eq::kBands)
        if (id == b.freqId || (b.gainId != nullptr && id == b.gainId) || (b.qId != nullptr && id == b.qId)) return true;
    return false;
}
} // namespace

juce::AudioProcessorValueTreeState::ParameterLayout MasterProcessor::createLayout()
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
                             if (unit == "dB") return juce::String (v, 1) + " dB";
                             const int i = juce::roundToInt (v);
                             return (bipolar && i > 0 ? "+" : "") + juce::String (i);
                         });
        layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { p.id, 1 }, p.name,
                        juce::NormalisableRange<float> (p.minValue, p.maxValue, 0.1f), p.defaultValue, attrs));
    };
    auto choices = [] (const auto& names) { juce::StringArray a; for (auto* n : names) a.add (n); return a; };
    juce::StringArray genres, ceilings, tracks, roomBands;
    for (auto& g : kGenres) genres.add (g.name);
    for (auto* c : kCeilingNames) ceilings.add (c);
    for (auto& t : kTrackTypes) tracks.add (t.name);
    for (auto* r : kRoomBandNames) roomBands.add (r);

    addKnob (kAmount);
    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { kGenreId, 1 }, "Genre", genres, 1));
    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { kTrackId, 1 }, "Track type", tracks, 0));
    for (auto& k : kKnobs) addKnob (k);
    for (auto& k : kStemKnobs) addKnob (k);
    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { kRoomBandId, 1 }, "Make room in", roomBands, 0));
    eq::addParams (layout);
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { kHoldId, 1 }, "Hold EQ", false));
    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { kCeilingId, 1 }, "Ceiling", ceilings, 0));
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { kMonoId, 1 }, "Mono Check", false));
    addKnob (kOutput);
    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { kLinkId, 1 }, "Link", choices (kLinkNames), 1));
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { kFollowId, 1 }, "Follow Master Genre", true));
    addKnob (kTrim);
    return layout;
}

MasterProcessor::MasterProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)
                          .withInput ("Sidechain", juce::AudioChannelSet::stereo(), false)),
      apvts (*this, nullptr, "MSGMaster", createLayout())
{
    auto raw = [this] (const juce::String& id) { return held.add (apvts.getRawParameterValue (id), dynamic_cast<juce::AudioParameterFloat*> (apvts.getParameter (id)) == nullptr); };
    amountParam = raw (kAmount.id);
    genreParam = apvts.getRawParameterValue (kGenreId);
    trackParam = apvts.getRawParameterValue (kTrackId);
    for (size_t i = 0; i < kKnobs.size(); ++i) knobParams[i] = raw (kKnobs[i].id);
    for (size_t i = 0; i < kStemKnobs.size(); ++i) stemParams[i] = raw (kStemKnobs[i].id);
    roomBandParam = raw (kRoomBandId);
    holdParam = raw (kHoldId);
    ceilingParam = raw (kCeilingId);
    monoParam = raw (kMonoId);
    outputParam = raw (kOutput.id);
    linkParam = apvts.getRawParameterValue (kLinkId);
    followParam = apvts.getRawParameterValue (kFollowId);
    trimParam = raw (kTrim.id);
    eq.attach (apvts);
    setCurrentProgram (1);
    slot = msg::link::acquire();
    publish();
    startTimerHz (4);
}

MasterProcessor::~MasterProcessor()
{
    stopTimer();
    msg::link::release (slot);
}

int MasterProcessor::linkGroup() const { return juce::jlimit (0, msg::link::kGroups, (int) linkParam->load()); }
int MasterProcessor::trackType() const { return juce::jlimit (0, (int) kTrackTypes.size() - 1, (int) trackParam->load()); }
int MasterProcessor::genreIndex() const { return juce::jlimit (0, (int) kGenres.size() - 1, (int) genreParam->load()); }

// Writes what this copy is on to the shared board, so the other copies can see it.
void MasterProcessor::publish()
{
    if (slot < 0) return;
    auto& s = msg::link::board()[(size_t) slot];
    s.group.store (linkGroup());
    s.track.store (trackType());
    s.genre.store (genreIndex());
    s.shortTerm.store (meter.shortTerm.load (std::memory_order_relaxed));
    s.integrated.store (meter.integrated.load (std::memory_order_relaxed));
    s.trimDb.store (trimParam->load());
}

void MasterProcessor::linkTick()
{
    publish();
    if (slot < 0) return;
    auto& me = msg::link::board()[(size_t) slot];

    // Stems copy the genre of the master copy in their group.
    if (followParam->load() > 0.5f && trackType() != 0)
    {
        const int m = msg::link::findMaster (linkGroup(), slot);
        if (m >= 0)
        {
            const int g = msg::link::board()[(size_t) m].genre.load();
            if (g != genreIndex())
                if (auto* p = apvts.getParameter (kGenreId))
                    p->setValueNotifyingHost (p->convertTo0to1 ((float) g));
        }
    }

    // The master copy asked this stem to change its level.
    if (me.trimPending.exchange (0) != 0)
    {
        if (auto* p = apvts.getParameter (kTrim.id))
            p->setValueNotifyingHost (p->convertTo0to1 (juce::jlimit (kTrim.minValue, kTrim.maxValue, me.trimRequest.load())));
        resetMeterRequest.store (true);
    }
    publish();
}

int MasterProcessor::balanceStems()
{
    publish();
    const int group = linkGroup();
    if (group <= 0) return 0;
    auto& b = msg::link::board();

    // The vocals are the reference: everything else sits a set amount under them.
    double vocalSum = 0.0; int vocals = 0;
    for (int i = 0; i < msg::link::kSlots; ++i)
    {
        auto& s = b[(size_t) i];
        if (s.used.load() && s.group.load() == group && s.track.load() == 1 && s.integrated.load() > -60.0f)
        {
            vocalSum += s.integrated.load(); ++vocals;
        }
    }
    if (vocals == 0) return -1;
    const float ref = (float) (vocalSum / vocals);

    int changed = 0;
    for (int i = 0; i < msg::link::kSlots; ++i)
    {
        auto& s = b[(size_t) i];
        const int t = s.track.load();
        if (! s.used.load() || s.group.load() != group || t <= 1 || s.integrated.load() <= -60.0f) continue;
        const float want = ref + msg::link::balanceOffset (t);
        const float trim = juce::jlimit (kTrim.minValue, kTrim.maxValue, s.trimDb.load() + want - s.integrated.load());
        s.trimRequest.store (trim);
        s.trimPending.store (1);
        ++changed;
    }
    return changed;
}

void MasterProcessor::applyMagic (int genre, int track)
{
    setCurrentProgram (magicBasePreset (genre, track));
    for (auto& s : magic (genre, track))
        if (auto* p = apvts.getParameter (s.id))
            p->setValueNotifyingHost (p->convertTo0to1 (s.value));
    magicNote = magicSummary (genre, track);
    magicGenre = genreIndex();
    magicTrack = trackType();
    setupDone.store (true);
    relearnRequest.store (true);
    resetMeterRequest.store (true);
    publish();
}

bool MasterProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::stereo()) return false;
    if (in != juce::AudioChannelSet::stereo() && in != juce::AudioChannelSet::mono()) return false;
    if (layouts.inputBuses.size() > 1)
    {
        const auto sc = layouts.getChannelSet (true, 1);
        if (! sc.isDisabled() && sc != juce::AudioChannelSet::stereo() && sc != juce::AudioChannelSet::mono()) return false;
    }
    return true;
}

msg::Curve MasterProcessor::currentTarget() const
{
    const int track = juce::jlimit (0, (int) kTrackTypes.size() - 1, (int) trackParam->load());
    if (track == 0)
        return kGenres[(size_t) juce::jlimit (0, (int) kGenres.size() - 1, (int) genreParam->load())].target;
    return kTrackTypes[(size_t) track].target;
}

void MasterProcessor::setCurrentProgram (int index)
{
    index = juce::jlimit (0, (int) kPresets.size() - 1, index);
    currentProgram = index;
    held.presetStarts();
    magicNote = {};

    // Everything back to default first, except your own EQ.
    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
            if (! presetLeavesAlone (rp->getParameterID()))
                rp->setValueNotifyingHost (rp->getDefaultValue());

    for (auto& s : kPresets[(size_t) index].settings)
        if (auto* p = apvts.getParameter (s.id))
            p->setValueNotifyingHost (p->convertTo0to1 (s.value));
    held.presetDone();
}

const juce::String MasterProcessor::getProgramName (int index)
{
    if (index < 0 || index >= (int) kPresets.size()) return {};
    return kPresets[(size_t) index].name;
}

void MasterProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("program", currentProgram, nullptr);
    state.setProperty ("setupDone", setupDone.load(), nullptr);
    state.setProperty ("magicNote", magicNote, nullptr);
    state.setProperty ("magicGenre", magicGenre, nullptr);
    state.setProperty ("magicTrack", magicTrack, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void MasterProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto state = juce::ValueTree::fromXml (*xml);
            currentProgram = juce::jlimit (0, (int) kPresets.size() - 1, (int) state.getProperty ("program", 1));
            // Projects saved before the quick setup existed count as set up.
            setupDone.store ((bool) state.getProperty ("setupDone", true));
            magicNote = state.getProperty ("magicNote", juce::String()).toString();
            magicGenre = (int) state.getProperty ("magicGenre", -1);
            magicTrack = (int) state.getProperty ("magicTrack", -1);
            apvts.replaceState (state);
            msg::snapParametersToState (apvts);
            publish();
        }
}

//==============================================================================
void MasterProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    spectrum.sampleRate = sr;
    maxChunk = std::max (64, std::min (samplesPerBlock, 2048));
    sidechain.assign ((size_t) std::max (samplesPerBlock, maxChunk) * 2, 0.0f);
    juce::dsp::ProcessSpec mono { sr, (juce::uint32) maxChunk, 1 };
    juce::dsp::ProcessSpec stereo { sr, (juce::uint32) maxChunk, 2 };

    const auto flat = Coefs::makePeakFilter (sr, 1000.0f, 1.0f, 1.0f);
    auto initFilter = [&] (Filter& f) { f.prepare (sr); f.snap (flat); };
    for (auto* f : { &subL, &subR, &liftMid, &phoneLp, &phoneHp, &phoneTop }) initFilter (*f);
    for (int c = 0; c < 2; ++c)
        for (auto* f : { &roomBand[c], &mudBand[c], &bassShelf[c], &airShelf[c] }) initFilter (*f);
    lastLowEnd = -1.0f;

    // Fixed stem filters: band passes for Make room and Clarity, and the Phone bass chain.
    const auto roomBp = Coefs::makeBandPass (sr, 2500.0f, 0.7f);
    const auto mudBp = Coefs::makeBandPass (sr, 300.0f, 1.0f);
    for (int c = 0; c < 2; ++c) { roomBand[c].snap (roomBp); mudBand[c].snap (mudBp); }
    phoneLp.snap (Coefs::makeLowPass (sr, 120.0f, 0.7071f));
    phoneHp.snap (Coefs::makeHighPass (sr, 150.0f, 0.7071f));
    phoneTop.snap (Coefs::makeLowPass (sr, std::min (1000.0f, (float) sr * 0.45f), 0.7071f));
    stemReady = false;

    roomLow.setType (juce::dsp::LinkwitzRileyFilterType::lowpass); roomLow.setCutoffFrequency (150.0f);
    roomLow.prepare (stereo); roomLow.reset();
    scEnv.setup (sr, 5.0f, 180.0f); scEnv.reset();
    mudEnv.setup (sr, 10.0f, 150.0f); mudEnv.reset();
    fullEnv.setup (sr, 10.0f, 150.0f); fullEnv.reset();
    shaper.prepare (sr);
    pubEnv.setup (sr, 2.0f, 60.0f); pubEnv.reset();
    pubLowEnv.setup (sr, 2.0f, 60.0f); pubLowEnv.reset();
    initFilter (pubLp);
    pubLp.snap (Coefs::makeLowPass (sr, 150.0f, 0.7071f));

    autoEq.prepare (sr);
    autoFilters.prepare (sr, 2);
    eq.prepare (sr);
    meter.prepare (sr);

    sideSplit.setType (juce::dsp::LinkwitzRileyFilterType::lowpass); sideSplit.setCutoffFrequency (120.0f);
    midAllpass.setType (juce::dsp::LinkwitzRileyFilterType::allpass); midAllpass.setCutoffFrequency (120.0f);
    sideSplit.prepare (mono); midAllpass.prepare (mono); sideSplit.reset(); midAllpass.reset();

    glue.env.setup (sr, 30.0f, 220.0f); glue.env.reset();
    lastGlue = -1.0f;

    hLow.setType (juce::dsp::LinkwitzRileyFilterType::lowpass);     hLow.setCutoffFrequency (150.0f);
    hHigh.setType (juce::dsp::LinkwitzRileyFilterType::lowpass);    hHigh.setCutoffFrequency (3000.0f);
    hAllpass.setType (juce::dsp::LinkwitzRileyFilterType::allpass); hAllpass.setCutoffFrequency (3000.0f);
    for (auto* x : { &hLow, &hHigh, &hAllpass }) { x->prepare (stereo); x->reset(); }
    hypeEnv[0].setup (sr, 10.0f, 160.0f);
    hypeEnv[1].setup (sr, 6.0f, 120.0f);
    hypeEnv[2].setup (sr, 3.0f, 90.0f);
    for (auto& e : hypeEnv) e.reset();

    oversampler.initProcessing ((size_t) maxChunk);
    oversampler.reset();
    limiter.prepare (sr, -1.0f);

    for (auto* s : { &sWidth, &sLowEnd, &sHype, &sWarmth, &sDrive, &sOut, &sPhone, &sTrim }) s->reset (sr, 0.05);
    smoothersPrimed = false;

    setLatencySamples ((int) std::round (oversampler.getLatencyInSamples()) + limiter.latencySamples());
    held.prepare (sr, getLatencySamples());
    jumps.prepare (sr);
}

void MasterProcessor::updateStemFilters (const float* st)
{
    // Only the tone controls (lift, bass, air) need new filters when they move.
    auto changed = [&] (int i) { return ! stemReady || std::abs (st[i] - lastStem[(size_t) i]) > 0.002f; };
    if (changed (kVocalLift))
        liftMid.set (Coefs::makePeakFilter (sr, 2500.0f, 0.8f, dbToGain (st[kVocalLift] * 6.0f)));
    if (changed (kBassLevel))
    {
        const auto c = Coefs::makeLowShelf (sr, 100.0f, 0.7071f, dbToGain (st[kBassLevel] * 6.0f));
        bassShelf[0].set (c); bassShelf[1].set (c);
    }
    if (changed (kAir))
    {
        const auto c = Coefs::makeHighShelf (sr, std::min (12000.0f, (float) sr * 0.42f), 0.7071f, dbToGain (st[kAir] * 6.0f));
        airShelf[0].set (c); airShelf[1].set (c);
    }
    for (size_t i = 0; i < lastStem.size(); ++i) lastStem[i] = st[i];
    stemReady = true;
}

//==============================================================================
void MasterProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const msg::unlock::Lock::Quiet quiet (lock, buffer, *this);
    msg::cleanInput (buffer);
    const int n = buffer.getNumSamples();
    if (n == 0 || buffer.getNumChannels() < 2) return;

    // Read the sidechain first: in some hosts it shares channels with the main buffer.
    bool hasSc = false;
    if (getBusCount (true) > 1)
        if (auto* scBus = getBus (true, 1); scBus != nullptr && scBus->isEnabled())
        {
            auto sc = getBusBuffer (buffer, true, 1);
            if (sc.getNumChannels() > 0)
            {
                if ((int) sidechain.size() < n) sidechain.resize ((size_t) n); // only if the host breaks its block size promise
                const float scale = 1.0f / (float) sc.getNumChannels();
                for (int i = 0; i < n; ++i)
                {
                    float m = 0.0f;
                    for (int c = 0; c < sc.getNumChannels(); ++c) m += sc.getSample (c, i);
                    sidechain[(size_t) i] = m * scale;
                }
                hasSc = true;
            }
        }

    const bool stereoIn = getMainBusNumInputChannels() > 1;
    if (! stereoIn) buffer.copyFrom (1, 0, buffer, 0, 0, n);

    if (relearnRequest.exchange (false)) autoEq.reset();
    if (resetMeterRequest.exchange (false)) meter.reset();

    float scPeak = 0.0f;
    if (hasSc) for (int i = 0; i < n; ++i) scPeak = std::max (scPeak, std::abs (sidechain[(size_t) i]));
    sidechainLevel.store (scPeak, std::memory_order_relaxed);

    // Song position, so linked copies can line up what they hear with each other.
    long long position = -1;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (pos->getIsPlaying())
                if (auto t = pos->getTimeInSamples()) position = std::max ((long long) 0, (long long) *t);

    for (int start = 0; start < n; start += msg::HeldParams::kStep)
    {
        const int len = std::min (msg::HeldParams::kStep, n - start);
        processChunk (buffer.getWritePointer (0, start), buffer.getWritePointer (1, start),
                      hasSc ? sidechain.data() + start : nullptr, len, position >= 0 ? position + start : -1);
    }
    publish();
}

void MasterProcessor::processChunk (float* L, float* R, const float* sc, int n, long long position)
{
    const bool fresh = held.update();
    if (held.listJumped()) jumps.jump();
    const float amount = amountParam->load() / 100.0f;
    float k[kKnobs.size()];
    for (size_t i = 0; i < kKnobs.size(); ++i)
        k[i] = juce::jlimit (0.0f, 1.0f, knobParams[i]->load() / 100.0f * amount);
    float st[kStemKnobs.size()];
    for (size_t i = 0; i < kStemKnobs.size(); ++i)
        st[i] = juce::jlimit (-1.0f, 1.0f, stemParams[i]->load() / 100.0f * amount);
    updateStemFilters (st);

    // Auto EQ: listen to the input, then update the EQ
    for (int i = 0; i < n; ++i) autoEq.push (0.5f * (L[i] + R[i]));
    autoEq.update (currentTarget(), k[kAutoEq], holdParam->load() > 0.5f, n);
    autoFilters.update (autoEq);
    const bool autoActive = ! autoFilters.isFlat();
    if (fresh) eq.update();

    if (std::abs (k[kLowEnd] - lastLowEnd) > 0.001f)
    {
        lastLowEnd = k[kLowEnd];
        const auto c = Coefs::makeHighPass (sr, 18.0f + lastLowEnd * 14.0f, 0.7071f);
        subL.set (c); subR.set (c);
    }
    if (std::abs (k[kGlue] - lastGlue) > 0.001f)
    {
        lastGlue = k[kGlue];
        glue.threshold = -10.0f - lastGlue * 12.0f;
        glue.ratio = 1.0f + lastGlue * 2.5f;
        glue.knee = 8.0f;
        glue.makeup = -glue.curveDb (-8.0f) * 0.5f;
    }

    sWidth.setTargetValue (k[kWidth]);
    sLowEnd.setTargetValue (k[kLowEnd]);
    sHype.setTargetValue (k[kHype]);
    sWarmth.setTargetValue (k[kWarmth]);
    sDrive.setTargetValue (dbToGain (k[kLoudness] * 16.0f));
    sOut.setTargetValue (dbToGain (outputParam->load()));
    sPhone.setTargetValue (std::max (0.0f, st[kPhoneBass]));
    sTrim.setTargetValue (dbToGain (trimParam->load()));
    if (! smoothersPrimed)
    {
        for (auto* s : { &sWidth, &sLowEnd, &sHype, &sWarmth, &sDrive, &sOut, &sPhone, &sTrim }) s->setCurrentAndTargetValue (s->getTargetValue());
        smoothersPrimed = true;
    }
    limiter.setCeiling (kCeilingDb[(size_t) juce::jlimit (0, 3, (int) ceilingParam->load())]);
    const bool monoCheck = monoParam->load() > 0.5f;

    const float room = std::max (0.0f, st[kRoom]);
    const int roomWhere = juce::jlimit (0, 2, (int) roomBandParam->load());
    const float clarity = std::max (0.0f, st[kClarity]);
    const float punch = st[kPunch];
    const bool liftOn = std::abs (st[kVocalLift]) > 0.002f;
    const bool bassOn = std::abs (st[kBassLevel]) > 0.002f;
    const bool airOn = std::abs (st[kAir]) > 0.002f;
    float maxRoomDb = 0.0f;

    // Link: with no sidechain plugged in, Make room listens to the linked track it should make room for.
    const int group = linkGroup(), track = trackType();
    const int roomSource = (sc == nullptr && room > 0.001f && group > 0) ? msg::link::roomSourceFor (track) : -1;
    const bool listenLow = msg::link::roomSourceIsLow (track);
    float linkedPeak = -1.0f;
    msg::link::Slot* me = slot >= 0 ? &msg::link::board()[(size_t) slot] : nullptr;

    for (int i = 0; i < n; ++i)
    {
        const float trim = sTrim.getNextValue();
        float l = L[i] * trim, r = R[i] * trim;

        // Tell the linked copies how loud this track is right now.
        {
            const float m = 0.5f * (l + r);
            const float lev = pubEnv.process (std::abs (m));
            const float lw = pubLowEnv.process (std::abs (pubLp.processSample (m)));
            if (me != nullptr)
            {
                if (position >= 0)
                {
                    const auto idx = (size_t) ((position + i) & (msg::link::kRing - 1));
                    me->level[idx].store (lev, std::memory_order_relaxed);
                    me->low[idx].store (lw, std::memory_order_relaxed);
                }
                if (i == n - 1) { me->levelNow.store (lev, std::memory_order_relaxed); me->lowNow.store (lw, std::memory_order_relaxed); }
            }
        }

        // Auto EQ, then your own EQ
        if (autoActive) { l = autoFilters.process (0, l); r = autoFilters.process (1, r); }
        l = eq.process (0, l);
        r = eq.process (1, r);
        spectrum.push (0.5f * (l + r));

        // ---- Stem tools
        // Make room: duck this track while the sidechain plays.
        float scIn = sc != nullptr ? std::abs (sc[i]) : 0.0f;
        if (roomSource >= 0)
        {
            const float v = msg::link::levelOf (group, roomSource, slot, position >= 0 ? position + i : -1, listenLow);
            if (v >= 0.0f) { scIn = v; linkedPeak = std::max (linkedPeak, v); }
        }
        const float scLevel = scEnv.process (scIn);
        if (room > 0.001f)
        {
            // 0 at -40 dB and below, full at -10 dB and above.
            const float drive = juce::jlimit (0.0f, 1.0f, (gainToDb (scLevel) + 40.0f) / 30.0f);
            if (roomWhere == 0)
            {
                const float cut = dbToGain (-8.0f * room * drive);
                const float bl = roomBand[0].processSample (l), br = roomBand[1].processSample (r);
                l += bl * (cut - 1.0f); r += br * (cut - 1.0f);
                maxRoomDb = std::max (maxRoomDb, 8.0f * room * drive);
            }
            else if (roomWhere == 1)
            {
                const float cut = dbToGain (-12.0f * room * drive);
                float lo, hi;
                roomLow.processSample (0, l, lo, hi); l = lo * cut + hi;
                roomLow.processSample (1, r, lo, hi); r = lo * cut + hi;
                maxRoomDb = std::max (maxRoomDb, 12.0f * room * drive);
            }
            else
            {
                const float cut = dbToGain (-12.0f * room * drive);
                l *= cut; r *= cut;
                maxRoomDb = std::max (maxRoomDb, 12.0f * room * drive);
            }
        }

        // Clarity: dip the muddy low mids only when they build up compared with the rest.
        if (clarity > 0.001f)
        {
            const float ml = mudBand[0].processSample (l), mr = mudBand[1].processSample (r);
            const float mud = mudEnv.process (std::max (std::abs (ml), std::abs (mr)));
            const float full = fullEnv.process (std::max (std::abs (l), std::abs (r)));
            const float over = gainToDb (mud + 1.0e-6f) - gainToDb (full + 1.0e-6f) + 9.0f; // mud louder than usual
            const float cut = dbToGain (-juce::jlimit (0.0f, 6.0f, over * 0.8f) * clarity);
            l += ml * (cut - 1.0f); r += mr * (cut - 1.0f);
        }

        // Vocal lift works on the middle only, where the lead vocal sits.
        if (liftOn || liftMid.busy())
        {
            float mid = 0.5f * (l + r);
            const float side = 0.5f * (l - r);
            mid = liftMid.processSample (mid);
            l = mid + side; r = mid - side;
        }
        if (bassOn || bassShelf[0].busy()) { l = bassShelf[0].processSample (l); r = bassShelf[1].processSample (r); }
        if (airOn || airShelf[0].busy()) { l = airShelf[0].processSample (l);  r = airShelf[1].processSample (r); }

        // Phone bass: distort the lowest part and add back the harmonics phones can play.
        const float ph = sPhone.getNextValue();
        {
            const float lowMono = phoneLp.processSample (0.5f * (l + r));
            if (ph > 0.001f)
            {
                const float drive = 4.0f + ph * 10.0f;
                const float sat = std::tanh (lowMono * drive);
                // Odd harmonics from the clipping, plus a little even harmonic for a rounder tone.
                float h = (sat + 0.35f * sat * sat) / std::sqrt (drive);
                h = phoneTop.processSample (phoneHp.processSample (h));
                l += h * ph * 1.6f; r += h * ph * 1.6f;
            }
        }

        // Punch: transient shaper
        {
            const float g = shaper.process (std::max (std::abs (l), std::abs (r)), punch);
            l *= g; r *= g;
        }

        // ---- Finish
        // Low end and width: bass in the middle, wider above it
        const float le = sLowEnd.getNextValue();
        if (le > 0.001f) { l = subL.processSample (l); r = subR.processSample (r); }
        float mid = 0.5f * (l + r), side = 0.5f * (l - r);
        float sLo, sHi;
        sideSplit.processSample (0, side, sLo, sHi);
        mid = midAllpass.processSample (0, mid);
        side = sHi * (1.0f + sWidth.getNextValue() * 0.7f) + sLo * (1.0f - le);
        l = mid + side; r = mid - side;

        // Glue
        const float gg = glue.process (std::max (std::abs (l), std::abs (r)));
        l *= gg; r *= gg;

        // Hype: three bands, lift quiet details, tame loud parts
        const float h = sHype.getNextValue();
        float bl[2][3];
        for (int c = 0; c < 2; ++c)
        {
            const float x = c == 0 ? l : r;
            float lo, rest, md, hi;
            hLow.processSample (c, x, lo, rest);
            hHigh.processSample (c, rest, md, hi);
            lo = hAllpass.processSample (c, lo);
            bl[c][0] = lo; bl[c][1] = md; bl[c][2] = hi;
        }
        if (h > 0.001f)
        {
            for (int b = 0; b < 3; ++b)
            {
                const float lv = gainToDb (hypeEnv[(size_t) b].process (std::max (std::abs (bl[0][b]), std::abs (bl[1][b]))));
                float gDb = 0.0f;
                if (lv > -20.0f) gDb -= (lv - (-20.0f)) * (1.0f - 1.0f / (1.0f + h * 3.0f));
                else if (lv < -38.0f && lv > -65.0f)
                {
                    const float fade = juce::jlimit (0.0f, 1.0f, (lv + 65.0f) / 10.0f);
                    gDb += std::min (h * 10.0f, (-38.0f - lv) * (1.0f - 1.0f / (1.0f + h * 2.0f))) * fade;
                }
                const float g = dbToGain (gDb * h * 0.8f + h * 2.0f);
                bl[0][b] *= g; bl[1][b] *= g;
            }
        }
        else
        {
            for (auto& e : hypeEnv) e.process (0.0f);
        }
        L[i] = bl[0][0] + bl[0][1] + bl[0][2];
        R[i] = bl[1][0] + bl[1][1] + bl[1][2];
    }
    roomReduction.store (maxRoomDb, std::memory_order_relaxed);
    linkedLevel.store (linkedPeak, std::memory_order_relaxed);
    if (me != nullptr && position >= 0) me->writtenUpTo.store (position + n, std::memory_order_release);

    // Warmth at double rate
    {
        float* chans[2] = { L, R };
        juce::dsp::AudioBlock<float> block (chans, 2, 0, (size_t) n);
        auto up = oversampler.processSamplesUp (block);
        const int un = (int) up.getNumSamples();
        float* ul = up.getChannelPointer (0);
        float* ur = up.getChannelPointer (1);
        for (int j = 0; j < un; ++j)
        {
            const float w = sWarmth.getCurrentValue();
            if ((j & 1) == 1) sWarmth.getNextValue();
            if (w > 0.001f)
            {
                const float kk = 0.05f + w * 1.2f;
                ul[j] = std::tanh (kk * ul[j]) / kk;
                ur[j] = std::tanh (kk * ur[j]) / kk;
            }
        }
        oversampler.processSamplesDown (block);
    }

    // Loudness and limiter, then the meter
    for (int i = 0; i < n; ++i)
    {
        const float d = sDrive.getNextValue();
        float l = L[i] * d, r = R[i] * d;
        limiter.process (l, r);
        const float o = sOut.getNextValue();
        l *= o; r *= o;
        if (monoCheck) { const float m = 0.5f * (l + r); l = r = m; }
        L[i] = l; R[i] = r;
    }
    jumps.process (L, R, n);
    held.fade (L, R, n);
    for (int i = 0; i < n; ++i) meter.process (L[i], R[i]);
}

juce::AudioProcessorEditor* MasterProcessor::createEditor() { return new MasterEditor (*this); }
