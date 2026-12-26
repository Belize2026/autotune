#pragma once
#include "msg/GlideFilter.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "msg/AutoEQ.h"

// A 6-band EQ shared by MSG and the Master Enhancer:
// low cut, low shelf, two bells, high shelf and high cut.
namespace msg::eq
{
enum Kind { lowCut, lowShelf, bell, highShelf, highCut };

struct BandInfo
{
    const char* name;
    Kind kind;
    const char* freqId;
    const char* gainId; // nullptr for the cut bands
    const char* qId;    // nullptr unless it is a bell
    float fMin, fMax, fDefault;
    const char* description;
};

inline constexpr int kNumEqBands = 6;
inline constexpr std::array<BandInfo, kNumEqBands> kBands {{
    { "Low cut",  lowCut,    "eqlcf", nullptr, nullptr, 20.0f, 1000.0f, 20.0f,
      "Removes everything below this point. Use it to clear rumble and mud. All the way left is off." },
    { "Low",      lowShelf,  "eq1f", "eq1g", nullptr,   30.0f, 500.0f, 100.0f,
      "Turns the bass and body up or down." },
    { "Low mid",  bell,      "eq2f", "eq2g", "eq2q",   100.0f, 2000.0f, 350.0f,
      "Boxy and muddy sound lives here. A small cut often makes things clearer." },
    { "High mid", bell,      "eq3f", "eq3g", "eq3q",   500.0f, 10000.0f, 3000.0f,
      "Presence and bite. Boost to bring something forward, cut if it sounds harsh." },
    { "High",     highShelf, "eq4f", "eq4g", nullptr, 1000.0f, 18000.0f, 10000.0f,
      "Shine and air on top." },
    { "High cut", highCut,   "eqhcf", nullptr, nullptr, 1000.0f, 20000.0f, 20000.0f,
      "Removes everything above this point. Makes things darker or more lo-fi. All the way right is off." },
}};

inline constexpr float kMaxGain = 18.0f;

inline juce::NormalisableRange<float> logRange (float lo, float hi)
{
    return { lo, hi,
             [] (float start, float end, float t) { return start * std::pow (end / start, t); },
             [] (float start, float end, float v) { return std::log (v / start) / std::log (end / start); },
             [] (float start, float end, float v) { return juce::jlimit (start, end, v); } };
}

inline juce::String hzText (float hz)
{
    return hz >= 1000.0f ? juce::String (hz / 1000.0f, hz >= 10000.0f ? 1 : 2) + " kHz" : juce::String (juce::roundToInt (hz)) + " Hz";
}

inline void addParams (juce::AudioProcessorValueTreeState::ParameterLayout& layout)
{
    for (auto& b : kBands)
    {
        const juce::String name (b.name);
        layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { b.freqId, 1 }, "EQ " + name + " Freq",
                        logRange (b.fMin, b.fMax), b.fDefault,
                        juce::AudioParameterFloatAttributes().withLabel ("Hz")
                            .withStringFromValueFunction ([] (float v, int) { return hzText (v); })));
        if (b.gainId != nullptr)
            layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { b.gainId, 1 }, "EQ " + name + " Gain",
                            juce::NormalisableRange<float> (-kMaxGain, kMaxGain, 0.1f), 0.0f,
                            juce::AudioParameterFloatAttributes().withLabel ("dB")
                                .withStringFromValueFunction ([] (float v, int) { return (v > 0.05f ? "+" : "") + juce::String (v, 1) + " dB"; })));
        if (b.qId != nullptr)
            layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { b.qId, 1 }, "EQ " + name + " Width",
                            logRange (0.3f, 8.0f), 1.0f,
                            juce::AudioParameterFloatAttributes()
                                .withStringFromValueFunction ([] (float v, int) { return juce::String (v, 2); })));
    }
}

// The values of every band, read from the parameters.
struct Settings
{
    std::array<float, kNumEqBands> freq {}, gain {}, q {};

    static Settings read (juce::AudioProcessorValueTreeState& s)
    {
        Settings out;
        for (int i = 0; i < kNumEqBands; ++i)
        {
            const auto& b = kBands[(size_t) i];
            out.freq[(size_t) i] = s.getRawParameterValue (b.freqId)->load();
            out.gain[(size_t) i] = b.gainId != nullptr ? s.getRawParameterValue (b.gainId)->load() : 0.0f;
            out.q[(size_t) i] = b.qId != nullptr ? s.getRawParameterValue (b.qId)->load() : 0.7071f;
        }
        return out;
    }

    bool bandActive (int i) const
    {
        switch (kBands[(size_t) i].kind)
        {
            case lowCut:    return freq[(size_t) i] > 20.5f;
            case highCut:   return freq[(size_t) i] < 19900.0f;
            case lowShelf:
            case bell:
            case highShelf: return std::abs (gain[(size_t) i]) > 0.05f;
        }
        return false;
    }

    // Coefficients for one band. Cut bands use two filters in a row (24 dB per octave).
    std::array<float, 6> coefficients (int i, int stage, double sr) const
    {
        using C = juce::dsp::IIR::ArrayCoefficients<float>;
        const float f = std::min (freq[(size_t) i], (float) sr * 0.45f);
        const float g = dbToGain (gain[(size_t) i]);
        switch (kBands[(size_t) i].kind)
        {
            case lowCut:    return C::makeHighPass (sr, f, stage == 0 ? 0.5412f : 1.3066f);
            case highCut:   return C::makeLowPass (sr, f, stage == 0 ? 0.5412f : 1.3066f);
            case lowShelf:  return C::makeLowShelf (sr, f, 0.7071f, g);
            case highShelf: return C::makeHighShelf (sr, f, 0.7071f, g);
            case bell:      return C::makePeakFilter (sr, f, q[(size_t) i], g);
        }
        return C::makePeakFilter (sr, 1000.0f, 1.0f, 1.0f);
    }

    static int stages (int i) { const auto k = kBands[(size_t) i].kind; return (k == lowCut || k == highCut) ? 2 : 1; }

    float bandResponseDb (int i, double hz, double sr) const
    {
        if (! bandActive (i)) return 0.0f;
        double mag = 1.0;
        for (int st = 0; st < stages (i); ++st) mag *= AutoEqFilters::magnitude (coefficients (i, st, sr), hz, sr);
        return (float) juce::Decibels::gainToDecibels (mag, -80.0);
    }

    float responseDb (double hz, double sr) const
    {
        float total = 0.0f;
        for (int i = 0; i < kNumEqBands; ++i) total += bandResponseDb (i, hz, sr);
        return total;
    }

    bool operator== (const Settings& o) const { return freq == o.freq && gain == o.gain && q == o.q; }
};

//==============================================================================
// The EQ itself. Call update() once per block, then process() each sample.
class ParamEQ
{
public:
    void attach (juce::AudioProcessorValueTreeState& s) { state = &s; }

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        const auto flat = juce::dsp::IIR::ArrayCoefficients<float>::makePeakFilter (sr, 1000.0f, 1.0f, 1.0f);
        for (int c = 0; c < 2; ++c)
            for (auto& band : filters[c])
                for (auto& f : band)
                {
                    f.prepare (sr);
                    f.snap (flat);
                }
        ready = false;
    }

    void update()
    {
        if (state == nullptr) return;
        const auto now = Settings::read (*state);
        if (ready && now == current) return;
        // A band that is switched off fades to flat, so there is no click. The first time, everything goes straight to its place.
        for (int i = 0; i < kNumEqBands; ++i)
        {
            const bool on = now.bandActive (i), was = ready && current.bandActive (i);
            if (on) active[(size_t) i] = true;
            if (! on && ! was) { if (! ready) active[(size_t) i] = false; continue; }
            for (int st = 0; st < Settings::stages (i); ++st)
            {
                const auto c = on ? now.coefficients (i, st, sr) : std::array<float, 6> { 1, 0, 0, 1, 0, 0 };
                for (int ch = 0; ch < 2; ++ch) { auto& f = filters[ch][(size_t) i][(size_t) st]; if (ready) f.set (c); else f.snap (c); }
            }
        }
        current = now;
        ready = true;
    }

    float process (int ch, float x)
    {
        for (int i = 0; i < kNumEqBands; ++i)
        {
            if (! active[(size_t) i]) continue;
            x = filters[ch][(size_t) i][0].processSample (x);
            if (Settings::stages (i) == 2) x = filters[ch][(size_t) i][1].processSample (x);
        }
        return x;
    }

private:
    juce::AudioProcessorValueTreeState* state = nullptr;
    double sr = 44100.0;
    Settings current;
    bool ready = false;
    std::array<bool, kNumEqBands> active {};
    std::array<std::array<msg::GlideFilter, 2>, kNumEqBands> filters[2];
};

//==============================================================================
// A short history of the audio, written by the audio thread and read by the window
// to draw the live spectrum. Reads may tear, which is fine for a picture.
class SpectrumTap
{
public:
    static constexpr int size = 4096;

    void push (float x)
    {
        const int w = writePos.load (std::memory_order_relaxed);
        buffer[(size_t) (w & (size - 1))] = x;
        writePos.store (w + 1, std::memory_order_release);
    }

    void copyLatest (float* dest, int n) const
    {
        const int w = writePos.load (std::memory_order_acquire);
        for (int i = 0; i < n; ++i)
            dest[i] = buffer[(size_t) ((w - n + i) & (size - 1))];
    }

    double sampleRate = 44100.0;

private:
    std::array<float, size> buffer {};
    std::atomic<int> writePos { 0 };
};
} // namespace msg::eq
