#pragma once
#include <array>
#include <cmath>

namespace msg
{
// A filter you can change while it plays. The old setting fades into the new one in 8 ms, so a knob never crackles.
// Changes that arrive during a fade wait for the next one.
class GlideFilter
{
public:
    using Array = std::array<float, 6>;      // b0 b1 b2 a0 a1 a2, as juce::dsp::IIR::ArrayCoefficients makes them
    void prepare (double rate) { step = (float) (1.0 / (rate * 0.008)); }
    // Straight to the new setting, for before the music starts.
    void snap (const Array& c) { now.load (c); reset(); }
    void set (const Array& c)
    {
        if (left > 0.0f) { next.load (c); waiting = true; return; }
        old = now; now.load (c); left = 1.0f;
    }
    void reset() { now.s1 = now.s2 = 0.0f; left = 0.0f; if (waiting) { const auto n = next; now = n; waiting = false; } now.s1 = now.s2 = 0.0f; }
    bool busy() const { return left > 0.0f; }
    float processSample (float x)
    {
        float y = now.run (x);
        if (left > 0.0f)
        {
            const float q = left * left * (3.0f - 2.0f * left);
            y += (old.run (x) - y) * q;
            left -= step;
            if (left <= 0.0f) { left = 0.0f; if (waiting) { waiting = false; old = now; const float a = now.s1, b = now.s2; now = next; now.s1 = a; now.s2 = b; left = 1.0f; } }
        }
        return y;
    }
private:
    struct Biquad
    {
        float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, s1 = 0, s2 = 0;
        void load (const Array& c) { const float k = 1.0f / c[3]; b0 = c[0] * k; b1 = c[1] * k; b2 = c[2] * k; a1 = c[4] * k; a2 = c[5] * k; }
        float run (float x) { const float y = b0 * x + s1; s1 = b1 * x - a1 * y + s2; s2 = b2 * x - a2 * y; return y; }
    };
    Biquad now, old, next;
    float left = 0.0f, step = 1.0f / 384.0f;
    bool waiting = false;
};
} // namespace msg
