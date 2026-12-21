#pragma once
#include <juce_dsp/juce_dsp.h>
#include <cmath>
#include <vector>
#include <algorithm>

namespace msg
{
inline float dbToGain (float db)     { return std::pow (10.0f, db / 20.0f); }
inline float gainToDb (float g)      { return 20.0f * std::log10 (std::max (g, 1.0e-9f)); }

//==============================================================================
// One-pole envelope follower with separate attack and release.
struct Envelope
{
    float att = 0.0f, rel = 0.0f, value = 0.0f;

    void setup (double sr, float attackMs, float releaseMs)
    {
        att = std::exp (-1.0f / (float (sr) * attackMs * 0.001f));
        rel = std::exp (-1.0f / (float (sr) * releaseMs * 0.001f));
    }
    void reset() { value = 0.0f; }
    float process (float x)
    {
        const float c = x > value ? att : rel;
        value = x + c * (value - x);
        return value;
    }
};

//==============================================================================
// Soft knee feed-forward compressor. Returns the gain to apply.
struct Compressor
{
    float threshold = -20.0f, ratio = 1.0f, knee = 6.0f, makeup = 0.0f;
    Envelope env;
    float lastReductionDb = 0.0f;

    float curveDb (float levelDb) const
    {
        const float over = levelDb - threshold;
        if (2.0f * over < -knee) return 0.0f;
        if (2.0f * std::abs (over) <= knee)
        {
            const float t = over + knee * 0.5f;
            return (1.0f / ratio - 1.0f) * t * t / (2.0f * knee);
        }
        return (1.0f / ratio - 1.0f) * over;
    }

    float process (float absInput)
    {
        const float e = env.process (absInput);
        lastReductionDb = curveDb (gainToDb (e));
        return dbToGain (lastReductionDb + makeup);
    }
};

//==============================================================================
// Changes pitch with one moving read point in a delay line.
// When the read point drifts too far it jumps by whole pitch periods,
// so the joins line up with the waveform and stay smooth.
class PitchShifter
{
public:
    void prepare (double sampleRate, float centreMs, float rangeMs, float fadeMs)
    {
        centre = sampleRate * centreMs * 0.001;
        minD = sampleRate * (centreMs - rangeMs) * 0.001;
        maxD = sampleRate * (centreMs + rangeMs) * 0.001;
        fadeLen = std::max (16, (int) (sampleRate * fadeMs * 0.001));
        int needed = (int) (maxD + fadeLen * 2 + 16);
        size = 1;
        while (size < needed) size <<= 1;
        buffer.assign ((size_t) size, 0.0f);
        reset();
    }

    void reset()
    {
        std::fill (buffer.begin(), buffer.end(), 0.0f);
        write = 0; delay = centre; oldDelay = centre; fadeLeft = 0;
    }

    int latencySamples() const { return (int) std::round (centre); }

    float process (float x, double ratio, double period)
    {
        buffer[(size_t) write] = x;
        const double step = 1.0 - ratio;
        delay += step;

        if (fadeLeft == 0 && (delay < minD || delay > maxD))
        {
            double jump = centre - delay;
            const double range = maxD - minD;
            if (period > 8.0 && period < range * 0.9)
            {
                double k = std::round (jump / period);
                if (std::abs (k) < 0.5) k = jump > 0.0 ? 1.0 : -1.0;
                double nd = delay + k * period;
                while (nd > maxD) nd -= period;
                while (nd < minD) nd += period;
                jump = nd - delay;
            }
            oldDelay = delay;
            delay += jump;
            fadeLeft = fadeLen;
        }

        float y;
        if (fadeLeft > 0)
        {
            const float t = 1.0f - (float) fadeLeft / (float) fadeLen;
            const float s = 0.5f - 0.5f * std::cos (t * juce::MathConstants<float>::pi);
            y = read (oldDelay) * (1.0f - s) + read (delay) * s;
            oldDelay += step;
            --fadeLeft;
        }
        else
        {
            y = read (delay);
        }

        write = (write + 1) & (size - 1);
        return y;
    }

private:
    float read (double d) const
    {
        d = juce::jlimit (2.0, (double) size - 4.0, d);
        double rp = (double) write - d;
        if (rp < 0.0) rp += size;
        const int i1 = (int) rp;
        const float f = (float) (rp - i1);
        const int m = size - 1;
        const float y0 = buffer[(size_t) ((i1 - 1) & m)], y1 = buffer[(size_t) (i1 & m)];
        const float y2 = buffer[(size_t) ((i1 + 1) & m)], y3 = buffer[(size_t) ((i1 + 2) & m)];
        const float c1 = 0.5f * (y2 - y0);
        const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
        const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * f + c2) * f + c1) * f + y1;
    }

    std::vector<float> buffer;
    int size = 1, write = 0, fadeLen = 256, fadeLeft = 0;
    double centre = 0.0, minD = 0.0, maxD = 0.0, delay = 0.0, oldDelay = 0.0;
};

//==============================================================================
// Simple one-pole filters for the echo feedback loop.
struct OnePole
{
    float a = 0.0f, z = 0.0f;
    void setLowpass (double sr, float hz) { a = std::exp (-2.0f * juce::MathConstants<float>::pi * hz / (float) sr); }
    float lowpass (float x)  { z = x + a * (z - x); return z; }
    float highpass (float x) { return x - lowpass (x); }
    void reset() { z = 0.0f; }
};

//==============================================================================
// Echo that bounces left, right, left...
class PingPongDelay
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        size = 1;
        while (size < (int) (sampleRate * 4.5)) size <<= 1;
        left.assign ((size_t) size, 0.0f);
        right.assign ((size_t) size, 0.0f);
        inHp.setLowpass (sr, 300.0f);
        inLp.setLowpass (sr, 7000.0f);
        fbLp.setLowpass (sr, 4500.0f);
        reset();
    }

    void reset()
    {
        std::fill (left.begin(), left.end(), 0.0f);
        std::fill (right.begin(), right.end(), 0.0f);
        write = 0; inHp.reset(); inLp.reset(); fbLp.reset();
        timeSmoothed = -1.0f;
    }

    void process (float in, float timeSamples, float feedback, float& outL, float& outR)
    {
        if (timeSmoothed < 0.0f) timeSmoothed = timeSamples;
        timeSmoothed += (timeSamples - timeSmoothed) * 0.0004f;
        const float l = read (left, timeSmoothed);
        const float r = read (right, timeSmoothed);
        const float x = inLp.lowpass (inHp.highpass (in));
        left[(size_t) write]  = x + fbLp.lowpass (r) * feedback;
        right[(size_t) write] = l * feedback;
        write = (write + 1) & (size - 1);
        outL = l; outR = r;
    }

private:
    float read (const std::vector<float>& b, float d) const
    {
        d = juce::jlimit (1.0f, (float) size - 2.0f, d);
        float rp = (float) write - d;
        if (rp < 0.0f) rp += (float) size;
        const int i = (int) rp;
        const float f = rp - (float) i;
        return b[(size_t) i] * (1.0f - f) + b[(size_t) ((i + 1) & (size - 1))] * f;
    }

    std::vector<float> left, right;
    int size = 1, write = 0;
    double sr = 44100.0;
    float timeSmoothed = -1.0f;
    OnePole inHp, inLp, fbLp;
};

//==============================================================================
// Look-ahead peak limiter. Sees peaks 1.5 ms early and turns down smoothly, so nothing clips.
class LookaheadLimiter
{
public:
    void prepare (double sampleRate, float ceilingDb)
    {
        ceiling = dbToGain (ceilingDb);
        look = std::max (8, (int) std::round (sampleRate * 0.0015));
        cap = look + 2;
        bufL.assign ((size_t) cap, 0.0f);
        bufR.assign ((size_t) cap, 0.0f);
        qIndex.assign ((size_t) cap, 0);
        qValue.assign ((size_t) cap, 1.0f);
        attack = std::exp (-1.0f / ((float) look / 4.0f));
        release = std::exp (-1.0f / (float (sampleRate) * 0.08f));
        reset();
    }

    void reset()
    {
        std::fill (bufL.begin(), bufL.end(), 0.0f);
        std::fill (bufR.begin(), bufR.end(), 0.0f);
        pos = 0; counter = 0; head = 0; tail = 0; gain = 1.0f;
    }

    int latencySamples() const { return look; }
    void setCeiling (float ceilingDb) { ceiling = dbToGain (ceilingDb); }

    void process (float& l, float& r)
    {
        const float peak = std::max (std::abs (l), std::abs (r));
        const float need = peak > ceiling ? ceiling / peak : 1.0f;

        // sliding minimum of "need" over the look-ahead window
        while (tail != head && qValue[(size_t) prev (tail)] >= need) tail = prev (tail);
        qIndex[(size_t) tail] = counter; qValue[(size_t) tail] = need; tail = next (tail);
        while (qIndex[(size_t) head] <= counter - look - 1) head = next (head);
        const float target = qValue[(size_t) head];
        ++counter;

        gain = target < gain ? target + attack * (gain - target) : target + release * (gain - target);

        bufL[(size_t) pos] = l; bufR[(size_t) pos] = r;
        const float dl = bufL[(size_t) ((pos + cap - look) % cap)];
        const float dr = bufR[(size_t) ((pos + cap - look) % cap)];
        pos = (pos + 1) % cap;

        l = juce::jlimit (-ceiling, ceiling, dl * gain);
        r = juce::jlimit (-ceiling, ceiling, dr * gain);
    }

private:
    int next (int i) const { return (i + 1) % cap; }
    int prev (int i) const { return (i + cap - 1) % cap; }

    std::vector<float> bufL, bufR, qValue;
    std::vector<long long> qIndex;
    int look = 64, cap = 66, pos = 0, head = 0, tail = 0;
    long long counter = 0;
    float ceiling = 0.89f, attack = 0.9f, release = 0.999f, gain = 1.0f;
};

//==============================================================================
// Plain fixed delay (used for the reverb pre-delay).
class FixedDelay
{
public:
    void prepare (int samples) { buffer.assign ((size_t) std::max (1, samples), 0.0f); pos = 0; }
    void reset() { std::fill (buffer.begin(), buffer.end(), 0.0f); pos = 0; }
    float process (float x)
    {
        const float y = buffer[(size_t) pos];
        buffer[(size_t) pos] = x;
        pos = (pos + 1) % (int) buffer.size();
        return y;
    }
private:
    std::vector<float> buffer;
    int pos = 0;
};
//==============================================================================
// Four-stage phaser. Mono in, stereo out (left and right sweep in different directions).
class Phaser
{
public:
    void prepare (double sampleRate) { sr = sampleRate; reset(); }
    void reset() { for (auto& c : z) c.fill (0.0f); fb[0] = fb[1] = 0.0f; phase = 0.0; counter = 0; }

    void process (float x, float amount, float& outL, float& outR)
    {
        if (counter-- <= 0)
        {
            counter = 16;
            phase += 16.0 * 0.35 / sr;
            if (phase > 1.0) phase -= 1.0;
            for (int c = 0; c < 2; ++c)
            {
                const double lfo = 0.5 + 0.5 * std::sin (juce::MathConstants<double>::twoPi * (phase + 0.25 * c));
                const double f = 250.0 * std::pow (12.0, lfo);
                const double t = std::tan (juce::MathConstants<double>::pi * std::min (f, sr * 0.45) / sr);
                a[c] = (float) ((t - 1.0) / (t + 1.0));
            }
        }
        float out[2];
        for (int c = 0; c < 2; ++c)
        {
            float y = x + fb[c] * 0.45f;
            for (auto& st : z[c])
            {
                const float v = a[c] * y + st;
                st = y - a[c] * v;
                y = v;
            }
            fb[c] = y;
            out[c] = x + (0.5f * (x + y) - x) * amount;
        }
        outL = out[0]; outR = out[1];
    }

private:
    double sr = 44100.0, phase = 0.0;
    int counter = 0;
    float a[2] { 0.0f, 0.0f }, fb[2] { 0.0f, 0.0f };
    std::array<float, 4> z[2] {};
};

//==============================================================================
// Two-voice chorus. Mono in, stereo out.
class Chorus
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        size = 1;
        while (size < (int) (sr * 0.05)) size <<= 1;
        buf.assign ((size_t) size, 0.0f);
        reset();
    }
    void reset() { std::fill (buf.begin(), buf.end(), 0.0f); write = 0; phase = 0.0; }

    void process (float x, float& outL, float& outR)
    {
        buf[(size_t) write] = x;
        phase += 0.8 / sr;
        if (phase > 1.0) phase -= 1.0;
        const double tp = juce::MathConstants<double>::twoPi;
        const double dl = sr * (0.016 + 0.004 * std::sin (tp * phase));
        const double dr = sr * (0.019 + 0.004 * std::sin (tp * (phase + 0.33)));
        outL = read (dl);
        outR = read (dr);
        write = (write + 1) & (size - 1);
    }

private:
    float read (double d) const
    {
        double pos = (double) write - d;
        if (pos < 0.0) pos += size;
        const int i = (int) pos;
        const float f = (float) (pos - i);
        return buf[(size_t) (i & (size - 1))] * (1.0f - f) + buf[(size_t) ((i + 1) & (size - 1))] * f;
    }

    double sr = 44100.0, phase = 0.0;
    std::vector<float> buf;
    int size = 1, write = 0;
};

//==============================================================================
// Noise gate (a soft downward expander). Turns quiet noise down between phrases.
struct Gate
{
    Envelope env;
    float gainDb = 0.0f, attackCoef = 0.9f, releaseCoef = 0.999f;

    void prepare (double sr)
    {
        env.setup (sr, 1.0f, 60.0f);
        env.reset();
        attackCoef = std::exp (-1.0f / (float (sr) * 0.001f));
        releaseCoef = std::exp (-1.0f / (float (sr) * 0.12f));
        gainDb = 0.0f;
    }

    float process (float x, float amount)
    {
        const float lvl = gainToDb (env.process (std::abs (x)));
        const float threshold = -72.0f + amount * 34.0f;
        float target = 0.0f;
        if (lvl < threshold) target = std::max (-60.0f, (lvl - threshold) * 3.0f);
        gainDb = target > gainDb ? target + attackCoef * (gainDb - target) : target + releaseCoef * (gainDb - target);
        return x * dbToGain (gainDb);
    }
};

//==============================================================================
// Transient shaper: compares a fast and a slow envelope to find hits,
// then turns them up (more punch) or down (softer).
struct TransientShaper
{
    Envelope fast, slow;
    void prepare (double sr) { fast.setup (sr, 0.5f, 40.0f); slow.setup (sr, 25.0f, 250.0f); fast.reset(); slow.reset(); }

    // amount -1..1. Returns the gain for this sample.
    float process (float absInput, float amount)
    {
        const float f = fast.process (absInput), s = slow.process (absInput);
        if (std::abs (amount) < 0.001f) return 1.0f;
        const float diff = gainToDb (f + 1.0e-6f) - gainToDb (s + 1.0e-6f);
        return dbToGain (juce::jlimit (-12.0f, 12.0f, diff * amount * 0.9f));
    }
};
} // namespace msg
