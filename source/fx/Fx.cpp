#include "fx/Fx.h"
#include "fx/Puller.h"
#include "msg/State.h"
#include "msg/Theme.h"
#include "BinaryData.h"

namespace msg::fx
{
namespace
{
const Param kMix { "mix", "Mix", "How much of the effect you hear. 100% is only the effect.", 0.0f, 100.0f, 100.0f, "%" };
const Param kOut { "output", "Output", "Final volume.", -24.0f, 12.0f, 0.0f, "dB" };

bool isSwitch (const Param& p) { return p.choices.size() == 2 && juce::String (p.choices[0]) == "Off"; }
} // namespace

juce::String showValue (const Param& p, float v)
{
    if (! p.choices.empty()) return p.choices[(size_t) juce::jlimit (0, (int) p.choices.size() - 1, juce::roundToInt (v))];
    const juce::String unit (p.unit);
    if (unit == "dB") return (v > 0.05f ? "+" : "") + juce::String (v, 1) + " dB";
    if (unit == "Hz") return v >= 1000.0f ? juce::String (v / 1000.0f, 1) + " kHz" : juce::String (v, v < 9.95f ? 1 : 0) + " Hz";
    if (unit == "ms") return v >= 1000.0f ? juce::String (v / 1000.0f, 1) + " s" : juce::String (juce::roundToInt (v)) + " ms";
    if (unit == "s") return juce::String (v, 1) + " s";
    if (unit == "min") return juce::String (juce::roundToInt (v)) + " min";
    const juce::String sign (p.minValue < 0.0f && juce::roundToInt (v) > 0 ? "+" : "");
    return sign + juce::String (juce::roundToInt (v)) + (unit == "%" ? "%" : unit == "st" ? " st" : "");
}

juce::AudioProcessorValueTreeState::ParameterLayout FxProcessor::createLayout (const Info& info)
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    auto add = [&] (const Param& p)
    {
        const juce::ParameterID id { p.id, 1 };
        if (isSwitch (p)) { layout.add (std::make_unique<juce::AudioParameterBool> (id, p.name, p.defaultValue > 0.5f)); return; }
        if (! p.choices.empty())
        {
            juce::StringArray names;
            for (auto* c : p.choices) names.add (c);
            layout.add (std::make_unique<juce::AudioParameterChoice> (id, p.name, names, (int) p.defaultValue));
            return;
        }
        const juce::String unit (p.unit);
        juce::NormalisableRange<float> range (p.minValue, p.maxValue, unit == "st" ? 1.0f : 0.1f);
        if (unit == "Hz" || unit == "ms") range.setSkewForCentre (std::sqrt (std::max (1.0f, p.minValue) * p.maxValue));
        layout.add (std::make_unique<juce::AudioParameterFloat> (id, p.name, range, p.defaultValue,
                        juce::AudioParameterFloatAttributes().withLabel (unit).withStringFromValueFunction ([p] (float v, int) { return showValue (p, v); })));
    };
    for (auto& p : info.params) add (p);
    if (info.mix == 1) add (kMix);
    add (kOut);
    return layout;
}

FxProcessor::FxProcessor (const Info& i, std::unique_ptr<Engine> e)
    : AudioProcessor (i.instrument ? BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)
                                   : BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                                      .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      info (i), engine (std::move (e)), apvts (*this, nullptr, "MSGFx", createLayout (i))
{
    for (auto& p : info.params)
    {
        raw.push_back (apvts.getRawParameterValue (p.id));
        stepped.push_back (! p.choices.empty() || juce::String (p.unit) == "st");
        smooth.push_back (p.defaultValue);
    }
    if (info.mix > 0) mixParam = apvts.getRawParameterValue (info.mix == 2 ? info.params[0].id : kMix.id);
    outParam = apvts.getRawParameterValue (kOut.id);
    for (auto& p : info.params) { knobs.push_back (apvts.getParameter (p.id)); isList.push_back (! p.choices.empty()); }
    knobs.push_back (info.mix == 1 ? apvts.getParameter (kMix.id) : nullptr); knobs.push_back (apvts.getParameter (kOut.id)); isList.push_back (false); isList.push_back (false);
    ties = std::make_unique<Tie[]> ((size_t) numSlots());
    setCurrentProgram (0);
}

int FxProcessor::slotOf (const juce::String& id) const
{
    if (id == kMix.id) return (int) info.params.size();
    if (id == kOut.id) return (int) info.params.size() + 1;
    return indexOf (id);
}

void FxProcessor::tie (int slot, int string, float reach)
{
    if (! canTie (slot)) return;
    if (string >= 0) strings::board();       // open it here, not on the sound thread
    auto& t = ties[(size_t) slot];
    t.reach = std::isfinite (reach) ? juce::jlimit (-1.0f, 1.0f, reach) : 0.5f;
    t.string = juce::jlimit (-1, strings::kStrings - 1, string);
    bool any = false;
    for (int k = 0; k < numSlots(); ++k) any = any || ties[(size_t) k].string.load() >= 0;
    anyTied = any;
}

int FxProcessor::indexOf (const juce::String& id) const
{
    for (size_t i = 0; i < info.params.size(); ++i) if (id == info.params[i].id) return (int) i;
    return -1;
}

bool FxProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    if (l.getMainOutputChannelSet() != juce::AudioChannelSet::stereo()) return false;
    const auto in = l.getMainInputChannelSet();
    return info.instrument ? in.isDisabled() : (in == juce::AudioChannelSet::stereo() || in == juce::AudioChannelSet::mono());
}

void FxProcessor::setCurrentProgram (int index)
{
    index = juce::jlimit (0, (int) info.presets.size() - 1, index);
    currentProgram = index;
    ++presetStarted;
    // Every control is moved once, straight to its new place. Otherwise you could hear a flash of the default sound.
    const auto& settings = info.presets[(size_t) index].settings;
    for (auto& s : settings) { juce::ignoreUnused (s); jassert (apvts.getParameter (s.first) != nullptr); }
    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p); rp != nullptr)
        {
            const float* wanted = nullptr;
            for (auto& s : settings) if (rp->getParameterID() == s.first) wanted = &s.second;
            if (wanted != nullptr) rp->setValueNotifyingHost (rp->convertTo0to1 (*wanted));
            else if (! engine->belongsToSong (rp->getParameterID())) rp->setValueNotifyingHost (rp->getDefaultValue());
        }
    ++presetDone;
    engine->presetChosen (index);
}

const juce::String FxProcessor::getProgramName (int index)
{
    if (index < 0 || index >= (int) info.presets.size()) return {};
    return info.presets[(size_t) index].name;
}

void FxProcessor::surpriseMe()
{
    auto& rng = juce::Random::getSystemRandom();
    // Start from a random preset and push it about, so the result is usually usable.
    setCurrentProgram (rng.nextInt ((int) info.presets.size()));
    for (size_t i = 0; i < info.params.size(); ++i)
    {
        auto* p = apvts.getParameter (info.params[i].id);
        if (i == 0 || engine->belongsToSong (info.params[i].id)) continue;
        if (stepped[i]) { if (rng.nextFloat() < 0.35f) p->setValueNotifyingHost (p->convertTo0to1 (p->convertFrom0to1 (rng.nextFloat()))); }
        else p->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, p->getValue() + (rng.nextFloat() - 0.5f) * 0.7f));
    }
    engine->surprise (rng);
}

void FxProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("program", currentProgram, nullptr);
    juce::ValueTree extra ("Extra");
    engine->save (extra);
    state.removeChild (state.getChildWithName ("Extra"), nullptr);
    state.appendChild (extra, nullptr);
    juce::ValueTree tied ("Strings");
    for (int k = 0; k < numSlots(); ++k)
        if (const int s = ties[(size_t) k].string.load(); s >= 0) tied.appendChild ({ "Tie", { { "knob", knobs[(size_t) k]->getParameterID() }, { "string", s }, { "reach", ties[(size_t) k].reach.load() } } }, nullptr);
    state.removeChild (state.getChildWithName ("Strings"), nullptr);
    if (tied.getNumChildren() > 0) state.appendChild (tied, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void FxProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto state = juce::ValueTree::fromXml (*xml);
            currentProgram = juce::jlimit (0, (int) info.presets.size() - 1, (int) state.getProperty ("program", 0));
            const auto extra = state.getChildWithName ("Extra").createCopy();
            state.removeChild (state.getChildWithName ("Extra"), nullptr);
            const auto tied = state.getChildWithName ("Strings").createCopy();
            state.removeChild (state.getChildWithName ("Strings"), nullptr);
            for (int k = 0; k < numSlots(); ++k) tie (k, -1, 0.5f);
            for (const auto& c : tied) tie (slotOf (c["knob"].toString()), (int) c["string"], (float) c["reach"]);
            apvts.replaceState (state);
            msg::snapParametersToState (apvts);
            if (extra.isValid()) engine->load (extra);
        }
}

//==============================================================================
void FxProcessor::prepareToPlay (double sampleRate, int)
{
    engine->sr = sampleRate;
    engine->prepare (sampleRate);
    const int lat = engine->latency();
    for (auto& d : dry) d.assign ((size_t) (lat + Engine::kChunk + 1), 0.0f);
    dryPos = 0;
    smoothing = 1.0f - std::exp (-(float) Engine::kChunk / (float) (sampleRate * 0.015));
    smoothingQuick = 1.0f - std::exp (-(float) Engine::kChunk / (float) (sampleRate * 0.004));
    primed = false;
    freePpq = 0.0;
    smoother.prepare (sampleRate);
    for (int c = 0; c < 2; ++c) dcIn[c] = dcOut[c] = 0.0f;
    dcKeep = 1.0f - (float) (juce::MathConstants<double>::twoPi * 4.0 / sampleRate);
    healWait = 0;
    dip = 1.0f; lately = 0.0f; presetSeen = presetDone.load();
    dipDown = (float) (1.0 / (sampleRate * 0.005)); dipUp = (float) (1.0 / (sampleRate * 0.010));
    wants.assign (raw.size(), 0.0f);
    setLatencySamples (lat);
}

// True while the old values must stay a moment longer, because the sound is still fading down.
bool FxProcessor::dipping (const float* wanted, bool pulled)
{
    if (! primed) { presetSeen = presetDone.load(); dip = 1.0f; return false; }
    bool change = presetDone.load() != presetSeen || presetStarted.load() != presetDone.load();
    if (! pulled) for (size_t i = 0; i < raw.size() && ! change; ++i) change = info.params[i].choices.size() > 2 && ! juce::exactlyEqual (wanted[i], smooth[i]);
    if (! change) return false;
    if (dip > 0.0f && lately > 1.0e-4f) return true;       // in silence there is nothing to fade
    if (presetDone.load() != presetSeen) primed = false;     // a preset arrives in one go
    presetSeen = presetDone.load();
    return false;
}

void FxProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const msg::unlock::Lock::Quiet quiet (lock, buffer, *this);
    const int n = buffer.getNumSamples();
    if (buffer.getNumChannels() < 2) return;
    if (info.instrument)
    {
        buffer.clear();
        keyboard.processNextMidiBuffer (midi, 0, n, true);
    }
    else if (getMainBusNumInputChannels() < 2) buffer.copyFrom (1, 0, buffer, 0, 0, n);
    if (n == 0) return;
    if (! info.instrument) cleanInput (buffer);
    engine->exporting.store (isNonRealtime(), std::memory_order_relaxed);

    Transport t;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) if (*b > 20.0 && *b < 400.0) t.bpm = *b;
            if (auto p = pos->getPpqPosition()) { t.ppq = *p; t.playing = pos->getIsPlaying(); }
            if (auto k = pos->getTimeInSamples()) t.seconds = (double) *k / getSampleRate();
            else if (auto q = pos->getTimeInSeconds()) t.seconds = *q;
            else t.seconds = t.ppq * 60.0 / t.bpm;
        }
    t.beatsPerSample = t.bpm / (60.0 * getSampleRate());
    if (! t.playing) t.ppq = freePpq;
    freePpq = t.ppq + t.beatsPerSample * n;

    const bool pulled = anyTied.load (std::memory_order_relaxed);
    const auto clock = pulled ? strings::clockNow() : 0u;

    auto notes = midi.cbegin();
    float* L = buffer.getWritePointer (0);
    float* R = buffer.getWritePointer (1);
    const int dryLen = (int) dry[0].size(), lat = engine->latency();
    for (int start = 0; start < n;)
    {
        int len = std::min (Engine::kChunk, n - start);
        if (info.instrument)
            for (; notes != midi.cend(); ++notes)
            {
                const auto m = (*notes);
                if (m.samplePosition > start) { len = std::min (len, m.samplePosition - start); break; }
                const auto msg = m.getMessage();
                if (msg.isNoteOn()) engine->noteOn (msg.getNoteNumber(), msg.getFloatVelocity());
                else if (msg.isNoteOff()) engine->noteOff (msg.getNoteNumber());
                else if (msg.isPitchWheel()) engine->pitchBend ((float) (msg.getPitchWheelValue() - 8192) / 8192.0f * 2.0f);
                else if (msg.isAllNotesOff() || msg.isAllSoundOff()) engine->allNotesOff();
            }

        // Where each string is now, worked out only when somebody asks.
        std::array<float, strings::kStrings> at; at.fill (-1.0f);
        auto moved = [&] (size_t slot, float value)
        {
            if (! pulled) return value;
            auto& k = ties[slot]; const int string = k.string.load (std::memory_order_relaxed);
            if (string < 0 || knobs[slot] == nullptr) return value;
            auto& y = at[(size_t) string]; auto& cord = strings::board()[string];
            if (y < 0.0f) y = strings::pulled (cord, clock) ? strings::valueAt (cord, t.ppq + t.beatsPerSample * len, t.playing) : 0.0f;
            const float x = juce::jlimit (0.0f, 1.0f, knobs[slot]->convertTo0to1 (value) + y * k.reach.load (std::memory_order_relaxed));
            k.shown.store (x, std::memory_order_relaxed);
            const float v = knobs[slot]->convertFrom0to1 (x);
            return slot < stepped.size() && stepped[slot] ? std::round (v) : v;
        };
        for (size_t i = 0; i < raw.size(); ++i) wants[i] = moved (i, raw[i]->load (std::memory_order_relaxed));
        const bool hold = dipping (wants.data(), pulled);
        const float s = hold ? 0.0f : primed ? smoothing : 1.0f, quick = hold ? 0.0f : primed ? smoothingQuick : 1.0f;
        if (! hold) for (size_t i = 0; i < raw.size(); ++i)
        {
            const float target = wants[i], speed = pulled && ties[i].string.load (std::memory_order_relaxed) >= 0 ? quick : s;
            if (stepped[i] && primed && ! juce::exactlyEqual (target, smooth[i])) { if (dip > 0.0f) smoother.jump(); }
            smooth[i] = stepped[i] ? target : std::abs (target - smooth[i]) < 1.0e-4f ? target : smooth[i] + (target - smooth[i]) * speed;
        }
        const float mixFrom = mixNow, outFrom = outNow;
        const float mixTo = mixParam != nullptr ? moved (info.mix == 2 ? 0 : raw.size(), mixParam->load()) / 100.0f : 1.0f, outTo = dbToGain (moved (raw.size() + 1, outParam->load()));
        mixNow = primed ? mixNow + (mixTo - mixNow) * s : mixTo;
        outNow = primed ? outNow + (outTo - outNow) * s : outTo;
        const float mix0 = primed ? mixFrom : mixNow, out0 = primed ? outFrom : outNow;
        const float evenTo = dbToGain (-engine->louder (smooth.data())), even0 = primed ? evenNow : evenTo;
        evenNow = evenTo;
        primed = true;

        for (int i = 0; i < len; ++i)
        {
            dry[0][(size_t) dryPos] = L[start + i];
            dry[1][(size_t) dryPos] = R[start + i];
            dryPos = (dryPos + 1) % dryLen;
        }
        engine->process (L + start, R + start, len, smooth.data(), t);
        t.ppq += t.beatsPerSample * len;
        t.seconds += len / getSampleRate();
        bool broken = false;

        for (int i = 0; i < len; ++i)
        {
            const float f = (float) (i + 1) / (float) len;
            const float mix = mix0 + (mixNow - mix0) * f, out = out0 + (outNow - out0) * f;
            const auto d = (size_t) ((dryPos - len + i - lat + dryLen * 2) % dryLen);
            const float even = even0 + (evenNow - even0) * f;
            float l = L[start + i] * even, r = R[start + i] * even;
            if (mixParam != nullptr) { l = dry[0][d] + (l - dry[0][d]) * mix; r = dry[1][d] + (r - dry[1][d]) * mix; }
            l *= out; r *= out;
            // Never send broken numbers or a dangerous level to your ears.
            if (! std::isfinite (l) || ! std::isfinite (r)) { l = r = 0.0f; broken = true; }
            if (info.instrument)
            {
                // Takes out the part below hearing, which only pushes the speaker to one side.
                float* x[2] = { &l, &r };
                for (int c = 0; c < 2; ++c) { const float y = *x[c] - dcIn[c] + dcKeep * dcOut[c]; dcIn[c] = *x[c]; dcOut[c] = y; *x[c] = y; }
            }
            L[start + i] = l; R[start + i] = r;
        }
        smoother.process (L + start, R + start, len);
        lately *= 0.995f;
        for (int i = 0; i < len; ++i)
        {
            lately = std::max (lately, std::max (std::abs (L[start + i]), std::abs (R[start + i])));
            if (hold) dip = std::max (0.0f, dip - dipDown); else if (dip < 1.0f) dip = std::min (1.0f, dip + dipUp); else continue;
            const float g = dip * dip * (3.0f - 2.0f * dip); L[start + i] *= g; R[start + i] *= g;
        }
        // Should a plugin ever break by itself, start it again instead of staying silent.
        healWait = std::max (0, healWait - len);
        if (broken && healWait == 0) { engine->prepare (engine->sr); healWait = (int) engine->sr; }
        for (int i = 0; i < len; ++i)
        {
            float l = L[start + i], r = R[start + i];
            if (info.instrument) { l = softCeiling (l); r = softCeiling (r); }
            else { l = juce::jlimit (-4.0f, 4.0f, l); r = juce::jlimit (-4.0f, 4.0f, r); }
            L[start + i] = l; R[start + i] = r;
            const float v = 0.5f * (l + r);
            if (std::abs (v) > std::abs (scopePeak)) scopePeak = v;
            if (++scopeCount >= 48)
            {
                const int p = scopePos.load (std::memory_order_relaxed);
                scope[(size_t) p].store (scopePeak, std::memory_order_relaxed);
                scopePos.store ((p + 1) % kScope, std::memory_order_relaxed);
                scopeCount = 0; scopePeak = 0.0f;
            }
        }
        start += len;
    }
    if (info.instrument) midi.clear();
}

//==============================================================================
namespace
{
// The little dot under a knob. Click it to tie the knob to a string, drag it to say how far the string moves it.
class StringDot : public juce::Component, public juce::SettableTooltipClient
{
public:
    StringDot (FxProcessor& p, int s) : proc (p), slot (s) { setTooltip ("Click to let a string move this knob. Strings come from Puppet Strings, Copycat, Chaos Goblin and One Finger."); setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    bool hitTest (int x, int y) override { return centre().getDistanceFrom ({ (float) x, (float) y }) < size() + 4.0f; }
    void update (bool anyPulled)
    {
        const int s = proc.tieOf (slot).string.load(); const float x = proc.tieOf (slot).shown.load(), reach = proc.tieOf (slot).reach.load(), base = proc.parameterOf (slot)->getValue(); const bool show = anyPulled || s >= 0;
        if (s == string && show == visible && std::abs (reach - lastReach) < 0.001f && std::abs (base - lastBase) < 0.001f && (s < 0 || calm::on() || std::abs (x - lastX) < 0.002f)) return;
        string = s; visible = show; lastX = x; lastReach = reach; lastBase = base; repaint();
    }
    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat(); const float a0 = 1.2f * juce::MathConstants<float>::pi, a1 = 2.8f * juce::MathConstants<float>::pi, radius = r.getWidth() * 0.5f - 2.5f; const auto c = centre(); const float d = size();
        if (string >= 0)
        {
            const float to = juce::jlimit (0.0f, 1.0f, lastBase + lastReach), f = a0 + (a1 - a0) * std::min (lastBase, to), e = a0 + (a1 - a0) * std::max (lastBase, to); juce::Path p; p.addCentredArc (r.getCentreX(), r.getCentreY(), radius, radius, 0, f, e, true);
            g.setColour (stringColour (string)); g.strokePath (p, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            if (! calm::on()) { const float w = a0 + (a1 - a0) * juce::jlimit (0.0f, 1.0f, lastX); const juce::Point<float> q (r.getCentreX() + radius * std::sin (w), r.getCentreY() - radius * std::cos (w)); const auto b = juce::Rectangle<float> (9, 9).withCentre (q).constrainedWithin (r); g.setColour (colours::ink); g.fillEllipse (b); }
        }
        if (string < 0 && ! visible && ! isMouseOver()) return;
        const auto b = juce::Rectangle<float> (d * 2, d * 2).withCentre (c).reduced (1.5f); g.setColour (string >= 0 ? stringColour (string) : colours::paper); g.fillEllipse (b); g.setColour (colours::ink); g.drawEllipse (b, 2.0f);
    }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseDown (const juce::MouseEvent&) override { from = proc.tieOf (slot).reach.load(); dragged = false; }
    void mouseDrag (const juce::MouseEvent& e) override { if (string < 0 || ! e.mouseWasDraggedSinceMouseDown()) return; dragged = true; proc.tie (slot, string, from - (float) e.getDistanceFromDragStartY() / 120.0f); update (true); }
    void mouseUp (const juce::MouseEvent&) override { if (! dragged) showMenu(); }
private:
    float size() const { return getWidth() > 120 ? 10.0f : 7.0f; }
    juce::Point<float> centre() const { return { (float) getWidth() * 0.5f, (float) getHeight() - size() - (getWidth() > 120 ? 8.0f : 1.0f) }; }
    void showMenu()
    {
        juce::PopupMenu m; auto& b = strings::board(); const auto now = strings::clockNow(); m.addSectionHeader ("Which string moves this knob?"); m.addItem (1, "None", true, string < 0);
        for (int k = 0; k < strings::kStrings; ++k) { const bool on = strings::pulled (b[k], now); juce::PopupMenu::Item i (juce::String (strings::nameOf (k)) + (on ? juce::String (" (") + strings::pullerOf (b[k].who.load()) + ")" : juce::String())); i.setID (10 + k); i.setTicked (k == string); i.setColour (on ? stringColour (k).darker (0.35f) : colours::mute); m.addItem (i); }
        if (string >= 0) { m.addSectionHeader ("How far? You can also drag the dot."); static const char* n[] = { "Up a little", "Up half way", "Up all the way", "Down a little", "Down half way", "Down all the way" }; for (int k = 0; k < 6; ++k) m.addItem (30 + k, n[k], true, std::abs (proc.tieOf (slot).reach.load() - reachOf (k)) < 0.02f); }
        juce::Component::SafePointer<StringDot> me (this);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [me] (int id) { if (me != nullptr) me->picked (id); });
    }
    static float reachOf (int k) { static const float r[] = { 0.2f, 0.5f, 1.0f, -0.2f, -0.5f, -1.0f }; return r[k]; }
    void picked (int id)
    {
        if (id == 1) proc.tie (slot, -1, 0.5f);
        else if (id >= 30) proc.tie (slot, string, reachOf (id - 30));
        else if (id >= 10) proc.tie (slot, id - 10, string >= 0 ? proc.tieOf (slot).reach.load() : proc.parameterOf (slot)->getValue() > 0.5f ? -0.5f : 0.5f);
        if (id > 0) { proc.updateHostDisplay (juce::AudioProcessor::ChangeDetails().withNonParameterStateChanged (true)); update (true); }
    }
    FxProcessor& proc; const int slot; int string = -1; bool visible = false, dragged = false; float lastX = 0, lastReach = 0, lastBase = 0, from = 0;
};

class FxContent : public juce::Component, private juce::Timer
{
public:
    static constexpr int baseH = 740;
    const int baseW;

    explicit FxContent (FxProcessor& p)
        : baseW (p.info.width), proc (p), top (p, juce::ImageCache::getFromMemory (BinaryData::logo_png, BinaryData::logo_pngSize), p.info.name),
          tabs (names (p.info)), keys (p.keyboard, juce::MidiKeyboardComponent::horizontalKeyboard)
    {
        addAndMakeVisible (top);
        top.onPresetChosen = [this] { repaint(); };
        if (proc.info.tabs.size() > 1) addAndMakeVisible (tabs);
        tabs.onChange = [this] (int i) { showPage (i); };

        const auto& big = proc.info.params[0];
        bigKnob.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        bigKnob.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        bigKnob.setTooltip (big.description);
        bigKnob.onValueChange = [this] { repaint (0, 76, 330, 260); };
        addAndMakeVisible (bigKnob);
        bigAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, big.id, bigKnob);
        bigKnob.setDoubleClickReturnValue (true, big.defaultValue);
        if (proc.canTie (0)) { bigDot = std::make_unique<StringDot> (proc, 0); addAndMakeVisible (*bigDot); dots.push_back (bigDot.get()); }

        surprise.onClick = [this] { proc.surpriseMe(); shownProgram = -1; };
        surprise.setTooltip ("Changes the knobs at random. Click until you like it.");
        addChildComponent (surprise); surprise.setVisible (proc.info.surprise);
        more.setTooltip ("Calm View hides the extra controls. They still work.");
        more.onClick = [this] { showAll = ! showAll; arrange(); };
        addChildComponent (more);

        for (size_t t = 0; t < proc.info.tabs.size(); ++t) addChildComponent (pages.add (new juce::Component()));
        for (size_t i = 1; i < proc.info.params.size(); ++i) addCell (proc.info.params[i], proc.info.params[i].tab);
        const int last = (int) proc.info.tabs.size() - 1;
        if (proc.info.mix == 1) addCell (kMix, last);
        addCell (kOut, last);

        extra = proc.engine->createExtra (proc);
        if (extra != nullptr) pages[proc.info.extraTab]->addAndMakeVisible (*extra);
        if (proc.info.instrument)
        {
            keys.setAvailableRange (24, 96);
            keys.setLowestVisibleKey (36);
            keys.setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, colours::pink);
            keys.setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, colours::yellow);
            addAndMakeVisible (keys);
        }
        showPage (0);
        setSize (baseW, baseH);
        timerCallback();
        startTimerHz (25);
    }

    void resized() override
    {
        top.setBounds (0, 0, baseW, 76);
        bigKnob.setBounds (330 / 2 - 90, 90, 180, 180); if (bigDot != nullptr) bigDot->setBounds (bigKnob.getBounds().expanded (7));
        surprise.setBounds (16, baseH - 56, 296, 42); more.setBounds (surprise.getBounds());
        const bool fewer = calm::on() && ! showAll;
        auto right = juce::Rectangle<int> (350, 92, baseW - 350 - 14, baseH - 92 - 12);
        if (proc.info.tabs.size() > 1) { tabs.setBounds (right.removeFromTop (46).withTrimmedRight (4)); right.removeFromTop (14); }
        if (proc.info.instrument)
        {
            keys.setBounds (right.removeFromBottom (78).withTrimmedRight (4));
            keys.setKeyWidth ((float) keys.getWidth() / 43.0f);
            right.removeFromBottom (10);
        }
        for (int t = 0; t < pages.size(); ++t)
        {
            pages[t]->setBounds (right);
            auto area = right.withZeroOrigin();
            if (extra != nullptr && t == proc.info.extraTab)
            {
                extra->setBounds (area.removeFromTop (proc.info.extraHeight));
                area.removeFromTop (10);
            }
            juce::Array<juce::Component*> items;
            for (auto& c : cells) if (c.tab == t) { const bool shown = ! fewer || items.size() < kFew; c.component->setVisible (shown); if (shown) items.add (c.component.get()); }
            if (items.isEmpty()) continue;
            // Pick a grid that leaves enough room for the descriptions.
            const int count = items.size();
            const int cols = count <= 4 ? (count <= 2 ? 2 : count) : count <= 6 || count == 9 ? 3 : 4;
            const int rows = (count + cols - 1) / cols;
            if (fewer) area.setHeight (std::min (area.getHeight(), rows * 260));      // no very tall cards
            layoutGrid (items, area, cols, rows);
            const float ch = (float) items[0]->getHeight(), size = ch < 150.0f ? 12.5f : ch < 190.0f ? 13.5f : ch < 240.0f ? 15.0f : 17.0f;
            for (auto* i : items)
            {
                if (auto* k = dynamic_cast<KnobCell*> (i)) k->setDescriptionSize (size);
                if (auto* k = dynamic_cast<ChoiceCell*> (i)) k->setDescriptionSize (size);
                if (auto* k = dynamic_cast<ToggleCell*> (i)) k->setDescriptionSize (size);
            }
        }
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (colours::paper);
        g.setColour (colours::tealLt);
        g.fillRect (0, 76, 330, baseH - 76);
        g.setColour (colours::ink);
        g.fillRect (328, 76, 3, baseH - 76);

        const auto& big = proc.info.params[0];
        g.setFont (font (32.0f, true));
        g.drawText (showValue (big, (float) bigKnob.getValue()), 0, 264, 330, 38, juce::Justification::centred);
        g.setFont (font (15.0f, true));
        g.drawText (big.name, 0, 300, 330, 20, juce::Justification::centred);

        const auto& pr = proc.info.presets[(size_t) juce::jlimit (0, proc.getNumPrograms() - 1, proc.getCurrentProgram())];
        drawCard (g, { 16.0f, 330.0f, 300.0f, 172.0f });
        g.setColour (colours::ink);
        g.setFont (font (14.0f));
        g.drawFittedText (proc.info.tagline, 30, 340, 270, 70, juce::Justification::topLeft, 4, 1.0f);
        g.setColour (colours::pink.darker (0.4f));
        g.setFont (font (16.0f, true));
        g.drawText (pr.name, 30, 416, 270, 20, juce::Justification::left);
        g.setColour (colours::mute);
        g.setFont (font (13.5f));
        g.drawFittedText (pr.description, 30, 438, 270, 52, juce::Justification::topLeft, 3, 1.0f);

        const auto card = pictureArea();
        drawCard (g, card, colours::yellow);
        const auto inside = card.reduced (14.0f, 12.0f).withTrimmedRight (4.0f).withTrimmedBottom (4.0f);
        juce::Graphics::ScopedSaveState save (g);
        if (! proc.engine->draw (g, inside)) { if (calm::on()) drawLevel (g, inside); else drawWave (g, inside); }
    }

private:
    struct Cell { int tab; std::unique_ptr<juce::Component> component; };

    static juce::StringArray names (const Info& i) { juce::StringArray s; for (auto* t : i.tabs) s.add (t); return s; }
    juce::Rectangle<float> pictureArea() const { return { 16.0f, 512.0f, 300.0f, proc.info.surprise || more.isVisible() ? 162.0f : 216.0f }; }

    void addCell (const Param& p, int tab)
    {
        std::unique_ptr<juce::Component> c;
        if (isSwitch (p)) c = std::make_unique<ToggleCell> (proc.apvts, p.id, p.name, p.description, "On", "Off");
        else if (! p.choices.empty()) c = std::make_unique<ChoiceCell> (proc.apvts, p.id, p.name, p.description);
        else
        {
            auto k = std::make_unique<KnobCell> (proc.apvts, p.id, p.name, p.description, p.defaultValue);
            if (const int slot = proc.slotOf (p.id); proc.canTie (slot)) { auto d = std::make_unique<StringDot> (proc, slot); dots.push_back (d.get()); k->putOver (std::move (d)); }
            c = std::move (k);
        }
        pages[tab]->addAndMakeVisible (*c);
        cells.push_back ({ tab, std::move (c) });
    }

    void drawWave (juce::Graphics& g, juce::Rectangle<float> r)
    {
        g.setColour (colours::ink);
        g.setFont (font (14.0f, true));
        g.drawText ("What is coming out", r.removeFromTop (20.0f), juce::Justification::left);
        const int points = 270, end = proc.scopePos.load (std::memory_order_relaxed);
        juce::Path wave;
        for (int i = 0; i < points; ++i)
        {
            const float v = proc.scope[(size_t) ((end - points * 3 + i * 3 + FxProcessor::kScope * 2) % FxProcessor::kScope)].load (std::memory_order_relaxed);
            const float x = r.getX() + r.getWidth() * (float) i / (float) (points - 1);
            const float h = std::max (1.0f, std::min (1.0f, std::abs (v)) * r.getHeight() * 0.48f);
            wave.addRectangle (x, r.getCentreY() - h, r.getWidth() / (float) points + 0.3f, h * 2.0f);
        }
        g.setColour (colours::pink);
        g.fillPath (wave);
    }

    // Calm View has one slow bar instead of the wave.
    void drawLevel (juce::Graphics& g, juce::Rectangle<float> r)
    {
        g.setColour (colours::ink); g.setFont (font (14.0f, true)); g.drawText ("How loud it is", r.removeFromTop (20.0f), juce::Justification::left);
        const auto b = r.withSizeKeepingCentre (r.getWidth(), 26.0f); g.setColour (colours::paper); g.fillRoundedRectangle (b, 10.0f);
        g.setColour (colours::teal); g.fillRoundedRectangle (b.withWidth (std::max (20.0f, b.getWidth() * juce::jlimit (0.0f, 1.0f, slow))), 10.0f); g.setColour (colours::ink); g.drawRoundedRectangle (b, 10.0f, 2.0f);
    }

    void lookAndFeelChanged() override { showAll = false; arrange(); }
    void arrange()
    {
        bool hides = false; for (int t = 0; t < pages.size(); ++t) { int n = 0; for (auto& c : cells) n += c.tab == t ? 1 : 0; hides = hides || n > kFew; }
        more.setVisible (calm::on() && hides); surprise.setVisible (proc.info.surprise && ! more.isVisible()); more.setButtonText (showAll ? "Show fewer controls" : "Show all controls"); resized(); repaint();
    }

    void showPage (int index) { for (int i = 0; i < pages.size(); ++i) pages[i]->setVisible (i == index); }

    void timerCallback() override
    {
        if (proc.getCurrentProgram() != shownProgram) { shownProgram = proc.getCurrentProgram(); top.refresh(); repaint(); }
        float peak = 0.0f; const int end = proc.scopePos.load (std::memory_order_relaxed);
        for (int i = 1; i <= 40; ++i) peak = std::max (peak, std::abs (proc.scope[(size_t) ((end - i + FxProcessor::kScope) % FxProcessor::kScope)].load (std::memory_order_relaxed)));
        slow += (peak - slow) * 0.06f;
        bool any = false; const auto now = strings::clockNow(); for (int k = 0; k < strings::kStrings; ++k) any = any || strings::pulled (strings::board()[k], now);
        for (auto* d : dots) d->update (any);
        repaint (pictureArea().toNearestInt());
    }

    FxProcessor& proc;
    TopBar top;
    Tabs tabs;
    juce::MidiKeyboardComponent keys;
    juce::Slider bigKnob;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> bigAttachment;
    juce::TextButton surprise { "Surprise me" }, more { "Show all controls" };
    static constexpr int kFew = 4;
    bool showAll = false;
    float slow = 0.0f;
    juce::OwnedArray<juce::Component> pages;
    std::vector<Cell> cells;
    std::vector<StringDot*> dots;
    std::unique_ptr<StringDot> bigDot;
    std::unique_ptr<juce::Component> extra;
    int shownProgram = -1;
    juce::TooltipWindow tooltips { this, 600 };
};
} // namespace

juce::AudioProcessorEditor* FxProcessor::createEditor() { return new ScaledEditor<FxContent> (*this, *this); }
} // namespace msg::fx
