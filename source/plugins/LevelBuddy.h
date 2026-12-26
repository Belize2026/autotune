#pragma once
#include "fx/Parts.h"
#include "msg/Theme.h"

namespace msg::fx
{
// Rides the volume for you, like a hand on a fader.
class LevelBuddy : public Engine
{
public:
    enum { amount, target, speed, upMost, downMost, floorDb, words };

    static const Info& info()
    {
        static const Info i {
            "Level Buddy", "Moves the volume for you, so every word is just as loud. It sounds more natural than heavy compression.",
            {
                { "amount", "Even out", "How much it helps. 0 does nothing.", 0, 100, 80, "%" },
                { "target", "Goal", "The loudness it aims for.", -36, -6, -18, "dB" },
                { "speed", "Speed", "Slow follows whole lines. Fast fixes every word.", 0, 100, 55 },
                { "up", "Most up", "It will never turn you up more than this.", 0, 24, 10, "dB" },
                { "down", "Most down", "It will never turn you down more than this.", 0, 24, 12, "dB" },
                { "floor", "Ignore below", "Sounds quieter than this are left alone, so breaths and noise do not get louder.", -70, -20, -46, "dB" },
                { "peaks", "Catch peaks", "Also grabs sudden loud words.", 0, 100, 40 },
            },
            {
                { "Singing", "Smooth and natural.", {} },
                { "Rap", "Fast. Every word up front.", { { "speed", 85 }, { "amount", 95 }, { "peaks", 65 }, { "target", -16 }, { "output", -3 } } },
                { "Talking", "For videos and podcasts.", { { "speed", 45 }, { "amount", 95 }, { "up", 15 }, { "floor", -42 }, { "output", -2 } } },
                { "Bass Guitar", "Keeps every note even.", { { "speed", 60 }, { "target", -15 }, { "peaks", 20 }, { "output", -3.5f } } },
                { "Just A Little", "You will hardly notice it.", { { "amount", 45 }, { "speed", 35 }, { "peaks", 15 } } },
                { "Whisper Track", "Lifts very quiet singing a lot.", { { "up", 22 }, { "floor", -60 }, { "speed", 65 }, { "amount", 100 }, { "output", -2 } } },
            }, { "Controls" }, false, 0 };
        return i;
    }

    void prepare (double rate) override
    {
        for (auto& x : d) x.prepare ((int) (rate * 0.03));
        power = 0.0f; gain = 0.0f; held = 0; peak.setup (rate, 0.3f, 40.0f); peak.reset(); k1.reset(); shownIn = -60.0f; quick = 1.0f;
    }
    int latency() const override { return (int) (sr * 0.012); }

    void process (float* l, float* r, int n, const float* v, const Transport&) override
    {
        const float s = v[speed] / 100.0f, window = 1.0f - fallFor (sr, 0.25 * std::pow (0.08, s)), move = glideFor (sr, 500.0 * std::pow (0.05, s));
        const float a = v[amount] / 100.0f, catchAt = dbToGain (v[target] + 12.0f - 6.0f * v[words] / 100.0f), grab = v[words] / 100.0f * a;
        k1.set (sr, 160.0f);
        const int late = latency();
        for (int i = 0; i < n; ++i)
        {
            const float x = k1.highpass (0.5f * (l[i] + r[i]));
            power += (x * x - power) * window;
            const float now = 10.0f * std::log10 (power + 1.0e-10f);
            // Between words it waits where it is.
            if (now > v[floorDb]) { const float want = juce::jlimit (-v[downMost], v[upMost], v[target] - now); gain += (want - gain) * move; held = (int) (sr * 0.7); }
            else if (held > 0) --held;
            else gain += (std::min (0.0f, gain) - gain) * move * 0.3f;
            d[0].push (l[i]); d[1].push (r[i]);
            const float g = dbToGain (gain * a);
            const float top = peak.process (std::max (std::abs (l[i]), std::abs (r[i])) * g);
            const float q = top > catchAt ? lerp (1.0f, catchAt / top, grab) : 1.0f;
            quick += (q - quick) * (q < quick ? 0.02f : 0.0008f);
            l[i] = d[0].at (late) * g * quick; r[i] = d[1].at (late) * g * quick;
            shownIn = now;
        }
        const int p = place.load();
        if (++tick >= 40) { tick = 0; moves[(size_t) p] = gain * a + gainToDb (quick); place = (p + 1) % (int) moves.size(); }
    }

    bool draw (juce::Graphics& g, juce::Rectangle<float> r) override
    {
        const int now = place.load();
        const float g0 = moves[(size_t) ((now + (int) moves.size() - 1) % (int) moves.size())].load();
        g.setColour (colours::ink); g.setFont (font (14.0f, true));
        g.drawText ("Turning it " + juce::String (g0 >= 0.0f ? "up " : "down ") + juce::String (std::abs (g0), 1) + " dB", r.removeFromTop (20.0f), juce::Justification::left);
        juce::Path p; const int m = (int) moves.size();
        for (int i = 0; i < m; ++i)
        {
            const float y = r.getCentreY() - juce::jlimit (-1.0f, 1.0f, moves[(size_t) ((now + i) % m)].load() / 15.0f) * r.getHeight() * 0.48f, x = r.getX() + r.getWidth() * (float) i / (float) (m - 1);
            i == 0 ? p.startNewSubPath (x, y) : p.lineTo (x, y);
        }
        g.setColour (colours::ink.withAlpha (0.25f)); g.fillRect (r.getX(), r.getCentreY(), r.getWidth(), 1.5f);
        g.setColour (colours::pink); g.strokePath (p, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved));
        return true;
    }

private:
    Delay d[2]; Filter k1; Envelope peak;
    float power = 0.0f, gain = 0.0f, quick = 1.0f, shownIn = -60.0f;
    int held = 0, tick = 0;
    std::array<std::atomic<float>, 160> moves {};
    std::atomic<int> place { 0 };
};
} // namespace msg::fx
