#pragma once
#include "fx/More.h"

namespace msg::fx
{
// Takes the sharp edges off. Nothing sudden, nothing harsh. With a soft fan in the background, if you like that.
class SafePlace : public Engine
{
public:
    enum { amount, sharp, sudden, warm, room, fan, breath };
    static const Info& info()
    {
        static const Info i {
            "Safe Place", "Makes any sound kind to your ears. Sharp sounds get soft, sudden sounds get gentle, and there is a warm blanket around it all.",
            {
                { "amount", "How safe", "How far away the hard things are.", 0, 100, 65, "%" },
                { "sharp", "Nothing sharp", "Finds sounds that hurt and turns only those down.", 0, 100, 70 },
                { "sudden", "Nothing sudden", "Soft starts and no jumps in volume.", 0, 100, 60 },
                { "warm", "Warm", "A cosy low end and a dim top.", 0, 100, 45 },
                { "room", "Small room", "Like a tent made of blankets.", 0, 100, 25 },
                { "fan", "Fan", "The soft sound of a fan. Only while your song plays.", 0, 100, 0 },
                { "breath", "Slow breathing", "The volume moves very slowly, like calm breathing.", 0, 100, 0 },
            },
            {
                { "Under The Duvet", "Soft and warm.", {} },
                { "Noise Cancelling", "Only takes away what hurts.", { { "warm", 10 }, { "room", 0 }, { "sharp", 90 }, { "sudden", 75 } } },
                { "Bedroom At 9pm", "A small room and a fan.", { { "fan", 45 }, { "room", 50 }, { "warm", 60 } } },
                { "Breathe With Me", "Slow and even.", { { "breath", 80 }, { "warm", 55 }, { "amount", 75 } } },
                { "Kind Vocal", "Smooth S sounds, no hard shouts.", { { "warm", 20 }, { "room", 10 }, { "sharp", 80 }, { "sudden", 50 } } },
                { "Fully Safe", "Everything is far away.", { { "amount", 100 }, { "sharp", 100 }, { "sudden", 100 }, { "warm", 90 }, { "room", 60 } } },
            } };
        return i;
    }
    int latency() const override { return (int) (sr * 0.003); }
    void prepare (double rate) override
    {
        for (int b = 0; b < kBands; ++b) { ear[b].reset(); ear[b].set (rate, hz (b), 2.0f); fast[b] = slow[b] = 0; cut[b] = 0; for (int c = 0; c < 2; ++c) { eq[c][b].reset(); eq[c][b].set (rate, hz (b), 2.0f); } }
        for (int c = 0; c < 2; ++c) { late[c].prepare ((int) (rate * 0.003)); low[c].reset(); dim[c].reset(); wind[c].reset(); hush[c].reset(); } rm.prepare (rate); a = b_ = g = 0; breathe = 0; swing = 0; noise = {}; quiet = 0;
    }
    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        const float s = v[amount] / 100.0f, dt = 1.0f / (float) sr, h = s * v[sharp] / 100.0f, j = s * v[sudden] / 100.0f, w = s * v[warm] / 100.0f, rm_ = s * v[room] / 100.0f, br = s * v[breath] / 100.0f, f = v[fan] / 100.0f; const float up = glideFor (sr, 1.0), down = glideFor (sr, 70.0), long_ = glideFor (sr, 400.0), quick = glideFor (sr, 0.3), lazy = glideFor (sr, 35.0), fall = glideFor (sr, 90.0);
        for (int c = 0; c < 2; ++c) { low[c].set (sr, 200.0f, 0.6f); dim[c].set (sr, 19000.0f * std::pow (0.16f, w), 0.6f); wind[c].set (sr, 420.0f, 0.5f); hush[c].set (sr, 60.0f); } const float lowUp = dbToGain (4.0f * w) - 1.0f, dark = std::min (1.0f, w * 10.0f);
        for (int i = 0; i < n; ++i)
        {
            const float m = 0.5f * (l[i] + r[i]), big = std::max (std::abs (l[i]), std::abs (r[i])); float all = 1.0e-5f; for (int b = 0; b < kBands; ++b) { const float q = std::abs (ear[b].bandpass (m)); fast[b] += (q - fast[b]) * (q > fast[b] ? up : down); slow[b] += (fast[b] - slow[b]) * long_; all += fast[b]; }
            // A band hurts when it is much louder than the others.
            const bool turn = (i & 7) == 0; if (turn) for (int b = 0; b < kBands; ++b) { const float over = gainToDb ((fast[b] + 1.0e-5f) / ((all - fast[b]) / (float) (kBands - 1) + 1.0e-3f)) + 1.0f, to = -std::min (20.0f, std::max (0.0f, over) * 1.3f) * h; cut[b] += (to - cut[b]) * 0.05f; gain[b] = dbToGain (cut[b] - 3.0f * h * (float) b / (float) kBands); }
            // Sudden: the fast follower runs ahead of the slow one.
            a += (big - a) * (big > a ? quick : fall); b_ += (a - b_) * (a > b_ ? lazy : quick); const float jump = std::max (0.0f, gainToDb (a + 0.004f) - gainToDb (b_ + 0.004f)), hold = -std::min (24.0f, jump * 1.1f) * j; g += (hold - g) * (hold < g ? quick : glideFor (sr, 12.0));
            swing = wrapF (swing + 0.1f * dt); const float wave = 1.0f - br * (0.5f - 0.5f * std::cos (kTau * swing)) * 0.55f, k = dbToGain (g) * wave; float y[2] = { late[0].process (l[i]), late[1].process (r[i]) };
            for (int c = 0; c < 2; ++c) { float z = y[c]; if (h > 0.002f) for (int b = 0; b < kBands; ++b) z = eq[c][b].bell (z, gain[b]); z *= k; if (w > 0.002f) { z += lowUp * low[c].lowpass (z); z = lerp (z, dim[c].lowpass (z), dark); } y[c] = z; }
            if (rm_ > 0.002f) { float p, q; rm.process (y[0] * rm_, y[1] * rm_, 0.5f, 0.35f, 0.25f, p, q); y[0] += p; y[1] += q; }
            quiet += ((t.playing ? 1.0f : 0.0f) - quiet) * 0.0002f; if (f > 0.002f) { breathe = wrapF (breathe + 0.23f * dt); const float u = f * 0.055f * quiet * (0.85f + 0.15f * std::sin (kTau * breathe)); for (int c = 0; c < 2; ++c) y[c] += u * hush[c].highpass (wind[c].lowpass (noise.next())) * 2.4f; }
            l[i] = softCeiling (y[0]); r[i] = softCeiling (y[1]);
        }
        float most = 0; for (float c : cut) most = std::max (most, -c); held.store (std::max (most, -g), std::memory_order_relaxed);
    }
    bool draw (juce::Graphics& g_, juce::Rectangle<float> r) override
    {
        const float d = held.load(); soft += (d - soft) * 0.12f; g_.setColour (colours::ink); g_.setFont (font (14, true)); g_.drawText (soft > 1.0f ? "Softened " + juce::String (juce::roundToInt (soft)) + " dB" : juce::String ("All soft"), r.removeFromTop (20), juce::Justification::left);
        const float h = std::min (r.getHeight() - 6, 84.0f), w = h * 1.5f; const auto c = juce::Rectangle<float> (w, h).withCentre (r.getCentre()); juce::Path tent; tent.startNewSubPath (c.getBottomLeft()); tent.quadraticTo (c.getX() + w * 0.34f, c.getY() + h * 0.55f, c.getCentreX(), c.getY()); tent.quadraticTo (c.getX() + w * 0.66f, c.getY() + h * 0.55f, c.getRight(), c.getBottom()); tent.closeSubPath(); g_.setColour (colours::teal); g_.fillPath (tent); g_.setColour (colours::ink); g_.strokePath (tent, juce::PathStrokeType (3)); juce::Path door; door.startNewSubPath (c.getCentreX() - h * 0.28f, c.getBottom()); door.lineTo (c.getCentreX(), c.getY() + h * 0.35f); door.lineTo (c.getCentreX() + h * 0.28f, c.getBottom()); door.closeSubPath(); g_.setColour (colours::paper); g_.fillPath (door); g_.setColour (colours::ink); g_.strokePath (door, juce::PathStrokeType (2.5f)); return true;
    }
private:
    static constexpr int kBands = 7; static float hz (int b) { return 1900.0f * std::pow (1.33f, (float) b); }
    Filter ear[kBands], eq[2][kBands], low[2], dim[2], wind[2], hush[2]; msg::FixedDelay late[2]; Room rm; Noise noise; float fast[kBands] {}, slow[kBands] {}, cut[kBands] {}, gain[kBands] { 1, 1, 1, 1, 1, 1, 1 }, a = 0, b_ = 0, g = 0, breathe = 0, swing = 0, quiet = 0, soft = 0; std::atomic<float> held { 0.0f };
};
} // namespace msg::fx
