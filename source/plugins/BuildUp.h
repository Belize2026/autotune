#pragma once
#include "fx/Parts.h"
#include "msg/Theme.h"

namespace msg::fx
{
// One knob that takes any part of your song up to the drop.
class BuildUp : public Engine
{
public:
    enum { build, how, bars, every, thin, wash, stutter, noise, climb, wide, gap };

    static const Info& info()
    {
        static const Info i {
            "Build Up", "One knob that takes your whole song up to the drop. Draw it in your DAW, or let it do the last bars of every section by itself.",
            {
                { "build", "Build", "0 is your normal song. 100 is the moment before the drop. This is the knob to automate.", 0, 100, 0, "%" },
                choice ("how", "How", "By hand uses the big knob. By itself also builds before every new section.", { "By hand", "By itself" }, 1),
                choice ("bars", "Build length", "How long it builds when it works by itself.", { "1 bar", "2 bars", "4 bars", "8 bars" }, 1),
                choice ("every", "Section length", "How often a new section starts in your song.", { "4 bars", "8 bars", "16 bars" }, 0),
                { "thin", "Thin out", "Takes the bass and body away.", 0, 100, 70 },
                { "wash", "Wash", "Drowns it in a big hall.", 0, 100, 50 },
                { "stutter", "Stutter", "Repeats faster and faster near the end.", 0, 100, 60 },
                { "noise", "Noise", "Adds a rising wind.", 0, 100, 30 },
                { "climb", "Climb", "The pitch rises near the end.", 0, 12, 0, "st" },
                { "wide", "Wide", "Spreads out, so the drop feels solid in the middle.", 0, 100, 40 },
                choice ("gap", "Silence", "Cuts everything for a moment just before the drop.", { "None", "1/4 beat", "1/2 beat", "1 beat" }, 1),
            },
            {
                { "Classic Build", "Thin, wet and stuttering.", {} },
                { "Snare Roll Panic", "All about the stutter.", { { "stutter", 100 }, { "wash", 25 }, { "climb", 5 }, { "gap", 2 } } },
                { "Slow Wave", "Eight bars of rising water.", { { "bars", 3 }, { "every", 2 }, { "wash", 85 }, { "stutter", 0 }, { "noise", 60 }, { "gap", 0 } } },
                { "Hyper Lift", "Pitches up into the drop.", { { "climb", 12 }, { "stutter", 75 }, { "thin", 55 }, { "gap", 2 }, { "bars", 0 } } },
                { "Only The Silence", "Just the little gap before the drop.", { { "thin", 0 }, { "wash", 0 }, { "stutter", 0 }, { "noise", 0 }, { "wide", 0 }, { "gap", 3 } } },
                { "My Own Hand", "Nothing happens until you move the big knob.", { { "how", 0 }, { "build", 50 }, { "gap", 0 } } },
            }, { "Controls" }, false, 0 };
        return i;
    }

    void prepare (double rate) override
    {
        rm.prepare (rate); for (int c = 0; c < 2; ++c) { hp[c].reset(); hp2[c].reset(); wind[c].reset(); past[c].prepare ((int) (rate * 2.6)); up[c].prepare (rate, 50.0f); } amt = 0.0f; since = 0; loopLen = 0; cut = 1.0f; rnd = {}; heard = alive = 0.0f; stutterMix = 0.0f; climbMix = 0.0f;
    }

    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        static const double lens[] = { 4, 8, 16, 32 }, secs[] = { 16, 32, 64 }, gaps[] = { 0, 0.25, 0.5, 1.0 }; const float calm = fallFor (sr, 0.6); const double sec = secs[(int) v[every]], len = std::min (lens[(int) v[bars]], sec);
        for (int c = 0; c < 2; ++c) wind[c].set (sr, 700.0f * std::exp2 (amt * 3.5f), 1.4f);
        for (int i = 0; i < n; ++i)
        {
            const double beat = t.ppq + t.beatsPerSample * i, in = beat - std::floor (beat / sec) * sec; float want = v[build] / 100.0f; bool hush = false;
            if (v[how] > 0.5f) { const double left = sec - in; if (left < len) want = std::max (want, (float) (1.0 - left / len)); hush = left < gaps[(int) v[gap]]; } else if (want > 0.985f && v[gap] > 0.5f) hush = wrap1 (beat) > 1.0 - gaps[(int) v[gap]];
            heard = std::max (heard * calm, std::abs (l[i]) + std::abs (r[i])); alive += ((heard > 0.003f ? 1.0f : 0.0f) - alive) * 0.001f;     // no wind over a silent track
            // Down is instant: that is the drop.
            amt = want < amt - 0.2f ? want : amt + (want - amt) * 0.002f; shown.store (amt, std::memory_order_relaxed);
            float x[2] = { l[i], r[i] };
            for (int c = 0; c < 2; ++c) past[c].push (x[c]);
            // Stutter: hold a piece and repeat it, and make the piece shorter as the build goes on.
            const float st = v[stutter] / 100.0f, near = clamp01 ((amt - 0.45f) / 0.55f) * (st > 0.01f ? 1.0f : 0.0f); const double piece = near < 0.01f ? 0.0 : near < 0.4f ? 1.0 : near < 0.65f ? 0.5 : near < 0.85f ? 0.25 : 0.125;
            const float hold = piece > 0.0 ? st : 0.0f; stutterMix += (hold - stutterMix) * 0.004f;
            if (piece > 0.0)
            {
                const int size = std::max (32, std::min ((int) (sr * 1.2), (int) (piece / t.beatsPerSample))); const auto k = (juce::int64) std::floor (beat); const double inBeat = wrap1 (beat);
                const int at = (int) (inBeat / t.beatsPerSample); if (k != since || size != loopLen) { since = k; loopLen = size; }
                const int ago = at - at % size; const float e = std::min (1.0f, (float) std::min (at % size, size - at % size) / (float) (sr * 0.002)), first = (float) (1.0 - (double) (at / size) * piece * 0.12);
                for (int c = 0; c < 2; ++c) x[c] = lerp (x[c], ago == 0 ? x[c] : past[c].at (std::min (ago, past[c].size - 8)) * e * first, stutterMix);
            }
            else stutterMix = 0.0f;
            const float rise = v[climb] * amt * amt; climbMix += ((rise > 0.02f ? 1.0f : 0.0f) - climbMix) * 0.002f;
            const float hz = 20.0f * std::pow (90.0f, amt * v[thin] / 100.0f), w = amt * v[wash] / 100.0f; if ((i & 7) == 0) for (int c = 0; c < 2; ++c) { hp[c].set (sr, hz, 0.75f); hp2[c].set (sr, hz, 0.6f); }
            const float thinMix = clamp01 (amt * v[thin] * 0.5f), nz = v[noise] / 100.0f * amt * amt * 0.35f * alive;
            for (int c = 0; c < 2; ++c)
            {
                const float s = up[c].process (x[c], std::exp2 (rise / 12.0f)); x[c] = lerp (x[c], s, climbMix); x[c] = lerp (x[c], hp2[c].highpass (hp[c].highpass (x[c])), thinMix); x[c] += wind[c].bandpass (rnd.next()) * nz;
            }
            const float m = 0.5f * (x[0] + x[1]), d = 0.5f * (x[0] - x[1]) * (1.0f + 1.4f * amt * v[wide] / 100.0f), low = 1.0f - 0.2f * amt * v[wide] / 100.0f; x[0] = m * low + d; x[1] = m * low - d;
            float ra, rb; rm.process (x[0] * w, x[1] * w, 1.5f + 3.0f * amt, 0.9f, 0.65f, ra, rb); x[0] = x[0] * (1.0f - 0.45f * w) + ra * 1.5f; x[1] = x[1] * (1.0f - 0.45f * w) + rb * 1.5f;
            cut += ((hush ? 0.0f : 1.0f) - cut) * (hush ? 0.01f : 0.05f); l[i] = softCeilingAbove (x[0] * cut); r[i] = softCeilingAbove (x[1] * cut);
        }
    }

    bool draw (juce::Graphics& g, juce::Rectangle<float> r) override
    {
        const float a = shown.load(); g.setColour (colours::ink); g.setFont (font (14.0f, true)); g.drawText (a < 0.01f ? "Waiting" : a > 0.95f ? "Drop!" : "Building", r.removeFromTop (20.0f), juce::Justification::left);
        const int n = 14; const float w = r.getWidth() / (float) n; for (int k = 0; k < n; ++k) { const float h = r.getHeight() * (0.12f + 0.88f * (float) (k + 1) / (float) n); const auto b = juce::Rectangle<float> (r.getX() + w * (float) k, r.getBottom() - h, w, h).reduced (2.0f, 0.0f); g.setColour (a * (float) n > (float) k ? colours::pink : colours::paper); g.fillRoundedRectangle (b, 4.0f); g.setColour (colours::ink); g.drawRoundedRectangle (b, 4.0f, 1.5f); }
        return true;
    }
private:
    static float softCeilingAbove (float x) { return std::abs (x) < 0.98f ? x : (x > 0 ? 1.0f : -1.0f) * (0.98f + 0.4f * std::tanh ((std::abs (x) - 0.98f) * 2.5f)); }     // your song is not touched unless it is far too loud
    Room rm; Filter hp[2], hp2[2], wind[2]; Delay past[2]; QuickShifter up[2]; Noise rnd; float amt = 0.0f, cut = 1.0f, stutterMix = 0.0f, climbMix = 0.0f, heard = 0.0f, alive = 0.0f; juce::int64 since = 0; int loopLen = 0; std::atomic<float> shown { 0.0f };
};
} // namespace msg::fx
