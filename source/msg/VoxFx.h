#pragma once
#include <juce_dsp/juce_dsp.h>
#include <array>
#include "msg/MsgDSP.h"

// The "More FX" vocal effects in MSG: vocoder, sub voice, ring mod, megaphone,
// whisper, flanger and the tempo synced filter sweep.
namespace msg
{
//==============================================================================
// A 16 band vocoder. The "synth" it plays is tuned to the note the autotune picked,
// so it always sings in your key. A little noise keeps the S and T sounds clear.
class Vocoder
{
public:
    static constexpr int kBands = 16;

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        using C = juce::dsp::IIR::Coefficients<float>;
        const double top = std::min (7500.0, sr * 0.42);
        for (int b = 0; b < kBands; ++b)
        {
            const double bandHz = 140.0 * std::pow (top / 140.0, (double) b / (kBands - 1));
            auto c = C::makeBandPass (sr, (float) bandHz, 6.0f);
            for (auto* f : { &mod1[b], &mod2[b], &car1[b], &car2[b] })
            {
                f->coefficients = c;
                f->reset();
            }
            env[(size_t) b].setup (sr, 3.0f, 45.0f);
            env[(size_t) b].reset();
        }
        inRms.setup (sr, 30.0f, 120.0f); inRms.reset();
        outRms.setup (sr, 30.0f, 120.0f); outRms.reset();
        phases.fill (0.0);
        hz = 110.0;
    }

    // chord: 0 single note, 1 power chord, 2 major, 3 minor, 4 octaves
    float process (float x, double targetHz, int chord)
    {
        static constexpr int chords[5][3] = { { 0, 0, 0 }, { 0, 7, 12 }, { 0, 4, 7 }, { 0, 3, 7 }, { -12, 0, 12 } };
        static constexpr int voices[5] = { 1, 3, 3, 3, 3 };
        chord = juce::jlimit (0, 4, chord);
        if (targetHz > 30.0) hz += (targetHz - hz) * 0.02; // short glide between notes

        // The synth: bright saw waves, with a little noise for consonants.
        float carrier = 0.0f;
        for (int v = 0; v < voices[chord]; ++v)
        {
            const double f = hz * std::exp2 (chords[chord][v] / 12.0);
            const double inc = f / sr;
            double& p = phases[(size_t) v];
            p += inc;
            if (p >= 1.0) p -= 1.0;
            carrier += saw (p, inc);
        }
        carrier = carrier / (float) voices[chord] + (rng.nextFloat() * 2.0f - 1.0f) * 0.12f;

        float out = 0.0f;
        for (int b = 0; b < kBands; ++b)
        {
            const float m = mod2[b].processSample (mod1[b].processSample (x));
            const float e = env[(size_t) b].process (std::abs (m));
            const float c = car2[b].processSample (car1[b].processSample (carrier));
            out += c * e;
        }

        // Keep the vocoder about as loud as your voice.
        const float i = inRms.process (x * x), o = outRms.process (out * out);
        const float g = juce::jlimit (0.0f, 60.0f, std::sqrt ((i + 1.0e-10f) / (o + 1.0e-8f)));
        return out * g;
    }

private:
    // Saw wave with the sharp corner smoothed (polyBLEP), so high notes do not fizz.
    static float saw (double p, double inc)
    {
        double y = 2.0 * p - 1.0;
        if (p < inc) { const double t = p / inc; y -= t + t - t * t - 1.0; }
        else if (p > 1.0 - inc) { const double t = (p - 1.0) / inc; y -= t * t + t + t + 1.0; }
        return (float) y;
    }

    double sr = 44100.0, hz = 110.0;
    std::array<double, 3> phases {};
    juce::dsp::IIR::Filter<float> mod1[kBands], mod2[kBands], car1[kBands], car2[kBands];
    std::array<Envelope, kBands> env;
    Envelope inRms, outRms;
    juce::Random rng { 99 };
};

//==============================================================================
// A pure low tone one octave under the note you sing, following your volume.
class SubVoice
{
public:
    void prepare (double sampleRate) { sr = sampleRate; env.setup (sr, 6.0f, 90.0f); env.reset(); phase = 0.0; hz = 0.0; }
    float process (float x, double targetHz)
    {
        const float e = env.process (std::abs (x));
        if (targetHz > 30.0) hz = hz <= 0.0 ? targetHz * 0.5 : hz + (targetHz * 0.5 - hz) * 0.003;
        if (hz <= 0.0) return 0.0f;
        phase += hz / sr;
        if (phase >= 1.0) phase -= 1.0;
        return (float) std::sin (juce::MathConstants<double>::twoPi * phase) * e * 1.6f;
    }
private:
    double sr = 44100.0, phase = 0.0, hz = 0.0;
    Envelope env;
};

//==============================================================================
// Ring modulator tuned to half your note: a metallic robot voice that stays in key.
class RingMod
{
public:
    void prepare (double sampleRate) { sr = sampleRate; phase = 0.0; hz = 110.0; }
    float process (float x, double targetHz)
    {
        if (targetHz > 30.0) hz += (targetHz * 0.5 - hz) * 0.01;
        phase += std::max (30.0, hz) / sr;
        if (phase >= 1.0) phase -= 1.0;
        return x * (float) std::sin (juce::MathConstants<double>::twoPi * phase) * 1.4f;
    }
private:
    double sr = 44100.0, phase = 0.0, hz = 110.0;
};

//==============================================================================
// A loud, thin, distorted voice, like shouting through a megaphone.
class Megaphone
{
public:
    void prepare (double sampleRate)
    {
        using C = juce::dsp::IIR::Coefficients<float>;
        hp1.coefficients = C::makeHighPass (sampleRate, 550.0f, 0.8f);
        hp2.coefficients = C::makeHighPass (sampleRate, 550.0f, 0.8f);
        lp1.coefficients = C::makeLowPass (sampleRate, std::min (3200.0f, (float) sampleRate * 0.45f), 0.8f);
        lp2.coefficients = C::makeLowPass (sampleRate, std::min (3200.0f, (float) sampleRate * 0.45f), 0.8f);
        honk.coefficients = C::makePeakFilter (sampleRate, 1400.0f, 1.5f, 2.5f);
        for (auto* f : { &hp1, &hp2, &lp1, &lp2, &honk }) f->reset();
    }
    float process (float x)
    {
        float y = honk.processSample (hp2.processSample (hp1.processSample (x)));
        y = std::tanh (y * 9.0f) * 0.32f;
        return lp2.processSample (lp1.processSample (y));
    }
private:
    juce::dsp::IIR::Filter<float> hp1, hp2, lp1, lp2, honk;
};

//==============================================================================
// Breathy noise that follows your words.
class Whisper
{
public:
    void prepare (double sampleRate)
    {
        using C = juce::dsp::IIR::Coefficients<float>;
        hp.coefficients = C::makeHighPass (sampleRate, 1800.0f, 0.7071f);
        lp.coefficients = C::makeLowPass (sampleRate, std::min (9000.0f, (float) sampleRate * 0.45f), 0.7071f);
        band.coefficients = C::makePeakFilter (sampleRate, 3500.0f, 1.2f, 2.5f);
        for (auto* f : { &hp, &lp, &band }) f->reset();
        env.setup (sampleRate, 5.0f, 70.0f); env.reset();
    }
    float process (float x)
    {
        const float e = env.process (std::abs (x));
        const float n = band.processSample (lp.processSample (hp.processSample (rng.nextFloat() * 2.0f - 1.0f)));
        return n * e * 2.0f;
    }
private:
    juce::dsp::IIR::Filter<float> hp, lp, band;
    Envelope env;
    juce::Random rng { 777 };
};

//==============================================================================
// Flanger: a very short sweeping delay with feedback, the classic jet plane whoosh.
class Flanger
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        size = 1;
        while (size < (int) (sr * 0.02)) size <<= 1;
        buf.assign ((size_t) size, 0.0f);
        reset();
    }
    void reset() { std::fill (buf.begin(), buf.end(), 0.0f); write = 0; phase = 0.0; fb[0] = fb[1] = 0.0f; }

    // Returns the delayed part for left and right. Add it to the dry voice.
    void process (float x, float& outL, float& outR)
    {
        phase += 0.18 / sr;
        if (phase >= 1.0) phase -= 1.0;
        float y[2];
        for (int c = 0; c < 2; ++c)
        {
            const double lfo = 0.5 - 0.5 * std::cos (juce::MathConstants<double>::twoPi * (phase + 0.25 * c));
            const double d = sr * (0.0006 + 0.0045 * lfo);
            double rp = (double) write - d;
            while (rp < 0.0) rp += size;
            const int i = (int) rp;
            const float f = (float) (rp - i);
            const float a = buf[(size_t) (i & (size - 1))], b = buf[(size_t) ((i + 1) & (size - 1))];
            y[c] = a + (b - a) * f;
        }
        buf[(size_t) write] = x + 0.55f * 0.5f * (fb[0] + fb[1]);
        fb[0] = y[0]; fb[1] = y[1];
        write = (write + 1) & (size - 1);
        outL = y[0]; outR = y[1];
    }
private:
    double sr = 44100.0, phase = 0.0;
    std::vector<float> buf;
    int size = 1, write = 0;
    float fb[2] { 0.0f, 0.0f };
};

//==============================================================================
// Low pass filter whose cutoff can move every sample (for the filter sweep).
class MovingLowPass
{
public:
    void prepare (double sampleRate) { sr = sampleRate; reset(); }
    void reset() { for (auto& s : ic1) s = 0.0f; for (auto& s : ic2) s = 0.0f; }
    void setCutoff (float hz)
    {
        g = (float) std::tan (juce::MathConstants<double>::pi * std::min ((double) hz, sr * 0.45) / sr);
        a1 = 1.0f / (1.0f + g * (g + k));
    }
    float process (int ch, float x)
    {
        const float v3 = x - ic2[ch];
        const float v1 = a1 * (ic1[ch] + g * v3);
        const float v2 = ic2[ch] + g * v1;
        ic1[ch] = 2.0f * v1 - ic1[ch];
        ic2[ch] = 2.0f * v2 - ic2[ch];
        return v2;
    }
private:
    double sr = 44100.0;
    float g = 0.1f, k = 1.0f / 1.6f, a1 = 0.9f; // a little resonance for the wah sound
    float ic1[2] {}, ic2[2] {};
};
} // namespace msg
