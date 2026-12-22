#pragma once
#include "fx/Tools.h"
#include "msg/Theme.h"

namespace msg::fx
{
// A filter that moves in time with the song: wobble bass, talking synths and slow sweeps.
class Wobble : public Engine
{
public:
    enum { amount, rate, shape, cutoff, bite, talk, dirt, spin, follow };

    static const Info& info()
    {
        static const Info i {
            "Wobble", "A filter that dances to the beat. For wobble bass, talking synths and slow sweeps.",
            {
                { "amount", "Wobble", "How far the filter moves.", 0, 100, 70, "%" },
                choice ("rate", "Speed", "How fast it moves, in time with your song.", beatNames(), 4),
                choice ("shape", "Shape", "The way it moves.", { "Smooth", "Falling", "Rising", "On and off", "Random steps" }, 0),
                { "cutoff", "Cutoff", "Where the filter sits. Low is dark, high is bright.", 60, 8000, 500, "Hz" },
                { "bite", "Bite", "A sharp peak at the filter point. High almost whistles.", 0, 100, 45 },
                { "talk", "Talk", "Makes it say words like yoi and wow.", 0, 100, 0 },
                { "dirt", "Dirt", "Distortion after the filter.", 0, 100, 25 },
                { "spin", "Spin", "Left and right move at different times.", 0, 100, 0 },
                { "follow", "Hit", "Playing louder opens the filter.", 0, 100, 0 },
            },
            {
                { "Classic Wobble", "Steady 1/8 wobble.", {} },
                { "Talking Bass", "Says yoi yoi yoi.", { { "talk", 85 }, { "dirt", 50 }, { "bite", 60 }, { "rate", 2 } } },
                { "Trance Sweep", "A slow rise over a bar.", { { "rate", 0 }, { "shape", 2 }, { "cutoff", 900 }, { "dirt", 5 }, { "amount", 85 } } },
                { "Chopper", "On and off in 1/16.", { { "rate", 6 }, { "shape", 3 }, { "bite", 30 }, { "amount", 90 } } },
                { "Robot Thinking", "Random steps, like a computer.", { { "rate", 6 }, { "shape", 4 }, { "bite", 75 }, { "cutoff", 1200 } } },
                { "Dizzy Pluck", "Falls after every beat, wide.", { { "rate", 2 }, { "shape", 1 }, { "spin", 60 }, { "cutoff", 700 } } },
            } };
        return i;
    }

    void prepare (double) override
    {
        for (auto& c : ch) c = {};
        os.prepare(); env.setup (sr, 3.0f, 150.0f); env.reset();
    }
    int latency() const override { return os.latency(); }

    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        const double len = kBeatLengths[(int) v[rate]];
        const float q = 0.7f + std::pow (v[bite] / 100.0f, 2.0f) * 9.0f, talkAmt = v[talk] / 100.0f;
        float level = 0.0f;
        for (int i = 0; i < n; ++i) level = env.process (std::max (std::abs (l[i]), std::abs (r[i])));
        float* io[2] = { l, r };
        for (int c = 0; c < 2; ++c)
        {
            auto& s = ch[c];
            const double pos = t.ppq / len + (c == 1 ? 0.5 * v[spin] / 100.0 : 0.0);
            const float p = (float) wrap1 (pos);
            float m = 0.0f;
            switch ((int) v[shape])
            {
                case 0: m = -std::cos (kTau * p); break;
                case 1: m = 1.0f - 2.0f * p; break;
                case 2: m = 2.0f * p - 1.0f; break;
                case 3: m = p < 0.5f ? 1.0f : -1.0f; break;
                default: { Noise z; z.seed = (juce::uint32) (juce::int64) std::floor (pos) * 2654435761u + 77u; z.next(); m = z.next(); break; }
            }
            s.move += (m - s.move) * 0.25f;   // rounds off the jumps
            const float open = s.move * v[amount] / 100.0f + v[follow] / 100.0f * juce::jlimit (0.0f, 1.2f, level * 3.0f);
            s.lp.set (sr, v[cutoff] * std::exp2 (open * 2.6f), q);
            // Two vowel peaks that slide from "oo" to "ah" to "ee".
            const float vowel = juce::jlimit (0.0f, 1.0f, 0.5f + 0.5f * s.move);
            const float f1 = vowel < 0.5f ? lerp (320, 760, vowel * 2.0f) : lerp (760, 300, vowel * 2.0f - 1.0f);
            const float f2 = vowel < 0.5f ? lerp (800, 1250, vowel * 2.0f) : lerp (1250, 2500, vowel * 2.0f - 1.0f);
            s.v1.set (sr, f1, 7.0f); s.v2.set (sr, f2, 9.0f);
            for (int i = 0; i < n; ++i)
            {
                const float x = io[c][i];
                const float y = s.lp.lowpass (x) / (1.0f + 0.12f * q);
                const float w = s.v1.bandpass (x) * 1.8f + s.v2.bandpass (x) * 1.5f + 0.2f * y;
                io[c][i] = lerp (y, w, talkAmt);
            }
            shown[(size_t) c].store (open, std::memory_order_relaxed);
        }
        const float drive = 1.0f + std::pow (v[dirt] / 100.0f, 1.5f) * 24.0f, trim = 1.0f / std::pow (drive, 0.55f);
        os.process (l, r, n, [=] (float x, int) { return drive > 1.001f ? std::tanh (x * drive) * trim : x; });
    }

    bool draw (juce::Graphics& g, juce::Rectangle<float> r) override
    {
        g.setColour (colours::ink);
        g.setFont (font (14.0f, true));
        g.drawText ("Filter: left and right ear", r.removeFromTop (20.0f), juce::Justification::left);
        for (int c = 0; c < 2; ++c)
        {
            auto b = r.removeFromTop (r.getHeight() / (float) (2 - c)).reduced (0.0f, 8.0f);
            g.setColour (colours::paper);
            g.fillRoundedRectangle (b, 12.0f);
            g.setColour (c == 0 ? colours::pink : colours::teal);
            const float x = juce::jlimit (0.04f, 1.0f, 0.5f + 0.45f * shown[(size_t) c].load());
            g.fillRoundedRectangle (b.withWidth (b.getWidth() * x), 12.0f);
            g.setColour (colours::ink);
            g.drawRoundedRectangle (b, 12.0f, 2.0f);
        }
        return true;
    }

private:
    struct Channel { Filter lp, v1, v2; float move = 0.0f; };
    Channel ch[2];
    Oversampled os;
    Envelope env;
    std::array<std::atomic<float>, 2> shown {};
};
} // namespace msg::fx
