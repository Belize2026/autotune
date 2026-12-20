#include "master/MasterProcessor.h"
#include "master/MasterEditor.h"

using namespace msg;
using namespace msg::master;

juce::AudioProcessorValueTreeState::ParameterLayout MasterProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    auto addKnob = [&] (const KnobInfo& p)
    {
        const juce::String unit (p.unit);
        auto attrs = juce::AudioParameterFloatAttributes()
                         .withLabel (unit)
                         .withStringFromValueFunction ([unit] (float v, int)
                         {
                             if (unit == "dB") return juce::String (v, 1) + " dB";
                             return juce::String (juce::roundToInt (v));
                         });
        layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { p.id, 1 }, p.name,
                        juce::NormalisableRange<float> (p.minValue, p.maxValue, 0.1f), p.defaultValue, attrs));
    };
    juce::StringArray genres, ceilings;
    for (auto& g : kGenres) genres.add (g.name);
    for (auto* c : kCeilingNames) ceilings.add (c);

    addKnob (kAmount);
    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { kGenreId, 1 }, "Genre", genres, 1));
    for (auto& k : kKnobs) addKnob (k);
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { kHoldId, 1 }, "Hold EQ", false));
    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { kCeilingId, 1 }, "Ceiling", ceilings, 0));
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { kMonoId, 1 }, "Mono Check", false));
    addKnob (kOutput);
    return layout;
}

MasterProcessor::MasterProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "MSGMaster", createLayout())
{
    amountParam = apvts.getRawParameterValue (kAmount.id);
    genreParam = apvts.getRawParameterValue (kGenreId);
    for (size_t i = 0; i < kKnobs.size(); ++i) knobParams[i] = apvts.getRawParameterValue (kKnobs[i].id);
    holdParam = apvts.getRawParameterValue (kHoldId);
    ceilingParam = apvts.getRawParameterValue (kCeilingId);
    monoParam = apvts.getRawParameterValue (kMonoId);
    outputParam = apvts.getRawParameterValue (kOutput.id);
    setCurrentProgram (1);
}

bool MasterProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo()
        && (in == juce::AudioChannelSet::stereo() || in == juce::AudioChannelSet::mono());
}

void MasterProcessor::setCurrentProgram (int index)
{
    index = juce::jlimit (0, (int) kPresets.size() - 1, index);
    currentProgram = index;
    const auto& pr = kPresets[(size_t) index];
    auto set = [this] (const char* id, float value)
    {
        if (auto* p = apvts.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
    };
    set (kGenreId, (float) pr.genre);
    for (size_t i = 0; i < kKnobs.size(); ++i) set (kKnobs[i].id, pr.knobs[i]);
    set (kAmount.id, 100.0f);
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
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void MasterProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto state = juce::ValueTree::fromXml (*xml);
            currentProgram = juce::jlimit (0, (int) kPresets.size() - 1, (int) state.getProperty ("program", 1));
            apvts.replaceState (state);
        }
}

//==============================================================================
void MasterProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    maxChunk = std::max (64, std::min (samplesPerBlock, 2048));
    juce::dsp::ProcessSpec mono { sr, (juce::uint32) maxChunk, 1 };
    juce::dsp::ProcessSpec stereo { sr, (juce::uint32) maxChunk, 2 };

    const auto flat = Coefs::makePeakFilter (sr, 1000.0f, 1.0f, 1.0f);
    for (auto* arr : { &eqL, &eqR })
        for (auto& f : *arr) { f.coefficients = new juce::dsp::IIR::Coefficients<float> (flat); f.prepare (mono); f.reset(); }
    eqShown.fill (1000.0f); // force first update
    for (auto* f : { &subL, &subR }) { f->coefficients = new juce::dsp::IIR::Coefficients<float> (flat); f->prepare (mono); f->reset(); }
    lastLowEnd = -1.0f;

    autoEq.prepare (sr);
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

    for (auto* s : { &sWidth, &sLowEnd, &sHype, &sWarmth, &sDrive, &sOut }) s->reset (sr, 0.05);

    setLatencySamples ((int) std::round (oversampler.getLatencyInSamples()) + limiter.latencySamples());
}

void MasterProcessor::updateEqFilters()
{
    for (int b = 0; b < kNumBands; ++b)
    {
        const float gDb = autoEq.gain (b);
        if (std::abs (gDb - eqShown[(size_t) b]) < 0.05f) continue;
        eqShown[(size_t) b] = gDb;
        const float hz = std::min (kBandHz[(size_t) b], (float) sr * 0.45f);
        std::array<float, 6> c;
        if (b == 0) c = Coefs::makeLowShelf (sr, 45.0f, 0.7071f, dbToGain (gDb));
        else if (b == kNumBands - 1) c = Coefs::makeHighShelf (sr, std::min (11000.0f, (float) sr * 0.45f), 0.7071f, dbToGain (gDb));
        else c = Coefs::makePeakFilter (sr, hz, 1.2f, dbToGain (gDb));
        *eqL[(size_t) b].coefficients = c;
        *eqR[(size_t) b].coefficients = c;
    }
}

//==============================================================================
void MasterProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    if (n == 0 || buffer.getNumChannels() < 2) return;
    const bool stereoIn = getTotalNumInputChannels() > 1;
    if (! stereoIn) buffer.copyFrom (1, 0, buffer, 0, 0, n);

    if (relearnRequest.exchange (false)) autoEq.reset();
    if (resetMeterRequest.exchange (false)) meter.reset();

    for (int start = 0; start < n; start += maxChunk)
    {
        const int len = std::min (maxChunk, n - start);
        processChunk (buffer.getWritePointer (0, start), buffer.getWritePointer (1, start), len, stereoIn);
    }
}

void MasterProcessor::processChunk (float* L, float* R, int n, bool)
{
    const float amount = amountParam->load() / 100.0f;
    float k[kKnobs.size()];
    for (size_t i = 0; i < kKnobs.size(); ++i)
        k[i] = juce::jlimit (0.0f, 1.0f, knobParams[i]->load() / 100.0f * amount);

    // Auto EQ: listen to the input, then update the EQ
    for (int i = 0; i < n; ++i) autoEq.push (0.5f * (L[i] + R[i]));
    autoEq.update ((int) genreParam->load(), k[kAutoEq], holdParam->load() > 0.5f, n);
    updateEqFilters();

    if (std::abs (k[kLowEnd] - lastLowEnd) > 0.001f)
    {
        lastLowEnd = k[kLowEnd];
        const auto c = Coefs::makeHighPass (sr, 18.0f + lastLowEnd * 14.0f, 0.7071f);
        *subL.coefficients = c; *subR.coefficients = c;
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
    limiter.setCeiling (kCeilingDb[(size_t) juce::jlimit (0, 3, (int) ceilingParam->load())]);
    const bool monoCheck = monoParam->load() > 0.5f;

    for (int i = 0; i < n; ++i)
    {
        float l = L[i], r = R[i];

        // Auto EQ
        for (int b = 0; b < kNumBands; ++b)
        {
            l = eqL[(size_t) b].processSample (l);
            r = eqR[(size_t) b].processSample (r);
        }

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
        meter.process (l, r);
        L[i] = l; R[i] = r;
    }
}

juce::AudioProcessorEditor* MasterProcessor::createEditor() { return new MasterEditor (*this); }
