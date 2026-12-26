#pragma once
#include "fx/Rack.h"

namespace msg::fx
{
// The low, the middle and the top each get their own effect.
class SplitPersonality : public Engine
{
public:
    enum { all, lowFx, lowAmount, lowLevel, lowCut, midFx, midAmount, midLevel, topCut, topFx, topAmount, topLevel };

    static const Info& info()
    {
        static const Info i {
            "Split Personality", "Cuts your sound into low, middle and top. Each part gets its own effect, so the bass can stay clean while the top goes wild.",
            {
                { "all", "Personality", "Turns all three effects up or down together.", 0, 100, 100, "%" },
                choice ("lowfx", "Low effect", "What happens to the bass.", AnyEffect::names(), 3),
                { "lowamount", "Low amount", "How much of it.", 0, 100, 35, "%" },
                { "lowlevel", "Low volume", "How loud the bass is.", -60, 12, 0, "dB" },
                { "lowcut", "Low ends at", "Where the low stops and the middle starts.", 60, 600, 180, "Hz" },
                choice ("midfx", "Middle effect", "What happens to the voice area.", AnyEffect::names(), 5),
                { "midamount", "Middle amount", "How much of it.", 0, 100, 50, "%" },
                { "midlevel", "Middle volume", "How loud the middle is.", -60, 12, 0, "dB" },
                { "topcut", "Top starts at", "Where the middle stops and the top starts.", 1000, 9000, 3000, "Hz" },
                choice ("topfx", "Top effect", "What happens to the shiny part.", AnyEffect::names(), 7),
                { "topamount", "Top amount", "How much of it.", 0, 100, 45, "%" },
                { "toplevel", "Top volume", "How loud the top is.", -60, 12, 0, "dB" },
            },
            {
                { "Three Moods", "Warm, wide and dreamy.", {} },
                { "Clean Bass Crazy Top", "The low end stays safe.", { { "lowfx", 0 }, { "midfx", 4 }, { "midamount", 55 }, { "topfx", 10 }, { "topamount", 80 } } },
                { "Glitter Top", "Echo only on the shine.", { { "lowfx", 0 }, { "midfx", 0 }, { "topfx", 6 }, { "topamount", 75 }, { "toplevel", 3 } } },
                { "Dirty Middle", "Makes 808s and vocals loud on phones.", { { "lowfx", 0 }, { "midfx", 3 }, { "midamount", 70 }, { "topfx", 0 }, { "output", -3 } } },
                { "Rave Shaker", "The top dances.", { { "lowfx", 0 }, { "midfx", 8 }, { "midamount", 40 }, { "topfx", 8 }, { "topamount", 100 } } },
                { "Robot Lungs", "A robot in the middle.", { { "lowfx", 0 }, { "midfx", 9 }, { "midamount", 45 }, { "topfx", 4 }, { "topamount", 60 } } },
                { "Only The Middle", "Like a phone.", { { "lowfx", 0 }, { "lowlevel", -60 }, { "midfx", 3 }, { "midamount", 40 }, { "topfx", 0 }, { "toplevel", -60 }, { "lowcut", 350 }, { "output", -2 } } },
            }, { "Controls" }, false, 0 };
        return i;
    }
    void prepare (double rate) override { for (auto& c : cut) for (auto& s : c) s.reset(); for (auto& f : fx) f.prepare (rate); for (auto& g : gain) g = -1; }
    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        const float f1 = v[lowCut], f2 = std::min ((float) sr * 0.45f, v[topCut]); for (auto& c : cut) { c[0].set (sr, f1); c[1].set (sr, f2); c[2].set (sr, f2); } float b[3][2][kChunk]; float* io[2] = { l, r };
        // The low part goes through the second cut too, so the three parts fit together again without holes.
        for (int c = 0; c < 2; ++c) for (int i = 0; i < n; ++i) { float low, rest, a, z; cut[c][0].process (io[c][i], low, rest); cut[c][1].process (rest, b[1][c][i], b[2][c][i]); cut[c][2].process (low, a, z); b[0][c][i] = a + z; }
        const float m = v[all] / 100.0f; static const int kinds[] = { lowFx, midFx, topFx }, amounts[] = { lowAmount, midAmount, topAmount }, levels[] = { lowLevel, midLevel, topLevel }; std::fill (l, l + n, 0.0f); std::fill (r, r + n, 0.0f);
        for (int q = 0; q < 3; ++q) { fx[q].process (b[q][0], b[q][1], n, (int) v[kinds[q]], m * v[amounts[q]] / 100.0f, t); const float want = v[levels[q]] <= -59.5f ? 0.0f : dbToGain (v[levels[q]]); if (gain[q] < 0) gain[q] = want; float e = 0; for (int i = 0; i < n; ++i) { gain[q] += (want - gain[q]) * 0.005f; const float x = b[q][0][i] * gain[q], y = b[q][1][i] * gain[q]; l[i] += x; r[i] += y; e = std::max (e, std::max (std::abs (x), std::abs (y))); } show[q].store (std::max (e, show[q].load (std::memory_order_relaxed) * 0.998f), std::memory_order_relaxed); }
        for (int i = 0; i < n; ++i) { l[i] = softCeiling (l[i]); r[i] = softCeiling (r[i]); }
    }
    // Three faces, one for each part. Each opens its mouth when its part is loud.
    bool draw (juce::Graphics& g, juce::Rectangle<float> r) override
    {
        const float w = r.getWidth() / 3.0f; const juce::Colour cs[] = { colours::teal, colours::pink, colours::paper };
        for (int k = 0; k < 3; ++k) { const float m = clamp01 (std::sqrt (show[k].load()) * 1.2f), s = std::min (w - 8.0f, r.getHeight() * 0.7f); const auto f = juce::Rectangle<float> (s, s).withCentre ({ r.getX() + w * ((float) k + 0.5f), r.getCentreY() - 6.0f }); g.setColour (cs[k]); g.fillEllipse (f); g.setColour (colours::ink); g.drawEllipse (f, 2.5f); for (float e : { 0.33f, 0.67f }) g.fillEllipse (juce::Rectangle<float> (s * 0.1f, s * 0.14f).withCentre ({ f.getX() + s * e, f.getY() + s * 0.36f })); const float h = 3.0f + s * 0.3f * m; g.fillRoundedRectangle (juce::Rectangle<float> (s * 0.42f, h).withCentre ({ f.getCentreX(), f.getY() + s * 0.68f }), std::min (h * 0.5f, 9.0f)); g.setFont (font (12, true)); g.drawText (k == 0 ? "Low" : k == 1 ? "Middle" : "Top", juce::Rectangle<float> (w, 16).withCentre ({ f.getCentreX(), f.getBottom() + 11.0f }), juce::Justification::centred); }
        return true;
    }
private:
    Split cut[2][3]; AnyEffect fx[3]; float gain[3] { -1, -1, -1 }; std::atomic<float> show[3] {};
};
} // namespace msg::fx
