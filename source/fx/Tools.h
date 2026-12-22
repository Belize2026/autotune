#pragma once
#include "fx/Fx.h"

// Small building blocks for the plugins.
namespace msg::fx
{
constexpr float kPi = juce::MathConstants<float>::pi;
constexpr float kTau = juce::MathConstants<float>::twoPi;

inline float lerp (float a, float b, float t) { return a + (b - a) * t; }
inline float noteToHz (float note) { return 440.0f * std::exp2 ((note - 69.0f) / 12.0f); }
inline double wrap1 (double x) { return x - std::floor (x); }

struct Noise
{
    juce::uint32 seed = 0x12345678;
    float next()                       // -1 to 1
    {
        seed = seed * 1664525u + 1013904223u;
        return (float) (juce::int32) seed * 4.6566129e-10f;
    }
    float next01() { return next() * 0.5f + 0.5f; }
};

// A filter you can move quickly without clicks.
struct Filter
{
    float g = 0.1f, k = 1.0f, a1 = 0.0f, a2 = 0.0f, a3 = 0.0f, s1 = 0.0f, s2 = 0.0f;
    float low = 0.0f, band = 0.0f, high = 0.0f;
    void set (double sampleRate, float hz, float q = 0.7071f)
    {
        g = std::tan (kPi * juce::jlimit (10.0f, (float) sampleRate * 0.46f, hz) / (float) sampleRate);
        k = 1.0f / q;
        a1 = 1.0f / (1.0f + g * (g + k)); a2 = g * a1; a3 = g * a2;
    }
    void process (float x)
    {
        const float v3 = x - s2;
        band = a1 * s1 + a2 * v3;
        low = s2 + a2 * s1 + a3 * v3;
        s1 = 2.0f * band - s1; s2 = 2.0f * low - s2;
        high = x - k * band - low;
    }
    float lowpass (float x)  { process (x); return low; }
    float highpass (float x) { process (x); return high; }
    float bandpass (float x) { process (x); return band * k; }
    float bell (float x, float gain) { process (x); return x + (gain - 1.0f) * band * k; }
    void reset() { s1 = s2 = 0.0f; }
};

// Splits a sound in two at one frequency. The parts add back up with no change in level.
struct Split
{
    Filter a, b;
    void set (double sampleRate, float hz) { a.set (sampleRate, hz); b.set (sampleRate, hz); }
    void process (float x, float& low, float& high)
    {
        a.process (x);
        const float ap = a.low - a.k * a.band + a.high;   // the same turn in phase as low + high
        low = b.lowpass (a.low);
        high = ap - low;
    }
    void reset() { a.reset(); b.reset(); }
};

struct Delay
{
    std::vector<float> buf;
    int size = 1, pos = 0;
    void prepare (int maxSamples) { size = juce::nextPowerOfTwo (maxSamples + 8); buf.assign ((size_t) size, 0.0f); pos = 0; }
    void reset() { std::fill (buf.begin(), buf.end(), 0.0f); }
    void push (float x) { pos = (pos + 1) & (size - 1); buf[(size_t) pos] = x; }
    float at (int samplesAgo) const { return buf[(size_t) ((pos - samplesAgo) & (size - 1))]; }
    float read (float samplesAgo) const      // smooth between samples
    {
        samplesAgo = juce::jlimit (1.0f, (float) (size - 4), samplesAgo);
        const int i = (int) samplesAgo;
        const float f = samplesAgo - (float) i;
        const float y0 = at (i - 1), y1 = at (i), y2 = at (i + 1), y3 = at (i + 2);
        const float c1 = 0.5f * (y2 - y0), c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3, c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * f + c2) * f + c1) * f + y1;
    }
};

struct AllPass
{
    Delay d;
    int len = 1;
    void prepare (int samples) { len = std::max (1, samples); d.prepare (len + 4); }
    void reset() { d.reset(); }
    float process (float x, float g)
    {
        const float old = d.at (len - 1), in = x - g * old;
        d.push (in);
        return old + g * in;
    }
};

struct DcBlock
{
    float x1 = 0.0f, y1 = 0.0f;
    float process (float x) { y1 = x - x1 + 0.9985f * y1; x1 = x; return y1; }
    void reset() { x1 = y1 = 0.0f; }
};

// Runs a shape at double rate, so distortion does not make harsh false notes.
struct Oversampled
{
    juce::dsp::Oversampling<float> os { 2, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true };
    void prepare() { os.initProcessing ((size_t) Engine::kChunk); os.reset(); }
    int latency() const { return (int) std::round (os.getLatencyInSamples()); }
    template <typename Shape> void process (float* l, float* r, int n, Shape&& shape)
    {
        float* chans[2] = { l, r };
        juce::dsp::AudioBlock<float> block (chans, 2, 0, (size_t) n);
        auto up = os.processSamplesUp (block);
        const int un = (int) up.getNumSamples();
        for (int c = 0; c < 2; ++c)
        {
            float* d = up.getChannelPointer ((size_t) c);
            for (int i = 0; i < un; ++i) d[i] = shape (d[i], c);
        }
        os.processSamplesDown (block);
    }
};

// Changes pitch with almost no delay. When its read point runs out of room it looks for the
// spot that matches best before it jumps, so notes stay smooth.
class QuickShifter
{
public:
    void prepare (double sampleRate, float windowMs = 45.0f)
    {
        room = (float) (sampleRate * windowMs * 0.001);
        fadeLen = (int) (sampleRate * 0.008);
        step = std::max (1, (int) (sampleRate / 11025.0));
        d.prepare ((int) room * 2 + fadeLen * 4 + 64 * step);
        delay = old = room * 0.5f; fade = 0;
    }
    void reset() { d.reset(); }
    int middle() const { return (int) (room * 0.5f); }   // its average delay
    float process (float x, float ratio)
    {
        d.push (x);
        const float move = 1.0f - ratio;
        delay += move;
        if (fade == 0 && (delay < lowest() || delay > room))
        {
            old = delay;
            // Look over the far half of the window for the best match.
            const float from = delay > room ? lowest() : room * 0.5f, to = delay > room ? room * 0.5f : room;
            float best = -1.0e9f, bestAt = from;
            for (float c = from; c < to; c += (float) step)
            {
                float dot = 0.0f, power = 1.0e-6f;
                for (int i = 0; i < 48; ++i)
                {
                    const float a = d.at ((int) old + i * step), b = d.at ((int) c + i * step);
                    dot += a * b; power += b * b;
                }
                const float score = dot / std::sqrt (power);
                if (score > best) { best = score; bestAt = c; }
            }
            delay = bestAt + (old - std::floor (old));
            fade = fadeLen;
        }
        if (fade == 0) return d.read (delay);
        const float t = (float) fade / (float) fadeLen, s = 0.5f - 0.5f * std::cos (kPi * t);
        --fade;
        old = std::max (2.0f, old + move);
        return d.read (delay) * (1.0f - s) + d.read (old) * s;
    }
private:
    // Reading faster than real time needs a head start for the fade.
    float lowest() const { return (float) fadeLen * 1.2f + 4.0f; }
    Delay d;
    float room = 1000.0f, delay = 0.0f, old = 0.0f;
    int fadeLen = 256, fade = 0, step = 4;
};

// A gentle ceiling: clean below 0.8, never above 1.
inline float softCeiling (float x)
{
    const float a = std::abs (x);
    if (a <= 0.8f) return x;
    return std::copysign (0.8f + 0.2f * std::tanh ((a - 0.8f) * 5.0f), x);
}

// Beat lengths used by several plugins.
constexpr float kBeatLengths[] = { 4.0f, 2.0f, 1.0f, 0.75f, 0.5f, 0.3333333f, 0.25f, 0.1666667f, 0.125f };
inline std::vector<const char*> beatNames() { return { "1 bar", "1/2", "1/4", "1/8 dotted", "1/8", "1/8 triplet", "1/16", "1/16 triplet", "1/32" }; }

// Scales for the plugins that need a key.
inline std::vector<const char*> keyNames() { return { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }; }
} // namespace msg::fx
