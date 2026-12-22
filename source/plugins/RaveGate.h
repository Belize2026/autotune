#pragma once
#include "fx/Tools.h"
#include "msg/Theme.h"

namespace msg::fx
{
// Chops a held sound into a rhythm. The pattern can be drawn.
class RaveGate : public Engine
{
public:
    enum { amount, pattern, rate, length, smooth, swing, sides, bite };
    static constexpr int kSteps = 16, kOwn = 8;

    static const Info& info()
    {
        static const Info i {
            "Rave Gate", "Chops long sounds into a rave rhythm, in time with your song. Put it on pads, chords or a held vocal.",
            {
                { "amount", "Chop", "How silent the gaps are. 100% is a full cut.", 0, 100, 100, "%" },
                choice ("pattern", "Pattern", "Pick a rhythm, or click the boxes above to draw your own.",
                        { "Every step", "Off beat", "Classic trance", "Gallop", "Hyper", "Donk", "Broken", "Build up", "My own" }, 2),
                choice ("rate", "Speed", "How long each box lasts.", { "1/8", "1/16", "1/16 triplet", "1/32" }, 1),
                { "length", "Length", "How much of each box you hear. Low is short and tight.", 5, 100, 60, "%" },
                { "smooth", "Smooth", "Softens the edges. Low can click on purpose, high is gentle.", 0, 100, 20 },
                { "swing", "Swing", "Pushes every second box late, for a bouncy feel.", 0, 100, 0 },
                { "sides", "Side to side", "Each box moves to the other ear.", 0, 100, 0 },
                { "bite", "Bite", "Makes the start of each box brighter and louder.", 0, 100, 25 },
            },
            {
                { "Classic Trance", "The rhythm everyone knows.", {} },
                { "Off Beat Stabs", "Fits between the kicks.", { { "pattern", 1 }, { "length", 80 }, { "bite", 50 } } },
                { "Hyper Chop", "Fast and frantic.", { { "pattern", 4 }, { "rate", 3 }, { "length", 55 } } },
                { "Donk Bounce", "Bouncy, with swing.", { { "pattern", 5 }, { "swing", 45 }, { "length", 50 }, { "bite", 60 } } },
                { "Ping Pong Gallop", "Runs from ear to ear.", { { "pattern", 3 }, { "sides", 85 }, { "length", 50 } } },
                { "Gentle Pulse", "Soft and dreamy.", { { "pattern", 0 }, { "rate", 0 }, { "smooth", 85 }, { "amount", 70 }, { "length", 75 }, { "bite", 0 } } },
            }, { "Controls" }, false, true, 96 };
        return i;
    }

    static float builtIn (int p, int s)
    {
        static const char* rows[] = { "9999999999999999", "0099009900990099", "9099099090990990", "9099909990999099",
                                      "9959995999599959", "0090009900900099", "9009900909009090", "9000900090909999" };
        return (float) (rows[p][s] - '0') / 9.0f;
    }
    float step (int p, int s) const { return p >= kOwn ? own[(size_t) s].load (std::memory_order_relaxed) : builtIn (p, s); }

    void prepare (double) override { gain = 0.0f; age = 0.0f; last = -1; for (auto& f : top) f.reset(); }

    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        static const double beats[] = { 0.5, 0.25, 1.0 / 6.0, 0.125 };
        const double stepBeats = beats[(int) v[rate]];
        const float glide = 1.0f - std::exp (-1.0f / (float) (sr * (0.0006 + 0.03 * std::pow (v[smooth] / 100.0f, 2.0f))));
        for (auto& f : top) f.set (sr, 2500.0f);
        for (int i = 0; i < n; ++i)
        {
            const double pos = (t.ppq + t.beatsPerSample * i) / (stepBeats * 2.0);
            const double pair = std::floor (pos), in = pos - pair, mid = 0.5 + 0.17 * v[swing] / 100.0;
            const bool second = in >= mid;
            const float phase = (float) (second ? (in - mid) / (1.0 - mid) : in / mid);
            const int s = (int) (((juce::int64) pair * 2 + (second ? 1 : 0)) & (kSteps - 1));
            if (s != last) { last = s; age = 0.0f; playing.store (s, std::memory_order_relaxed); }
            else age += 1.0f / (float) sr;
            const float level = step ((int) v[pattern], s);
            const bool open = level > 0.01f && phase * 100.0f < v[length] + (v[length] > 99.0f ? 1.0f : 0.0f);
            gain += ((open ? level : 0.0f) - gain) * glide;
            const float g = lerp (1.0f, gain, v[amount] / 100.0f);
            const float hit = open ? std::exp (-age * 45.0f) * v[bite] / 100.0f * v[amount] / 100.0f : 0.0f;
            const float side = v[sides] / 100.0f * ((s & 1) == 0 ? 1.0f : -1.0f);
            pan += (side - pan) * glide;
            l[i] = (l[i] + top[0].highpass (l[i]) * hit * 2.0f) * g * std::min (1.0f, 1.0f + pan);
            r[i] = (r[i] + top[1].highpass (r[i]) * hit * 2.0f) * g * std::min (1.0f, 1.0f - pan);
        }
    }

    void save (juce::ValueTree& t) override
    {
        juce::StringArray a;
        for (auto& o : own) a.add (juce::String (o.load(), 2));
        t.setProperty ("steps", a.joinIntoString (" "), nullptr);
    }
    void load (const juce::ValueTree& t) override
    {
        const auto a = juce::StringArray::fromTokens (t["steps"].toString(), " ", {});
        if (a.size() == kSteps) for (int i = 0; i < kSteps; ++i) own[(size_t) i] = juce::jlimit (0.0f, 1.0f, a[i].getFloatValue());
    }

    std::unique_ptr<juce::Component> createExtra (FxProcessor& p) override { return std::make_unique<Grid> (*this, p); }

    std::array<std::atomic<float>, kSteps> own {};
    std::atomic<int> playing { -1 };

private:
    class Grid : public juce::Component, private juce::Timer
    {
    public:
        Grid (RaveGate& e, FxProcessor& p) : engine (e), proc (p) { startTimerHz (30); setRepaintsOnMouseActivity (false); }
        void paint (juce::Graphics& g) override
        {
            const int p = current(), now = engine.playing.load();
            for (int s = 0; s < kSteps; ++s)
            {
                auto b = box (s);
                const float level = engine.step (p, s);
                g.setColour (s % 4 == 0 ? colours::soft.darker (0.06f) : colours::soft);
                g.fillRoundedRectangle (b, 8.0f);
                if (level > 0.01f)
                {
                    g.setColour (s == now ? colours::teal : colours::pink);
                    g.fillRoundedRectangle (b.withTrimmedTop (b.getHeight() * (1.0f - level)), 8.0f);
                }
                g.setColour (colours::ink);
                g.drawRoundedRectangle (b, 8.0f, s == now ? 4.0f : 2.0f);
            }
        }
        void mouseDown (const juce::MouseEvent& e) override
        {
            const int s = at (e);
            // Drawing on a built in pattern starts your own from it.
            const int p = current();
            if (p < kOwn)
            {
                for (int i = 0; i < kSteps; ++i) engine.own[(size_t) i] = builtIn (p, i);
                auto* q = proc.apvts.getParameter ("pattern");
                q->setValueNotifyingHost (q->convertTo0to1 ((float) kOwn));
            }
            paintOn = engine.own[(size_t) s].load() < 0.01f;
            mouseDrag (e);
        }
        void mouseDrag (const juce::MouseEvent& e) override { engine.own[(size_t) at (e)] = paintOn ? 1.0f : 0.0f; repaint(); }
    private:
        int current() const { return juce::roundToInt (proc.apvts.getRawParameterValue ("pattern")->load()); }
        int at (const juce::MouseEvent& e) const { return juce::jlimit (0, kSteps - 1, e.x * kSteps / std::max (1, getWidth())); }
        juce::Rectangle<float> box (int s) const
        {
            const float w = (float) (getWidth() - 4) / (float) kSteps;
            return juce::Rectangle<float> ((float) s * w, 0.0f, w, (float) getHeight()).reduced (3.0f, 3.0f);
        }
        void timerCallback() override { repaint(); }
        RaveGate& engine;
        FxProcessor& proc;
        bool paintOn = true;
    };

    Filter top[2];
    float gain = 0.0f, age = 0.0f, pan = 0.0f;
    int last = -1;
};
} // namespace msg::fx
