#pragma once
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <cmath>
#include <vector>
#include "msg/MsgDSP.h"

// Sound tools made for bass: a note tracker, a bell filter that can move, a phase-locked
// octave down, note length control and the pump.
namespace msg::bass
{
//==============================================================================
// Finds the note of a bass or 808, from about 26 Hz to 260 Hz.
// It works on a slowed down copy of the sound (about 4 kHz), so it is very light.
class BassTracker
{
public:
    void prepare (double sampleRate)
    {
        decim = std::max (1, (int) std::round (sampleRate / 4000.0));
        rate = sampleRate / decim;
        using C = juce::dsp::IIR::Coefficients<float>;
        lp1.coefficients = C::makeLowPass (sampleRate, 420.0f, 0.5412f);
        lp2.coefficients = C::makeLowPass (sampleRate, 420.0f, 1.3066f);
        lp1.reset(); lp2.reset();
        maxLag = (int) std::ceil (rate / 26.0);
        minLag = std::max (4, (int) std::floor (rate / 260.0));
        window = maxLag + 40;
        size = window + maxLag + 2;
        ring.assign ((size_t) size, 0.0f);
        flat.assign ((size_t) size, 0.0f);
        diff.assign ((size_t) maxLag + 2, 1.0f);
        pos = count = sinceHop = 0;
        hz = 0.0f;
    }

    // Returns true when it has just looked again.
    bool push (float x)
    {
        const float y = lp2.processSample (lp1.processSample (x));
        if (++count < decim) return false;
        count = 0;
        ring[(size_t) pos] = y;
        pos = (pos + 1) % size;
        if (++sinceHop < 48) return false; // about every 12 ms
        sinceHop = 0;
        analyse();
        return true;
    }

    float hz = 0.0f; // 0 when there is no clear note

private:
    void analyse()
    {
        double energy = 0.0;
        for (int i = 0; i < size; ++i)
        {
            flat[(size_t) i] = ring[(size_t) ((pos + i) % size)];
            energy += (double) flat[(size_t) i] * flat[(size_t) i];
        }
        if (energy / size < 1.0e-6) { hz = 0.0f; return; } // quieter than -60 dB

        // YIN pitch detection.
        double running = 0.0;
        diff[0] = 1.0f;
        for (int lag = 1; lag <= maxLag; ++lag)
        {
            double d = 0.0;
            for (int i = 0; i < window; ++i)
            {
                const double e = (double) flat[(size_t) i] - flat[(size_t) (i + lag)];
                d += e * e;
            }
            running += d;
            diff[(size_t) lag] = running > 1.0e-12 ? (float) (d * lag / running) : 1.0f;
        }
        int best = -1;
        for (int lag = minLag; lag < maxLag; ++lag)
            if (diff[(size_t) lag] < 0.18f)
            {
                while (lag + 1 < maxLag && diff[(size_t) lag + 1] < diff[(size_t) lag]) ++lag;
                best = lag;
                break;
            }
        if (best < 2) { hz = 0.0f; return; }
        const float a = diff[(size_t) best - 1], b = diff[(size_t) best], c = diff[(size_t) best + 1];
        const float den = a - 2.0f * b + c;
        const float shift = std::abs (den) > 1.0e-9f ? juce::jlimit (-0.5f, 0.5f, 0.5f * (a - c) / den) : 0.0f;
        hz = (float) (rate / ((double) best + shift));
    }

    juce::dsp::IIR::Filter<float> lp1, lp2;
    std::vector<float> ring, flat, diff;
    double rate = 4000.0;
    int decim = 12, maxLag = 154, minLag = 15, window = 190, size = 346, pos = 0, count = 0, sinceHop = 0;
};

//==============================================================================
// State variable filter that stays smooth while its frequency moves.
struct MovingFilter
{
    void prepare (double sampleRate) { sr = sampleRate; ic1 = ic2 = 0.0f; }

    void setLowPass (float hz, float q) { setup (hz, 1.0f / q); m1 = 0.0f; low = 1.0f; dry = 0.0f; }
    void setBell (float hz, float q, float gainDb)
    {
        const float A = std::pow (10.0f, gainDb / 40.0f);
        setup (hz, 1.0f / (q * A));
        m1 = k * (A * A - 1.0f); low = 0.0f; dry = 1.0f;
    }
    float process (float x)
    {
        const float v3 = x - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;
        return dry * x + m1 * v1 + low * v2;
    }

private:
    void setup (float hz, float damping)
    {
        const float g = (float) std::tan (juce::MathConstants<double>::pi * juce::jlimit (10.0, sr * 0.45, (double) hz) / sr);
        k = damping;
        a1 = 1.0f / (1.0f + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }
    double sr = 44100.0;
    float k = 1.0f, a1 = 1.0f, a2 = 0.0f, a3 = 0.0f, m1 = 0.0f, low = 0.0f, dry = 1.0f, ic1 = 0.0f, ic2 = 0.0f;
};

//==============================================================================
// Octave down. It flips the bass upside down on every other wave, which makes a tone at
// half the speed, then filters away everything above it. Starts at once, with no wait for the tracker.
class OctaveDown
{
public:
    void prepare (double sampleRate)
    {
        for (auto* f : { &in1, &in2, &out1, &out2 }) f->prepare (sampleRate);
        env.setup (sampleRate, 5.0f, 120.0f); env.reset();
        fade.setup (sampleRate, 40.0f, 40.0f); fade.reset();
        flip = 1.0f; armed = false;
        setNote (55.0f);
    }
    void setNote (float hz)
    {
        in1.setLowPass (hz * 1.3f, 0.7071f);  in2.setLowPass (hz * 1.3f, 0.7071f);
        out1.setLowPass (hz * 0.6f, 0.5412f); out2.setLowPass (hz * 0.6f, 1.3066f);
        // Below about 28 Hz nobody can hear it, it would only eat up loudness.
        audible = juce::jlimit (0.0f, 1.0f, (hz * 0.5f - 25.0f) / 7.0f);
    }
    float process (float x)
    {
        const float y = in2.process (in1.process (x));
        const float e = env.process (std::abs (y));
        if (y < -0.15f * e) armed = true;
        if (armed && y >= 0.0f) { flip = -flip; armed = false; }
        return out2.process (out1.process (y * flip)) * fade.process (audible) * 1.5f;
    }
private:
    MovingFilter in1, in2, out1, out2;
    Envelope env, fade;
    float flip = 1.0f, audible = 1.0f;
    bool armed = false;
};

//==============================================================================
// Note length: works out how far each note has faded and holds it up (longer) or lets it drop faster (shorter).
class NoteLength
{
public:
    void prepare (double sampleRate)
    {
        now.setup (sampleRate, 3.0f, 90.0f); now.reset();
        peak.setup (sampleRate, 3.0f, 2500.0f); peak.reset();
        smooth.setup (sampleRate, 5.0f, 20.0f); smooth.reset(); smooth.value = 1.0f;
    }
    float process (float absInput, float amount)
    {
        const float n = now.process (absInput), p = peak.process (absInput);
        float target = 1.0f;
        if (std::abs (amount) > 0.001f)
        {
            const float level = gainToDb (n);
            const float faded = std::min (0.0f, level - gainToDb (p) + 2.0f); // 0 or less
            float db = amount > 0.0f ? std::min (15.0f, -faded * 0.75f * amount) : std::max (-48.0f, faded * 2.0f * -amount);
            // Do not lift background noise between notes.
            if (db > 0.0f) db *= juce::jlimit (0.0f, 1.0f, (level + 60.0f) / 15.0f);
            target = dbToGain (db);
        }
        return smooth.process (target);
    }
private:
    Envelope now, peak, smooth;
};

//==============================================================================
// The pump: a dip at the start of every beat that rises back up. phase is 0 to 1 through the beat.
class Pump
{
public:
    void prepare (double sampleRate) { smooth.setup (sampleRate, 3.0f, 3.0f); smooth.reset(); smooth.value = 1.0f; }
    float process (double phase, float amount, float length)
    {
        const float t = juce::jlimit (0.0f, 1.0f, (float) phase / std::max (0.05f, length));
        const float rise = t * t * (3.0f - 2.0f * t);
        return smooth.process (1.0f - amount * (1.0f - rise));
    }
private:
    Envelope smooth;
};
} // namespace msg::bass
