#pragma once
#include "fx/Squash.h"

namespace msg::fx
{
// The sound has a battery. Being loud uses it up. Quiet moments charge it again.
class SocialBattery : public Engine
{
public:
    enum { amount, runs, charge, quiet, dull, wobble, empty, every };
    static const Info& info()
    {
        static const Info i {
            "Social Battery", "Your sound has a battery. Loud parts use it up, and it gets quiet, dull and wobbly. A rest charges it again.",
            {
                { "amount", "How tired it gets", "How much you hear it when the battery is low.", 0, 100, 80, "%" },
                { "runs", "Runs out", "How fast loud sounds use the battery.", 0, 100, 50 },
                { "charge", "Charges up", "How fast it charges in quiet moments.", 0, 100, 50 },
                { "quiet", "Gets quiet", "A tired sound is quieter.", 0, 100, 50 },
                { "dull", "Gets dull", "A tired sound loses its sparkle.", 0, 100, 70 },
                { "wobble", "Gets wobbly", "A tired sound can not hold its note.", 0, 100, 45 },
                choice ("empty", "When it is empty", "Keep going, or stop until it has charged a little.", { "Keep going", "Shut down" }, 0),
                choice ("every", "Full again", "Starts with a full battery at these times, so your song stays in shape.", { "Only by resting", "Every bar", "Every 2 bars", "Every 4 bars", "Every 8 bars" }, 0),
            },
            {
                { "Long Day", "Gets tired slowly.", {} },
                { "Party Is Over", "Falls apart, then stops.", { { "runs", 75 }, { "empty", 1 }, { "wobble", 85 }, { "charge", 45 } } },
                { "New Day Every Bar", "Fresh on every bar, tired at the end.", { { "every", 1 }, { "runs", 90 }, { "charge", 0 }, { "quiet", 70 } } },
                { "Old Phone", "Empty all the time.", { { "runs", 100 }, { "charge", 20 }, { "dull", 100 }, { "quiet", 30 } } },
                { "Needs A Nap", "Four bars, then a fresh start.", { { "every", 3 }, { "runs", 55 }, { "charge", 5 }, { "wobble", 70 } } },
                { "Only Quieter", "A slow and gentle compressor.", { { "dull", 0 }, { "wobble", 0 }, { "quiet", 60 }, { "runs", 60 }, { "charge", 70 } } },
            } };
        return i;
    }
    int latency() const override { return (int) (sr * 0.007); }
    void prepare (double rate) override { power = 1; off = false; mute = 1; last = -1; wait = (int) (rate * 0.007); turn = 0; tired = 0; for (int c = 0; c < 2; ++c) { d[c].prepare (wait * 3); lp[c].reset(); } level.setup (rate, 10.0f, 180.0f); level.reset(); }
    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        const float a = v[amount] / 100.0f, dt = 1.0f / (float) sr, use = 0.045f * std::pow (60.0f, v[runs] / 100.0f), fill = 0.04f * std::pow (40.0f, v[charge] / 100.0f) * (v[charge] < 0.5f ? 0.0f : 1.0f); static const double bars[] = { 0, 1, 2, 4, 8 }; const double span = bars[(size_t) v[every]] * 4.0;
        if (span > 0) { const auto k = floorTo (t.ppq / span); if (k != last) { last = k; power = 1; off = false; } }
        const float w = smooth (tired) * a; for (auto& f : lp) f.set (sr, 19000.0f * std::pow (0.022f, w * v[dull] / 100.0f), 0.7f); const float dark = std::min (1.0f, w * v[dull] / 100.0f * 12.0f), soft = dbToGain (-22.0f * w * v[quiet] / 100.0f), shake = w * v[wobble] / 100.0f, stop = glideFor (sr, 160.0), slow = glideFor (sr, 90.0);
        for (int i = 0; i < n; ++i)
        {
            const float loud = std::sqrt (level.process (0.5f * (l[i] * l[i] + r[i] * r[i])) + 1.0e-12f), work = std::min (1.6f, loud * 3.3f); power = clamp01 (power + dt * (fill * std::max (0.0f, 1.0f - work) - use * work)); tired += (clamp01 ((0.75f - power) / 0.75f) - tired) * slow;
            if (v[empty] > 0.5f) { if (power < 0.01f) off = true; else if (power > 0.3f) off = false; } else off = false; if (off && fill <= 0.0f && span <= 0) power = std::min (1.0f, power + dt * 0.1f); mute += ((off ? 1.0f - a : 1.0f) - mute) * stop;
            turn = wrapF (turn + 0.83f * dt); const float move = (float) wait * (1.0f + shake * (0.62f * std::sin (kTau * turn) + 0.1f * std::sin (kTau * wrapF (turn * 5.0f))));
            float* io[2] = { l + i, r + i }; for (int c = 0; c < 2; ++c) { d[c].push (*io[c]); float z = shake < 0.001f ? d[c].at (wait) : d[c].read (move); z = lerp (z, lp[c].lowpass (z), dark); *io[c] = z * soft * mute; }
        }
        shown.store (power, std::memory_order_relaxed); sleeping.store (off, std::memory_order_relaxed);
    }
    bool draw (juce::Graphics& g, juce::Rectangle<float> r) override
    {
        const float p = shown.load(); const bool z = sleeping.load(); g.setColour (colours::ink); g.setFont (font (14.0f, true)); g.drawText ("Battery " + juce::String (juce::roundToInt (p * 100.0f)) + "%", r.removeFromTop (22.0f), juce::Justification::left); g.setFont (font (13.0f)); g.drawText (z ? "Shut down. It needs a rest." : p > 0.7f ? "Feeling good" : p > 0.35f ? "Getting tired" : "Very tired", r.removeFromBottom (20.0f), juce::Justification::left);
        auto b = r.withSizeKeepingCentre (std::min (200.0f, r.getWidth()), std::min (62.0f, r.getHeight() - 8.0f)); const auto tip = b.removeFromRight (12.0f); g.setColour (colours::ink); g.fillRoundedRectangle (tip.withSizeKeepingCentre (12.0f, b.getHeight() * 0.45f), 4.0f); g.setColour (colours::paper); g.fillRoundedRectangle (b, 10.0f); g.setColour (p > 0.35f ? colours::teal : colours::pink); auto f = b.reduced (6.0f); g.fillRoundedRectangle (f.withWidth (std::max (6.0f, f.getWidth() * p)), 6.0f); g.setColour (colours::ink); g.drawRoundedRectangle (b, 10.0f, 3.0f); return true;
    }
    float left() const { return shown.load(); }
private:
    static float smooth (float x) { return x * x * (3.0f - 2.0f * x); }
    Delay d[2]; Filter lp[2]; Envelope level; float power = 1, tired = 0, mute = 1, turn = 0; bool off = false; juce::int64 last = -1; int wait = 300; std::atomic<float> shown { 1.0f }; std::atomic<bool> sleeping { false };
};
} // namespace msg::fx
