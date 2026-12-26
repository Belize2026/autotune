#pragma once
#include "fx/Parts.h"
#include "msg/Theme.h"

namespace msg::fx
{
// An EQ that speaks plain words.
class EasyEq : public Engine
{
public:
    enum { amount, boom, warmth, mud, body, voice, bite, ess, air, lowcut, highcut, find };
    static constexpr int kBells = 8;
    static float hzOf (int k) { static const float hz[] = { 60, 150, 300, 700, 1800, 3800, 7000, 12000 }; return hz[k]; }

    static const Info& info()
    {
        static const Info i {
            "Easy EQ", "An EQ in plain words. Turn up what you want more of. Turn down what bothers you.",
            {
                { "amount", "EQ", "How much of your changes you hear. Move it to 0 and back to compare.", 0, 100, 100, "%" },
                { "boom", "Boom", "The deep part you feel in your chest.", -12, 12, 0, "dB" },
                { "warmth", "Warmth", "Makes it full and cosy. Too much is woolly.", -12, 12, 0, "dB" },
                { "mud", "Mud", "Sounds like a blanket over the speaker. Usually turn this down.", -12, 12, 0, "dB" },
                { "body", "Boxy", "Sounds like it is inside a box. Usually turn this down.", -12, 12, 0, "dB" },
                { "voice", "Clear", "Where words live. Turn up to understand them.", -12, 12, 0, "dB" },
                { "bite", "Bite", "Makes it cut through. Too much hurts.", -12, 12, 0, "dB" },
                { "ess", "Hiss", "S and T sounds and hats. Turn down if it stings.", -12, 12, 0, "dB" },
                { "air", "Air", "Shiny and expensive.", -12, 12, 0, "dB" },
                { "lowcut", "Remove rumble", "Removes everything below this. 80 to 120 is good for vocals.", 20, 600, 20, "Hz" },
                { "highcut", "Remove top", "Removes everything above this.", 1500, 20000, 20000, "Hz" },
                choice ("find", "Help me find it", "Plays only one part, so you can hear what each word means.", { "Off", "Boom", "Warmth", "Mud", "Boxy", "Clear", "Bite", "Hiss", "Air" }, 0),
            },
            {
                { "Flat", "No changes yet.", {} },
                { "Clear Vocal", "Clean low end and clear words.", { { "lowcut", 100 }, { "mud", -3 }, { "body", -2 }, { "voice", 2 }, { "bite", 2 }, { "air", 4 } } },
                { "Bedroom Fix", "For vocals recorded in a small room.", { { "lowcut", 110 }, { "warmth", -2 }, { "mud", -5 }, { "body", -4 }, { "voice", 3 }, { "air", 5 } } },
                { "Hyperpop Shine", "Thin and glittery.", { { "lowcut", 160 }, { "mud", -4 }, { "voice", 2 }, { "bite", 4 }, { "air", 8 } } },
                { "Big 808", "Deep, with less mud.", { { "boom", 5 }, { "mud", -4 }, { "body", 2 }, { "highcut", 9000 } } },
                { "Softer", "Takes the pain out of harsh sounds.", { { "bite", -4 }, { "ess", -5 }, { "warmth", 2 } } },
                { "Old Phone", "Only the middle is left.", { { "lowcut", 400 }, { "highcut", 3200 }, { "voice", 6 }, { "body", 4 }, { "output", -2 } } },
            }, { "Controls" }, false, 0, 120, 0 };
        return i;
    }

    void prepare (double) override { for (int c = 0; c < 2; ++c) { for (auto& f : bell[c]) f.reset(); for (auto& f : cut[c]) f.reset(); for (auto& f : only[c]) f.reset(); } }

    void process (float* l, float* r, int n, const float* v, const Transport&) override
    {
        const float a = v[amount] / 100.0f; float* io[2] = { l, r }; const int f = (int) v[find]; float g[kBells];
        for (int k = 0; k < kBells; ++k) g[k] = dbToGain (v[boom + k] * a);
        const float lo = 20.0f * std::pow (v[lowcut] / 20.0f, a), hi = 20000.0f * std::pow (v[highcut] / 20000.0f, a); const bool useLo = lo > 21.0f, useHi = hi < 19500.0f;
        for (int c = 0; c < 2; ++c)
        {
            for (int k = 0; k < kBells; ++k) bell[c][k].set (sr, hzOf (k), 0.75f / std::sqrt (std::max (0.2f, g[k])));
            cut[c][0].set (sr, lo, 0.541f); cut[c][1].set (sr, lo, 1.307f); cut[c][2].set (sr, hi, 0.541f); cut[c][3].set (sr, hi, 1.307f); if (f > 0) for (auto& q : only[c]) q.set (sr, hzOf (f - 1), 1.1f);
            for (int i = 0; i < n; ++i)
            {
                float x = io[c][i]; for (int k = 0; k < kBells; ++k) if (std::abs (g[k] - 1.0f) > 0.0005f) x = bell[c][k].bell (x, g[k]);
                if (useLo) x = cut[c][1].highpass (cut[c][0].highpass (x));
                if (useHi) x = cut[c][3].lowpass (cut[c][2].lowpass (x));
                if (f > 0) x = only[c][1].bandpass (only[c][0].bandpass (x)) * 1.6f;
                io[c][i] = x;
            }
        }
    }
    // The line on the picture, in dB.
    static float curve (const std::vector<float>& v, float hz)
    {
        const float a = v[amount] / 100.0f; std::complex<float> s (0.0f, 1.0f); float db = 0.0f;
        for (int k = 0; k < kBells; ++k) { const float g = dbToGain (v[(size_t) (boom + k)] * a), q = 0.75f / std::sqrt (std::max (0.2f, g)); const auto x = s * (std::tan (kPi * hz / 48000.0f) / std::tan (kPi * hzOf (k) / 48000.0f)); db += gainToDb (std::abs ((x * x + x * (g / q) + 1.0f) / (x * x + x / q + 1.0f))); }
        const float lo = 20.0f * std::pow (v[lowcut] / 20.0f, a), hi = 20000.0f * std::pow (v[highcut] / 20000.0f, a); if (lo > 21.0f) db -= 10.0f * std::log10 (1.0f + std::pow (lo / hz, 8.0f)); if (hi < 19500.0f) db -= 10.0f * std::log10 (1.0f + std::pow (hz / hi, 8.0f)); return db;
    }
    std::unique_ptr<juce::Component> createExtra (FxProcessor& p) override { return std::make_unique<Panel> (p); }
private:
    class Panel : public juce::Component, private juce::Timer
    {
    public:
        explicit Panel (FxProcessor& p) : proc (p) { startTimerHz (20); setInterceptsMouseClicks (false, false); }
        void paint (juce::Graphics& g) override
        {
            const auto a = getLocalBounds().withTrimmedRight (4).toFloat(); g.setColour (colours::soft); g.fillRoundedRectangle (a, 12.0f); const auto v = valuesOf_ (proc); static const char* names[] = { "Boom", "Warmth", "Mud", "Boxy", "Clear", "Bite", "Hiss", "Air" }; g.setFont (font (12.0f, true)); auto xOf = [&] (float hz) { return a.getX() + a.getWidth() * std::log (hz / 25.0f) / std::log (20000.0f / 25.0f); };
            for (int k = 0; k < kBells; ++k) { const float x = xOf (hzOf (k)); g.setColour (colours::ink.withAlpha (0.12f)); g.fillRect (x, a.getY() + 4, 1.5f, a.getHeight() - 24); g.setColour (colours::ink); g.drawText (names[k], (int) x - 35, (int) a.getBottom() - 19, 70, 16, juce::Justification::centred); }
            juce::Path line; for (int i = 0; i <= 200; ++i) { const float hz = 25.0f * std::pow (800.0f, (float) i / 200.0f), y = a.getCentreY() - 8.0f - juce::jlimit (-16.0f, 14.0f, curve (v, hz)) * a.getHeight() / 36.0f, x = a.getX() + a.getWidth() * (float) i / 200.0f; if (i == 0) line.startNewSubPath (x, y); else line.lineTo (x, y); }
            g.saveState(); g.reduceClipRegion (a.reduced (2.0f).toNearestInt()); g.setColour (colours::pink); g.strokePath (line, juce::PathStrokeType (4.0f)); g.restoreState(); g.setColour (colours::ink); g.drawRoundedRectangle (a.reduced (1.0f), 12.0f, 2.5f);
        }
    private:
        static std::vector<float> valuesOf_ (FxProcessor& p) { std::vector<float> v; for (auto& q : p.info.params) v.push_back (p.apvts.getRawParameterValue (q.id)->load()); return v; }
        void timerCallback() override { repaint(); }
        FxProcessor& proc;
    };
    Filter bell[2][kBells], cut[2][4], only[2][2];
};
} // namespace msg::fx
