#pragma once
#include "fx/Stretch.h"

namespace msg::fx
{
// Time drags, then rushes. It always lands exactly on the beat.
class TimeBlindness : public Engine
{
public:
    enum { amount, length, shape, note, beat };
    static const Info& info()
    {
        static const Info i {
            "Time Blindness", "Five minutes feels like an hour, then an hour feels like five minutes. Time drags and rushes, but it always lands on the beat.",
            {
                { "amount", "How lost in time", "How far it falls behind before it catches up.", 0, 100, 60, "%" },
                choice ("length", "It lands every", "How long before it is on time again.", { "1 beat", "2 beats", "1 bar", "2 bars", "4 bars" }, 2),
                choice ("shape", "How time feels", "The way it gets lost.", { "Drags, then rushes", "Stops, then rushes", "Two waves", "Different every time" }, 0),
                choice ("note", "The notes", "Keep the notes in tune, or let them bend like a tape.", { "Stay in tune", "Bend like a tape" }, 0),
                { "beat", "The kick is on time", "Low sounds stay on the beat.", 0, 100, 0 },
            },
            {
                { "Is It Late Already", "Slow, then a rush into every bar.", {} },
                { "One More Minute", "Stops, then runs.", { { "shape", 1 }, { "amount", 80 } } },
                { "Deadline", "Falls behind for four bars. Great before a drop.", { { "length", 4 }, { "amount", 85 }, { "note", 1 } } },
                { "Tipsy Drums", "A small limp on every beat.", { { "length", 0 }, { "amount", 40 }, { "note", 1 } } },
                { "No Idea What Day It Is", "Different every time.", { { "shape", 3 }, { "length", 1 }, { "amount", 85 } } },
                { "Steady Feet", "The kick is on time. The rest is not.", { { "beat", 100 }, { "shape", 2 } } },
            } };
        return i;
    }
    void prepare (double rate) override { for (auto& d : mem) d.prepare ((int) (rate * 17.0)); voice.prepare (rate); lag = 0; for (int c = 0; c < 2; ++c) { low[c].reset(); low[c].set (rate, 130.0f); } on = 0; }
    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        static const double lens[] = { 1, 2, 4, 8, 16 }; const double beats = lens[(size_t) v[length]], span = std::min (sr * 16.5 / 0.75, beats / t.beatsPerSample); const float a = v[amount] / 100.0f, keep = v[beat] / 100.0f; const bool tape = v[note] > 0.5f; const float go = glideFor (sr, 1.5);
        for (int i = 0; i < n; ++i)
        {
            const float x[2] = { l[i], r[i] }; float lo[2], hi[2]; for (int c = 0; c < 2; ++c) { low[c].process (x[c], lo[c], hi[c]); mem[c].push (keep > 0.002f ? lerp (x[c], hi[c], keep) : x[c]); }
            const double b = (t.ppq + t.beatsPerSample * i) / beats; const auto k = floorTo (b); const double want = span * behind (juce::jlimit (0.0, 1.0, b - (double) k), a, (int) v[shape], (juce::uint32) (k & 0xffffff)); lag += (want - lag) * go; if (std::abs (lag) < 1.0e-3) lag = 0;
            float y[2]; if (tape) for (int c = 0; c < 2; ++c) y[c] = lag < 1.0 ? lerp (mem[c].at (0), mem[c].at (1), (float) lag) : mem[c].read ((float) lag); else { voice.read (mem[0], mem[1], std::max (0.0, lag), 1.0f, y[0], y[1]); on += ((a < 0.003f ? 0.0f : 1.0f) - on) * go; if (on < 1.0e-4f) on = 0; if (on < 1.0f) for (int c = 0; c < 2; ++c) y[c] = lerp (mem[c].at (0), y[c], on); }
            l[i] = softCeiling (y[0] + keep * lo[0]); r[i] = softCeiling (y[1] + keep * lo[1]);
        }
        shown.store ((float) (lag * t.beatsPerSample), std::memory_order_relaxed);
    }
    // How far behind we are at x, from 0 to 1, as a part of the whole length. It is always 0 at the start and at the end.
    static double behind (double x, float a, int kind, juce::uint32 k)
    {
        if (kind == 3) { const float q = dice (k, 12); if (q < 0.2f) return 0; kind = q < 0.5f ? 0 : q < 0.75f ? 1 : 2; a *= 0.5f + 0.5f * dice (k, 13); } if (kind == 2) return 0.5 * behind (wrap1 (x * 2.0), a, 0, 0);
        if (kind == 1) { const double h = 0.6 * a; return x < h ? x : (h / (1.0 - h)) * (1.0 - x); } return x - std::pow (x, 1.0 + 1.6 * a);
    }
    bool draw (juce::Graphics& g, juce::Rectangle<float> r) override
    {
        const float late = shown.load(); g.setColour (colours::ink); g.setFont (font (14, true)); g.drawText (late < 0.03f ? "Right on time" : juce::String (late, 1) + " beats late", r.removeFromTop (22), juce::Justification::left); const float s = std::min (r.getHeight() - 4, 100.0f); const auto c = juce::Rectangle<float> (s, s).withCentre (r.getCentre()); g.setColour (colours::paper); g.fillEllipse (c); g.setColour (colours::ink); g.drawEllipse (c, 3);
        auto hand = [&] (float turn, float len, float w, juce::Colour q) { const auto m = c.getCentre(); g.setColour (q); g.drawLine ({ m, m + juce::Point<float> (std::sin (kTau * turn), -std::cos (kTau * turn)) * (s * len) }, w); }; for (int k = 0; k < 12; ++k) { const float q = (float) k / 12.0f; const auto m = c.getCentre(); const juce::Point<float> d (std::sin (kTau * q), -std::cos (kTau * q)); g.setColour (colours::ink); g.drawLine ({ m + d * (s * 0.42f), m + d * (s * 0.47f) }, 2); } hand (0, 0.36f, 4, colours::teal); hand (-late / 4.0f, 0.36f, 4, colours::pink); return true;
    }
private:
    Delay mem[2]; Stretcher voice; Split low[2]; double lag = 0; float on = 0; std::atomic<float> shown { 0.0f };
};
} // namespace msg::fx
