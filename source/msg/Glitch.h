#pragma once
#include <juce_dsp/juce_dsp.h>
#include <cmath>
#include <vector>
#include "msg/MsgDSP.h"

// Glitch effects for MSG: beat repeats and tape tricks, a bit crusher, a rhythmic chopper
// and tape wobble. Everything here runs on stereo audio, one sample at a time.
namespace msg
{
//==============================================================================
// A 12 dB per octave filter that can be low pass or high pass (TPT state variable filter).
class SweepFilter
{
public:
    void prepare (double sampleRate) { sr = sampleRate; reset(); }
    void reset() { for (auto& s : st) s = { 0.0f, 0.0f }; }

    // amount: -1 = dark low pass, 0 = off, +1 = thin high pass.
    void set (float amount)
    {
        amt = amount;
        if (std::abs (amount) < 0.01f) return;
        const double fc = amount < 0.0f ? 18000.0 * std::pow (250.0 / 18000.0, (double) -amount)
                                        : 30.0 * std::pow (5000.0 / 30.0, (double) amount);
        g = (float) std::tan (juce::MathConstants<double>::pi * std::min (fc, sr * 0.45) / sr);
        k = 1.2f; // a little resonance for character
        a1 = 1.0f / (1.0f + g * (g + k));
    }

    float process (int ch, float x)
    {
        if (std::abs (amt) < 0.01f) return x;
        auto& s = st[(size_t) ch];
        const float v3 = x - s.ic2;
        const float v1 = a1 * s.ic1 + g * a1 * v3;
        const float v2 = s.ic2 + g * v1;
        s.ic1 = 2.0f * v1 - s.ic1;
        s.ic2 = 2.0f * v2 - s.ic2;
        return amt < 0.0f ? v2 : x - k * v1 - v2;
    }

private:
    struct State { float ic1, ic2; };
    std::array<State, 2> st {};
    double sr = 44100.0;
    float amt = 0.0f, g = 0.1f, k = 1.2f, a1 = 1.0f;
};

//==============================================================================
// Beat repeat and tape tricks. It keeps the last few seconds of audio and, while active,
// plays slices of it back in different ways.
class GlitchEngine
{
public:
    enum Type { stutter, reverse, tapeStop, scramble, halfSpeed, rollUp };

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        size = 1;
        while (size < (int) (sr * 8.0)) size <<= 1;
        bufL.assign ((size_t) size, 0.0f);
        bufR.assign ((size_t) size, 0.0f);
        fadeLen = std::max (16, (int) (sr * 0.003));
        xfadeStep = 1.0f / (float) (sr * 0.006);
        filter.prepare (sr);
        reset();
    }

    void reset()
    {
        std::fill (bufL.begin(), bufL.end(), 0.0f);
        std::fill (bufR.begin(), bufR.end(), 0.0f);
        write = 0; active = false; wet = 0.0f;
        filter.reset();
    }

    // Call once per block.
    void setBlock (int newType, double sliceSamples, float pitchSemis, float mix, float filterAmount)
    {
        type = newType;
        nextSlice = juce::jlimit (64.0, (double) size * 0.4, sliceSamples);
        pitch = std::exp2 ((double) pitchSemis / 12.0);
        wetMix = juce::jlimit (0.0f, 1.0f, mix);
        filter.set (filterAmount);
    }

    bool isActive() const { return active; }

    void process (float& l, float& r, bool on)
    {
        bufL[(size_t) write] = l;
        bufR[(size_t) write] = r;

        if (on && ! active) start();
        active = on || (active && wet > 0.0f);
        wet = juce::jlimit (0.0f, 1.0f, wet + (on ? xfadeStep : -xfadeStep));

        if (active && wet > 0.0f)
        {
            float gl, gr;
            render (gl, gr);
            gl = filter.process (0, gl);
            gr = filter.process (1, gr);
            const float w = wet * wetMix;
            l = l * (1.0f - w) + gl * w;
            r = r * (1.0f - w) + gr * w;
        }
        else if (! on)
        {
            active = false;
        }

        write = (write + 1) & (size - 1);
    }

private:
    void start()
    {
        active = true;
        sliceLen = nextSlice;
        phase = 0.0;
        repeats = 0;
        speed = 1.0;
        switch (type)
        {
            case reverse:   sliceStart = (double) write - sliceLen; phase = sliceLen - 1.0; break;
            case tapeStop:  readPos = (double) write; break;
            case halfSpeed: sliceStart = (double) write - sliceLen; break;
            case scramble:  pickScrambleSlice(); break;
            default:        sliceStart = (double) write - sliceLen; break;
        }
    }

    void pickScrambleSlice()
    {
        const int back = 1 + rng.nextInt (8);
        sliceStart = (double) write - sliceLen * back;
        scrambleReverse = rng.nextFloat() < 0.3f;
        phase = scrambleReverse ? sliceLen - 1.0 : 0.0;
        travelled = 0.0;
    }

    float edge (double pos, double len) const
    {
        const double f = (double) fadeLen;
        return (float) juce::jlimit (0.0, 1.0, std::min (pos / f, (len - pos) / f));
    }

    void render (float& l, float& r)
    {
        double pos = 0.0;
        float env = 1.0f;
        switch (type)
        {
            case stutter:
            case rollUp:
            {
                pos = sliceStart + phase;
                env = edge (phase, sliceLen);
                phase += pitch;
                if (phase >= sliceLen)
                {
                    phase -= sliceLen;
                    if (type == rollUp && ++repeats % 2 == 0 && sliceLen > sr * 0.03)
                        sliceLen *= 0.5;
                }
                break;
            }
            case reverse:
            {
                pos = sliceStart + phase;
                env = edge (phase, sliceLen);
                phase -= pitch;
                if (phase < 0.0)
                {
                    // Move on to the newest slice, so it keeps playing your voice backwards.
                    sliceLen = nextSlice;
                    sliceStart = (double) write - sliceLen;
                    phase = sliceLen - 1.0;
                }
                break;
            }
            case tapeStop:
            {
                pos = readPos;
                readPos += speed;
                const double stopSamples = sliceLen * 2.0;
                speed = std::max (0.0, speed - 1.0 / stopSamples);
                env = (float) std::min (1.0, speed * 8.0);
                break;
            }
            case halfSpeed:
            {
                pos = sliceStart + phase;
                env = edge (phase, sliceLen);
                phase += 0.5 * pitch;
                if (phase >= sliceLen) { phase = 0.0; sliceStart = (double) write - sliceLen; }
                break;
            }
            case scramble:
            {
                pos = sliceStart + phase;
                env = edge (scrambleReverse ? phase : phase, sliceLen);
                phase += scrambleReverse ? -pitch : pitch;
                travelled += pitch;
                if (travelled >= sliceLen) pickScrambleSlice();
                break;
            }
            default: break;
        }
        l = read (bufL, pos) * env;
        r = read (bufR, pos) * env;
    }

    float read (const std::vector<float>& b, double pos) const
    {
        while (pos < 0.0) pos += size;
        const int i = (int) pos;
        const float f = (float) (pos - i);
        const float a = b[(size_t) (i & (size - 1))];
        const float c = b[(size_t) ((i + 1) & (size - 1))];
        return a + (c - a) * f;
    }

    double sr = 44100.0;
    std::vector<float> bufL, bufR;
    int size = 1, write = 0, fadeLen = 128, type = 0, repeats = 0;
    bool active = false, scrambleReverse = false;
    float wet = 0.0f, xfadeStep = 0.01f, wetMix = 1.0f;
    double nextSlice = 4096.0, sliceLen = 4096.0, sliceStart = 0.0, phase = 0.0, pitch = 1.0;
    double readPos = 0.0, speed = 1.0, travelled = 0.0;
    SweepFilter filter;
    juce::Random rng { 1234 };
};

//==============================================================================
// Lowers the bit depth and the sample rate for a crunchy, digital sound.
class Crusher
{
public:
    void reset() { counter = 0.0f; heldL = heldR = 0.0f; }

    void process (float& l, float& r, float amount)
    {
        if (amount < 0.001f) return;
        const float bits = 16.0f - amount * 12.0f;
        const float step = std::pow (2.0f, 1.0f - bits);
        const float hold = 1.0f + amount * amount * 24.0f;
        counter += 1.0f;
        if (counter >= hold)
        {
            counter -= hold;
            heldL = std::round (l / step) * step;
            heldR = std::round (r / step) * step;
        }
        const float w = std::min (1.0f, amount * 4.0f);
        l += (heldL - l) * w;
        r += (heldR - r) * w;
    }

private:
    float counter = 0.0f, heldL = 0.0f, heldR = 0.0f;
};

//==============================================================================
// Wow and flutter, like a wobbly tape. Always delays by the same amount, so timing never changes.
class TapeWobble
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        centre = std::round (sr * 0.006);
        size = 1;
        while (size < (int) (centre * 2.0 + 64)) size <<= 1;
        bufL.assign ((size_t) size, 0.0f);
        bufR.assign ((size_t) size, 0.0f);
        lp.setLowpass (sr, 2.0f);
        tone[0].setLowpass (sr, 9000.0f);
        tone[1].setLowpass (sr, 9000.0f);
        reset();
    }

    void reset()
    {
        std::fill (bufL.begin(), bufL.end(), 0.0f);
        std::fill (bufR.begin(), bufR.end(), 0.0f);
        write = 0; wowPhase = flutterPhase = 0.0; lp.reset(); tone[0].reset(); tone[1].reset();
    }

    int latencySamples() const { return (int) centre; }

    void process (float& l, float& r, float amount)
    {
        bufL[(size_t) write] = l;
        bufR[(size_t) write] = r;

        double d = centre;
        if (amount > 0.001f)
        {
            wowPhase += 0.7 / sr;
            flutterPhase += 6.5 / sr;
            if (wowPhase > 1.0) wowPhase -= 1.0;
            if (flutterPhase > 1.0) flutterPhase -= 1.0;
            const float drift = lp.lowpass (rng.nextFloat() * 2.0f - 1.0f) * 20.0f;
            const double twoPi = juce::MathConstants<double>::twoPi;
            d += (double) amount * (sr * 0.0022 * std::sin (twoPi * wowPhase) + sr * 0.0003 * std::sin (twoPi * flutterPhase)
                                    + sr * 0.0008 * (double) juce::jlimit (-1.0f, 1.0f, drift));
        }
        l = read (bufL, d);
        r = read (bufR, d);
        if (amount > 0.001f)
        {
            const float sat = 1.0f + amount * 1.5f;
            l += (std::tanh (tone[0].lowpass (l) * sat) / sat - l) * amount;
            r += (std::tanh (tone[1].lowpass (r) * sat) / sat - r) * amount;
        }
        write = (write + 1) & (size - 1);
    }

private:
    float read (const std::vector<float>& b, double d) const
    {
        double pos = (double) write - d;
        while (pos < 0.0) pos += size;
        const int i = (int) pos;
        const float f = (float) (pos - i);
        return b[(size_t) (i & (size - 1))] * (1.0f - f) + b[(size_t) ((i + 1) & (size - 1))] * f;
    }

    double sr = 44100.0, centre = 288.0, wowPhase = 0.0, flutterPhase = 0.0;
    std::vector<float> bufL, bufR;
    int size = 1, write = 0;
    OnePole lp, tone[2];
    juce::Random rng { 99 };
};

//==============================================================================
// Smooth on/off gate in time with the song.
struct Chopper
{
    float gain = 1.0f, coef = 0.99f;
    void prepare (double sr) { coef = std::exp (-1.0f / (float (sr) * 0.002f)); gain = 1.0f; }
    float next (bool open, float depth)
    {
        const float target = open ? 1.0f : 1.0f - depth;
        gain = target + coef * (gain - target);
        return gain;
    }
};
} // namespace msg
