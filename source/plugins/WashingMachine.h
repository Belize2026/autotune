#pragma once
#include "fx/Squash.h"

namespace msg::fx
{
// Your sound goes round and round, like in an old organ speaker. Or in a washing machine.
class WashingMachine : public Engine
{
public:
    enum { amount, cycle, slow, fast, load_, drum, water, soap, rattle };
    static const Info& info()
    {
        static const Info i {
            "Washing Machine", "Your sound goes round and round. Slow on a gentle wash, then faster and faster for the spin.",
            {
                { "amount", "Wash", "How deep it is in the machine.", 0, 100, 70, "%" },
                choice ("cycle", "Program", "Slow, fast, or swapping between them with your song.", { "Gentle wash", "Spin", "Swap every bar", "Swap every 2 bars", "Swap every 4 bars", "Stop" }, 0),
                { "slow", "Wash speed", "How fast the slow part turns.", 0.2f, 4, 0.8f, "Hz" },
                { "fast", "Spin speed", "How fast the spin turns.", 4, 30, 7, "Hz" },
                { "load", "Heavy load", "A full machine takes longer to speed up.", 0, 100, 45 },
                { "drum", "Size of the drum", "Bigger bends the note more.", 0, 100, 50 },
                { "water", "Water", "Muffled, as if you hear it through the door.", 0, 100, 15 },
                { "soap", "Soap", "Small bubbles.", 0, 100, 0 },
                { "rattle", "Rattle", "An old machine that needs repair.", 0, 100, 20 },
            },
            {
                { "Gentle Wash", "Slow and lovely.", {} },
                { "Spin Cycle", "Fast. Great on organs and synths.", { { "cycle", 1 } } },
                { "Quick Wash", "Slow, fast, slow, fast, in time.", { { "cycle", 2 }, { "load", 35 }, { "amount", 85 } } },
                { "Shoes In The Dryer", "Something is loose in there.", { { "cycle", 1 }, { "rattle", 90 }, { "drum", 85 }, { "fast", 5 }, { "water", 30 }, { "output", 3 } } },
                { "Bubbles", "Lots of soap.", { { "soap", 90 }, { "water", 45 }, { "amount", 90 } } },
                { "Laundrette At Night", "Heard through a wall.", { { "water", 85 }, { "soap", 20 }, { "drum", 70 }, { "output", 2.5f } } },
                { "Overloaded", "It takes ages to get going.", { { "cycle", 4 }, { "load", 100 }, { "fast", 16 }, { "amount", 100 } } },
            }, { "Controls" }, false, 0 };
        return i;
    }
    void prepare (double rate) override { for (int c = 0; c < 2; ++c) { d[c].prepare ((int) (rate * 0.03)); lo[c].prepare ((int) (rate * 0.03)); lp[c].reset(); split[c].reset(); bub[c].prepare ((int) (rate * 0.03)); } hz = -1; horn = 0.1; bass = 0.6; tick = 0; bubble = 0; pop = 0; noise = {}; rumble.reset(); }
    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        const int c0 = (int) v[cycle]; static const double bars[] = { 0, 0, 4, 8, 16 }; bool quick = c0 == 1; if (c0 >= 2 && c0 <= 4) quick = wrap1 (t.ppq / (2.0 * bars[c0])) >= 0.5; const double to = c0 == 5 ? 0.0 : (double) (quick ? v[fast] : v[slow]); if (hz < 0) hz = to;
        const float a = v[amount] / 100.0f, size = v[drum] / 100.0f, wet = v[water] / 100.0f, so = v[soap] / 100.0f, ra = v[rattle] / 100.0f; const double glide = glideFor (sr, 40.0 + 1900.0 * std::pow (v[load_] / 100.0, 1.6)); for (int c = 0; c < 2; ++c) { split[c].set (sr, 700.0f); rumble.set (sr, 10.0f); lp[c].set (sr, 17000.0f * std::exp2 (-5.2f * wet), 0.75f); }
        const float reach = (0.00012f + 0.00075f * size) * (float) sr, middle = 0.0016f * (float) sr;
        for (int i = 0; i < n; ++i)
        {
            hz += (to - hz) * glide; horn = wrap1 (horn + hz / sr); bass = wrap1 (bass + hz * 0.86 / sr); const float x = 0.5f * (l[i] + r[i]), s = 0.25f * (l[i] - r[i]); float low = 0, high = 0; split[0].process (rumble.highpass (tube (x * (1.0f + 2.0f * ra), ra) / (1.0f + 1.2f * ra)), low, high); d[0].push (high); lo[0].push (low); float o[2];
            // Two ears hear the same horn from two sides.
            for (int c = 0; c < 2; ++c) { const float p = kTau * ((float) horn + (c == 0 ? 0.0f : 0.5f - 0.12f)), q = kTau * ((float) bass + (c == 0 ? 0.0f : 0.5f)), near = 0.5f + 0.5f * std::cos (p); o[c] = d[0].read (middle + reach * (1.0f - near) * 2.0f) * (0.42f + 0.75f * near * near) * 1.25f + lo[0].read (middle + reach * 0.5f * std::cos (q)) * (0.82f + 0.24f * std::cos (q)); }
            if (so > 0.001f) { if (--tick <= 0) { tick = (int) (sr * (0.015 + 0.09 * noise.next01())); pop = 0.0004f + 0.009f * noise.next01() * noise.next01(); } bubble += (pop - bubble) * 0.004f; for (int c = 0; c < 2; ++c) { bub[c].push (o[c]); o[c] += so * 0.8f * bub[c].read (2.0f + bubble * (float) sr * (c == 0 ? 1.0f : 1.3f)); o[c] /= 1.0f + 0.35f * so; } }
            for (int c = 0; c < 2; ++c) o[c] = lp[c].lowpass (o[c]);
            l[i] = lerp (l[i], o[0] + s, a); r[i] = lerp (r[i], o[1] - s, a);
        }
        shownTurn = (float) horn; shownHz = (float) hz; shownWater = wet;
    }
    bool draw (juce::Graphics& g, juce::Rectangle<float> r) override
    {
        const float s = std::min (r.getHeight(), 136.0f); const auto b = juce::Rectangle<float> (s, s).withCentre (r.getCentre()).reduced (2.0f), in = b.reduced (s * 0.13f); g.setColour (colours::paper); g.fillEllipse (b); g.setColour (colours::ink); g.drawEllipse (b, 3.0f); g.setColour (colours::tealLt); g.fillEllipse (in);
        { juce::Graphics::ScopedSaveState save (g); juce::Path clip; clip.addEllipse (in); g.reduceClipRegion (clip); g.setColour (colours::teal); g.fillRect (in.withTrimmedTop (in.getHeight() * (0.72f - 0.4f * shownWater.load()))); const float turn = calm::on() ? 0.1f : shownTurn.load(); const juce::Colour socks[] = { colours::pink, colours::yellow, colours::paper }; for (int k = 0; k < 3; ++k) { const float p = kTau * (turn + (float) k / 3.0f); juce::Path q; q.addRoundedRectangle (-15.0f, -9.0f, 30.0f, 18.0f, 8.0f); q.applyTransform (juce::AffineTransform::rotation (p + 0.6f).translated (in.getCentreX() + in.getWidth() * 0.27f * std::sin (p), in.getCentreY() - in.getWidth() * 0.27f * std::cos (p))); g.setColour (socks[k]); g.fillPath (q); g.setColour (colours::ink); g.strokePath (q, juce::PathStrokeType (2.0f)); } }
        g.setColour (colours::ink); g.drawEllipse (in, 3.0f); g.setFont (font (13.0f, true)); g.drawText (juce::String (shownHz.load(), 1) + " turns", r, juce::Justification::topLeft); g.drawText ("a second", r.withTrimmedTop (15.0f), juce::Justification::topLeft); return true;
    }
private:
    Delay d[2], lo[2], bub[2]; Split split[2]; Filter lp[2], rumble; Noise noise; double hz = -1, horn = 0, bass = 0; float bubble = 0, pop = 0; int tick = 0; std::atomic<float> shownTurn { 0 }, shownHz { 0 }, shownWater { 0 };
};
} // namespace msg::fx
