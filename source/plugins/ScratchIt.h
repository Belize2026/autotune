#pragma once
#include "fx/Parts.h"
#include "msg/Theme.h"

namespace msg::fx
{
// A DJ's hand on your sound.
class ScratchIt : public Engine
{
public:
    enum { amount, move, when, length, reach, chop, vinyl, hand };

    static const Info& info()
    {
        static const Info i {
            "Scratch It", "Scratches your sound like a DJ with a record. Pick a move and when it happens, or grab the record with your mouse.",
            {
                { "amount", "Scratch", "How much scratching you hear.", 0, 100, 100, "%" },
                choice ("move", "Move", "What the DJ's hand does.", { "Baby", "Chirp", "Transformer", "Tear", "Drag back", "Fast hands", "Spin back" }, 0),
                choice ("when", "When", "How often it scratches.", { "End of every bar", "End of 2 bars", "End of 4 bars", "All the time", "Only my mouse" }, 0),
                choice ("length", "Length", "How long the scratch is.", { "1/2 beat", "1 beat", "2 beats", "1 bar" }, 1),
                { "reach", "Arm", "How far the record moves. Far is higher and wilder.", 5, 100, 45 },
                { "chop", "Crossfader", "Cuts the sound in and out while scratching.", 0, 100, 30 },
                { "vinyl", "Old record", "Adds dust and a thinner sound while it scratches.", 0, 100, 20 },
                { "hand", "Hand", "Moves the record by hand. Good to automate.", -100, 100, 0 },
            },
            {
                { "Bar Ender", "A quick scratch before each bar.", {} },
                { "Old School", "Long and slow, with dust.", { { "move", 3 }, { "length", 2 }, { "vinyl", 65 }, { "reach", 60 } } },
                { "Robot DJ", "Choppy transformer cuts.", { { "move", 2 }, { "length", 2 }, { "chop", 100 }, { "reach", 35 } } },
                { "Stop The Party", "Spins backwards before the drop.", { { "move", 6 }, { "when", 2 }, { "length", 3 }, { "chop", 0 }, { "reach", 80 } } },
                { "Non Stop", "Never lets go.", { { "when", 3 }, { "move", 5 }, { "reach", 40 }, { "chop", 55 } } },
                { "My Hand", "Grab the yellow record with your mouse.", { { "when", 4 } } },
            }, { "Controls" }, false, 0, 210, 0 };
        return i;
    }

    void prepare (double rate) override { for (int c = 0; c < 2; ++c) { past[c].prepare ((int) (rate * 4.0)); thin[c].reset(); top[c].reset(); } in = lagged = stuck = 0.0f; fader = 1.0f; noise = {}; pop = 0.0f; was = 0.0f; speedNow = 0.0f; }

    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        static const double lens[] = { 0.5, 1.0, 2.0, 4.0 }, every[] = { 4, 8, 16, 4, 4 }; const double len = lens[(int) v[length]], cycle = every[(int) v[when]]; const int mode = (int) v[when], kind = (int) v[move]; const float far = v[reach] / 100.0f, arm = far * 0.2f * (float) sr;
        for (int c = 0; c < 2; ++c) { thin[c].set (sr, 20.0f + 330.0f * v[vinyl] / 100.0f); top[c].set (sr, 16000.0f - 9000.0f * v[vinyl] / 100.0f); }
        const float mouse = grab.load (std::memory_order_relaxed), byHand = std::abs (v[hand]) > 0.3f ? v[hand] / 100.0f : 0.0f; const bool held = std::abs (mouse) > 0.0f || holding.load() || std::abs (byHand) > 0.0f;
        for (int i = 0; i < n; ++i)
        {
            past[0].push (l[i]); past[1].push (r[i]); const double beat = t.ppq + t.beatsPerSample * i, inCycle = beat - std::floor (beat / cycle) * cycle, start = mode == 3 ? 0.0 : cycle - len; const bool on = held || (mode != 4 && inCycle >= start);
            const double p = mode == 3 ? wrap1 (beat / len) : (inCycle - start) / len; const float x = clamp01 ((float) p); float offset = 0.0f, open = 1.0f;
            if (held) offset = (mouse + byHand) * arm * 1.6f;
            else if (on)
            {
                const auto wave = [] (float q) { return 0.5f - 0.5f * std::cos (kTau * q); }; const float reps = (float) std::max (1.0, len * 2.0), q = wrapF (x * reps);
                switch (kind)
                {
                    case 0: offset = wave (q); open = q > 0.96f ? 0.0f : 1.0f; break;                                            // forward and back
                    case 1: offset = wave (q); open = std::abs (q - 0.5f) < 0.09f || q < 0.04f || q > 0.96f ? 0.0f : 1.0f; break;  // closes at each turn
                    case 2: offset = wave (x); open = wrapF (x * (float) len * 8.0f) < 0.55f ? 1.0f : 0.0f; break;                 // slow hand, fast fader
                    case 3: { const float s = wrapF (q * 3.0f); offset = q < 0.4f ? q / 0.4f : 1.0f - (std::floor (q * 3.0f) - 1.0f + std::min (1.0f, s * 1.6f)) * 0.5f; offset = clamp01 (offset); break; }
                    case 4: offset = x * x * 1.6f; break;
                    case 5: { const float f = wrapF (x * reps * 2.0f); offset = wave (f) * (0.6f + 0.4f * wave (x * 3.0f)); open = wrapF (x * reps * 6.0f) < 0.7f ? 1.0f : 0.25f; break; }
                    default: offset = 6.0f * x * x * (float) len * 0.5f; open = 1.0f; break;
                }
                offset *= arm;
            }
            const float want = on ? offset : 0.0f; lagged += (want - lagged) * (held ? 0.0035f : 0.012f); in += ((on ? 1.0f : 0.0f) - in) * 0.004f; const float cutTo = on && ! held ? lerp (1.0f, open, v[chop] / 100.0f) : 1.0f; fader += (cutTo - fader) * 0.012f;
            // While the hand is on the record, the sound stays at one place and only the hand moves it.
            const auto round = (juce::int64) std::floor (beat / len);
            if (mode == 3 && ! held && round != turnNo) stuck = 0.0f;
            turnNo = round; stuck = on ? stuck + 1.0f : 0.0f; const float seam = mode == 3 && ! held ? clamp01 (std::min (x, 1.0f - x) * 40.0f) : 1.0f, limit = (float) past[0].size * 0.9f, d = std::min (limit, stuck + 2.0f + arm * 1.7f - (kind == 6 || kind == 4 ? -lagged : lagged) - (kind == 6 || kind == 4 ? arm * 1.7f : 0.0f));
            const float move_ = std::abs (d - was - 1.0f); was = d; speedNow += (std::min (4.0f, move_) - speedNow) * 0.004f; const float dust = v[vinyl] / 100.0f * 0.02f * (0.3f + speedNow); pop = noise.next01() > 0.9993f ? noise.next() : pop * 0.6f;
            const float still = clamp01 (speedNow * 14.0f);        // a record that does not move makes no sound
            float* io[2] = { l + i, r + i }; for (int c = 0; c < 2; ++c) { float y = past[c].read (std::max (1.0f, d)); if (on || in > 0.001f) y = top[c].lowpass (thin[c].highpass (y)) * still * fader * seam + (noise.next() * dust * 0.5f + pop * v[vinyl] / 100.0f * 0.12f) * still; *io[c] = lerp (*io[c], y, in * v[amount] / 100.0f); }
            if ((i & 31) == 0) turn.store (-d / (float) sr, std::memory_order_relaxed);
            active.store (on, std::memory_order_relaxed);
        }
    }
    std::unique_ptr<juce::Component> createExtra (FxProcessor&) override { return std::make_unique<Panel> (*this); }
    std::atomic<float> grab { 0.0f }, turn { 0.0f }; std::atomic<bool> holding { false }, active { false };
private:
    class Panel : public juce::Component, private juce::Timer
    {
    public:
        explicit Panel (ScratchIt& e) : engine (e) { startTimerHz (40); }
        ~Panel() override { engine.holding = false; engine.grab = 0.0f; }
        void paint (juce::Graphics& g) override
        {
            const auto a = getLocalBounds().withTrimmedRight (4).toFloat(); g.setColour (colours::soft); g.fillRoundedRectangle (a, 12.0f); const auto c = a.getCentre(); const float R = a.getHeight() * 0.46f; g.setColour (colours::ink); g.fillEllipse (c.x - R, c.y - R, R * 2, R * 2); g.setColour (colours::ink.brighter (0.35f)); for (float q = 0.5f; q < 0.98f; q += 0.09f) g.drawEllipse (c.x - R * q, c.y - R * q, R * 2 * q, R * 2 * q, 1.2f);
            g.setColour (engine.active ? colours::pink : colours::yellow); const float s = R * 0.38f; g.fillEllipse (c.x - s, c.y - s, s * 2, s * 2); const float ang = spin; juce::Path line; line.addRoundedRectangle (-3.0f, -R * 0.95f, 6.0f, R * 0.5f, 3.0f); g.setColour (colours::paper); g.fillPath (line, juce::AffineTransform::rotation (ang).translated (c)); g.setColour (colours::ink); g.fillEllipse (c.x - 5, c.y - 5, 10, 10); g.setFont (font (15.0f, true)); g.drawFittedText ("Drag the record left and right to scratch.", (int) a.getX() + 14, (int) a.getY() + 10, 150, 60, juce::Justification::topLeft, 3); g.drawRoundedRectangle (a.reduced (1.0f), 12.0f, 2.5f);
        }
        void mouseDown (const juce::MouseEvent&) override { engine.holding = true; engine.grab = 0.0f; }
        void mouseDrag (const juce::MouseEvent& e) override { engine.grab = juce::jlimit (-1.0f, 1.0f, (float) e.getDistanceFromDragStartX() / 180.0f); }
        void mouseUp (const juce::MouseEvent&) override { engine.holding = false; engine.grab = 0.0f; }
    private:
        void timerCallback() override { spin = engine.holding ? base + engine.grab * 2.5f : engine.active ? spin - 0.15f + 0.3f * (float) std::sin (juce::Time::getMillisecondCounter() * 0.02) : spin + 0.09f; if (! engine.holding) base = spin; repaint(); }
        ScratchIt& engine; float spin = 0.0f, base = 0.0f;
    };
    Delay past[2]; Filter thin[2], top[2]; Noise noise; float in = 0.0f, fader = 1.0f, pop = 0.0f, was = 0.0f, speedNow = 0.0f, lagged = 0.0f, stuck = 0.0f; juce::int64 turnNo = 0;
};
} // namespace msg::fx
