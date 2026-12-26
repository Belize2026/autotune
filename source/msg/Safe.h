#pragma once
#include <atomic>
#include <cmath>
#include <deque>
#include <vector>
#include <juce_audio_basics/juce_audio_basics.h>

namespace msg
{
// Some plugins send out broken numbers when they crash or start up. One of those would get stuck in our
// filters and echoes and make them silent for good, so they are taken out before they get in.
inline void cleanInput (juce::AudioBuffer<float>& b)
{
    for (int c = 0; c < b.getNumChannels(); ++c)
    {
        auto* x = b.getWritePointer (c);
        for (int i = 0; i < b.getNumSamples(); ++i) if (! (std::abs (x[i]) <= 16.0f)) x[i] = std::isfinite (x[i]) ? (x[i] > 0.0f ? 16.0f : -16.0f) : 0.0f;
    }
}

// Straight up to 0.75, then it bends gently and never passes 1. Kinder than cutting the tops off.
inline float softCeiling (float x)
{
    const float a = std::abs (x);
    return a <= 0.75f ? x : std::copysign (0.75f + 0.25f * std::tanh ((a - 0.75f) * 4.0f), x);
}

// Hides the jump when a sound suddenly becomes another sound, for example when you pick from a list.
// It works out where the old sound was going and glides from there to the new one in 6 ms.
// When there is no jump it does nothing at all.
class Smoother
{
public:
    void prepare (double rate) { length = std::max (8, (int) (rate * 0.006)); keep = std::exp (-1.0f / (float) (rate * 0.03)); *this = Smoother (length, keep); }
    void jump() { jumped = true; }
    // The next samples of a sound, before they are played. For mono, leave r empty.
    void process (float* l, float* r, int n)
    {
        float* x[2] = { l, r }; const int sides = r != nullptr ? 2 : 1;
        if (jumped && n > 1)
        {
            for (int c = 0; c < sides; ++c)
            {
                const float slope = y1[c] - y2[c], gap = y1[c] + slope - x[c][0];
                const bool loud = std::abs (gap) > usual[c] * 1.5f + 1.0e-5f;
                offset[c] = loud ? gap : 0.0f;
                bend[c] = loud ? juce::jlimit (-2.0f * std::abs (gap), 2.0f * std::abs (gap), (slope - (x[c][1] - x[c][0])) * (float) length) : 0.0f;
            }
            left = length; jumped = false;
        }
        for (int i = 0; i < n; ++i)
        {
            if (left > 0)
            {
                const float t = 1.0f - (float) left / (float) length, q = 1.0f - t;
                for (int c = 0; c < sides; ++c) x[c][i] += offset[c] * (1.0f + 2.0f * t) * q * q + bend[c] * t * q * q;
                --left;
            }
            for (int c = 0; c < sides; ++c)
            {
                usual[c] = std::max (usual[c] * keep, std::abs (x[c][i] - 2.0f * y1[c] + y2[c]));
                y2[c] = y1[c]; y1[c] = x[c][i];
            }
        }
    }
    Smoother() = default;
private:
    Smoother (int l, float k) : length (l), keep (k) {}
    float y1[2] {}, y2[2] {}, usual[2] {}, offset[2] {}, bend[2] {};
    int length = 288, left = 0;
    float keep = 0.999f;
    bool jumped = false;
};

// The sound thread's own copy of the controls, for the big plugins.
// Knobs glide to their new place, and a preset changes in a tiny quiet moment instead of with a click.
class HeldParams
{
public:
    std::atomic<float>* add (std::atomic<float>* from, bool isList = false)
    {
        own.emplace_back (from->load()); items.push_back ({ from, isList });
        return &own.back();
    }
    void prepare (double rate, int latency)
    {
        down = (float) (1.0 / (rate * 0.005)); up = (float) (1.0 / (rate * 0.010));
        glide = 1.0f - std::exp (-(float) kStep / (float) (rate * 0.015));
        late = latency; wait = 0; gain = 1.0f; lately = 0.0f; seen = done.load(); fresh = true;
        copyAll();
    }
    // Around the change of a preset.
    void presetStarts() { ++started; }
    void presetDone() { ++done; }
    // Start of a step. False means: keep the old values a moment longer, the sound is still fading down.
    bool update()
    {
        listChanged = anyChanged = false;
        if (started.load() != seen)
        {
            if ((gain > 0.0f && lately > 1.0e-4f) || started.load() != done.load()) return holding = true;
            seen = done.load(); wait = late; copyAll();
            return ! (holding = false);
        }
        if (fresh) { copyAll(); fresh = false; }
        else for (size_t i = 0; i < items.size(); ++i)
        {
            const float to = items[i].from->load (std::memory_order_relaxed), at = own[i].load (std::memory_order_relaxed);
            if (juce::exactlyEqual (to, at)) continue;
            anyChanged = true; if (items[i].isList) listChanged = true;
            own[i].store (items[i].isList || std::abs (to - at) < 1.0e-3f ? to : at + (to - at) * glide, std::memory_order_relaxed);
        }
        return true;
    }
    bool listJumped() const { return listChanged; }
    bool moved() const { return anyChanged; }
    void fade (float* l, float* r, int n)
    {
        lately *= 0.995f;
        for (int i = 0; i < n; ++i)
        {
            lately = std::max (lately, std::max (std::abs (l[i]), std::abs (r[i])));
            if (holding) gain = std::max (0.0f, gain - down);
            else if (wait > 0) --wait;
            else if (gain < 1.0f) gain = std::min (1.0f, gain + up);
            else continue;
            const float g = gain * gain * (3.0f - 2.0f * gain); l[i] *= g; if (r != l) r[i] *= g;
        }
    }
    static constexpr int kStep = 64;
private:
    void copyAll() { for (size_t i = 0; i < items.size(); ++i) own[i].store (items[i].from->load(), std::memory_order_relaxed); }
    struct Item { std::atomic<float>* from; bool isList; };
    std::vector<Item> items; std::deque<std::atomic<float>> own;
    std::atomic<int> started { 0 }, done { 0 };
    int seen = 0, late = 0, wait = 0;
    float gain = 1.0f, down = 0.1f, up = 0.05f, glide = 0.1f, lately = 0.0f;
    bool holding = false, fresh = true, listChanged = false, anyChanged = false;
};
} // namespace msg
