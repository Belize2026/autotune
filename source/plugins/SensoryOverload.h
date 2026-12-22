#pragma once
#include "fx/Parts.h"
#include "fx/Rack.h"
#include "msg/Theme.h"

namespace msg::fx
{
// Everything comes closer, brighter and louder until it is too much. Then it stops, and there is only quiet.
class SensoryOverload : public Engine
{
public:
    enum { amount, when, by, sharp, close, ringing, stop, guard };
    static const Info& info()
    {
        static const Info i {
            "Sensory Overload", "Everything gets closer, brighter and louder, all at once. Then it suddenly stops. A build-up that feels like the real thing.",
            {
                { "amount", "Too much", "How far it goes before it stops.", 0, 100, 70, "%" },
                choice ("when", "It builds for", "Or move it yourself with the next knob.", { "2 beats", "1 bar", "2 bars", "4 bars", "8 bars", "I move it myself" }, 2),
                { "by", "My own build", "Only for: I move it myself. Zero is calm. Full is the most, and just after that it stops.", 0, 100, 0 },
                { "sharp", "Too bright", "How sharp everything gets.", 0, 100, 60 },
                { "close", "Too close", "The room shrinks and copies crowd around you.", 0, 100, 60 },
                { "ringing", "Ringing", "A soft high tone that comes with it.", 0, 100, 15 },
                { "stop", "Then quiet", "How long the quiet lasts at the end.", 0, 100, 40 },
                onOff ("guard", "Protect my ears", "Holds the volume and the sharp sounds at a safe level. It still feels big.", true),
            },
            {
                { "Shopping Centre", "Two bars, then quiet.", {} },
                { "Before The Drop", "A big build over eight bars.", { { "when", 4 }, { "amount", 90 }, { "stop", 25 }, { "close", 80 } } },
                { "Little Waves", "A small rush in every bar.", { { "when", 1 }, { "amount", 45 }, { "stop", 15 }, { "ringing", 0 } } },
                { "Hands Over Ears", "A long and total quiet.", { { "when", 2 }, { "stop", 100 }, { "amount", 85 } } },
                { "All The Lights Are On", "Very bright and very close.", { { "sharp", 100 }, { "close", 100 }, { "amount", 80 }, { "ringing", 35 } } },
                { "My Own Build", "Draw the second knob in your song.", { { "when", 5 }, { "by", 60 } } },
            } };
        return i;
    }
    void prepare (double rate) override { for (int c = 0; c < 2; ++c) { d[c].prepare ((int) (rate * 0.06)); top[c].reset(); cutHi[c].reset(); under[c].reset(); dc[c].reset(); clip[c].reset(); } rm.prepare (rate); safe.prepare (rate, -1.5f); level.setup (rate, 30.0f, 400.0f); level.reset(); mine.setup (rate, 30.0f, 400.0f); mine.reset(); gate = 1; turn = tone = bee = 0; now = -1; }
    int latency() const override { return safe.latencySamples(); }
    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        static const double lens[] = { 2, 4, 8, 16, 32 }; const int w = (int) v[when]; const float a = v[amount] / 100.0f, dt = 1.0f / (float) sr, go = glideFor (sr, 12.0), shut = glideFor (sr, 1.2), open = glideFor (sr, 25.0); const bool care = v[guard] > 0.5f;
        const double len = w < 5 ? lens[w] : 4.0, x0 = wrap1 (t.ppq / len), hush = v[stop] < 0.5f ? 0.0 : (0.03 + 0.22 * v[stop] / 100.0) * (len < 4 ? 1.0 : std::min (1.0, 8.0 / len + 0.12)); float want = w < 5 ? (float) std::min (1.0, x0 / (1.0 - hush)) : v[by] / 100.0f; const bool quiet = w < 5 ? x0 > 1.0 - hush : v[by] > 99.2f && v[stop] > 0.5f; if (now < 0) now = want;
        const float bright = v[sharp] / 100.0f, near = v[close] / 100.0f;
        for (int i = 0; i < n; ++i)
        {
            now += (want - now) * (want < now ? shut : go); const float e = now * now * a, up = e * bright, by_ = e * near; if ((i & 15) == 0) for (int c = 0; c < 2; ++c) { top[c].set (sr, 3600.0f, 0.6f); cutHi[c].set (sr, 7000.0f, 0.7f); under[c].set (sr, 30.0f + 260.0f * e * bright, 0.7f); }
            const float x[2] = { l[i], r[i] }; turn = wrapF (turn + (0.4f + 5.0f * e) * dt); bee = wrapF (bee + (5.0f + 9.0f * e) * dt); const float in = level.process (0.5f * (x[0] * x[0] + x[1] * x[1])), shake = 1.0f - 0.3f * e * (0.5f + 0.5f * std::sin (kTau * bee)); float y[2], z[2];
            for (int c = 0; c < 2; ++c)
            {
                float q = x[c]; if (e > 0.001f) { q = lerp (q, under[c].highpass (q), std::min (1.0f, up * 4.0f)); q += top[c].highpass (q) * (dbToGain (13.0f * up) - 1.0f); const float drive = 1.0f + 7.0f * e; q = lerp (q, dc[c].process (clip[c].process (q * drive) / std::pow (drive, 0.45f)), std::min (1.0f, e * 5.0f)) * shake * dbToGain (6.0f * e); } else { under[c].highpass (q); top[c].highpass (q); }
                d[c].push (q); const float s = (float) sr; q += by_ * 0.55f * (d[c].read (s * (0.011f + 0.004f * std::sin (kTau * wrapF (turn + 0.5f * (float) c)))) - d[1 - c].read (s * (0.019f + 0.005f * std::sin (kTau * wrapF (turn * 1.0f + 0.25f + 0.5f * (float) c))))); y[c] = q;
            }
            // A tiny box of a room that gets louder.
            rm.process (y[0] * by_, y[1] * by_, 0.35f, 0.25f, 0.9f, z[0], z[1]); tone = wrapF (tone + 6100.0f * dt); const float ring = std::sin (kTau * tone) * v[ringing] / 100.0f * e * (care ? 0.05f : 0.12f) * std::min (1.0f, std::sqrt (in) * 14.0f);
            gate += ((quiet ? 0.0f : 1.0f) - gate) * (quiet ? shut : open); for (int c = 0; c < 2; ++c) y[c] += 0.8f * z[c];
            // The ear guard lets it get about 3 dB louder and no more.
            const float out = mine.process (0.5f * (y[0] * y[0] + y[1] * y[1])), more = care ? std::min (1.0f, 1.4f * std::sqrt ((in + 1.0e-8f) / (out + 1.0e-8f))) : 1.0f; for (int c = 0; c < 2; ++c) { y[c] *= more; if (care && e > 0.001f) y[c] -= cutHi[c].highpass (y[c]) * 0.55f * std::min (1.0f, up * 1.5f); else cutHi[c].highpass (y[c]); y[c] = (y[c] + ring) * gate; }
            safe.process (y[0], y[1]); l[i] = softCeiling (y[0]); r[i] = softCeiling (y[1]);
        }
        shown.store (now * a, std::memory_order_relaxed); hushed.store (gate < 0.5f, std::memory_order_relaxed);
    }
    bool draw (juce::Graphics& g, juce::Rectangle<float> r) override
    {
        const float e = shown.load(); const bool q = hushed.load(); g.setColour (colours::ink); g.setFont (font (14, true)); g.drawText (q ? "Quiet" : e > 0.6f ? "Too much" : e > 0.25f ? "Getting close" : "Fine", r.removeFromTop (20), juce::Justification::left); const auto c = r.getCentre(); const float s = std::min (r.getHeight(), r.getWidth()) * 0.5f;
        // In Calm View this is one soft circle that changes size, with no sharp lines.
        if (! q && ! calm::on()) for (int k = 0; k < 18; ++k) { const float a = kTau * (float) k / 18.0f, len = s * (0.45f + 0.75f * e * (k & 1 ? 1.0f : 0.7f)); const juce::Point<float> way (std::cos (a) * 1.5f, std::sin (a)); g.setColour (k & 1 ? colours::pink : colours::teal); g.drawLine ({ c + way * (s * 0.42f), c + way * len }, 3.5f); }
        const float w = q ? 8.0f : s * (0.5f + (calm::on() ? e : 0.0f)); g.setColour (q ? colours::ink : colours::paper); g.fillEllipse (juce::Rectangle<float> (w * 2, w * 2).withCentre (c)); g.setColour (colours::ink); g.drawEllipse (juce::Rectangle<float> (w * 2, w * 2).withCentre (c), 3); return true;
    }
private:
    Delay d[2]; Filter top[2], cutHi[2], under[2]; DcBlock dc[2]; msg::fx::SoftClip clip[2]; Room rm; msg::LookaheadLimiter safe; Envelope level, mine; float gate = 1, turn = 0, tone = 0, bee = 0, now = -1; std::atomic<float> shown { 0.0f }; std::atomic<bool> hushed { false };
};
} // namespace msg::fx
