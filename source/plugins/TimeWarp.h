#pragma once
#include "fx/Tools.h"

namespace msg::fx
{
// Plays the last few beats in a different way: slow, backwards, stuck, or stopping like a record.
class TimeWarp : public Engine
{
public:
    enum { amount, mode, length, when, smooth, crush };

    static const Info& info()
    {
        static const Info i {
            "Time Warp", "Bends time in your song: half speed, backwards, tape stop, stutter. Great for drops and fills.",
            {
                { "amount", "Warp", "How much of the warped sound you hear. You can draw this in your DAW to switch it on for one moment.", 0, 100, 100, "%" },
                choice ("mode", "Trick", "What happens to time.", { "Half speed", "Backwards", "Tape stop", "Stutter", "Fast stutter", "Double speed", "Scratch", "Speed ramp" }, 0),
                choice ("length", "Length", "How long each trick lasts before it starts again.", { "4 bars", "2 bars", "1 bar", "1/2", "1/4", "1/8", "1/16" }, 2),
                choice ("when", "When", "Always on, or only at the end of a section as a fill.",
                        { "Always", "Last beat of each bar", "Last beat of 2 bars", "Last beat of 4 bars", "Last bar of 4", "Last bar of 8" }, 0),
                { "smooth", "Smooth", "Fades the joins, so you do not hear clicks.", 0, 100, 30 },
                { "crush", "Fall off", "Makes slow parts darker, like a real tape slowing down.", 0, 100, 40 },
            },
            {
                { "Half Time", "Everything at half speed. The famous trap trick.", {} },
                { "End of Bar Stutter", "A quick stutter on the last beat.", { { "mode", 3 }, { "length", 4 }, { "when", 1 } } },
                { "Tape Stop Fill", "Slows to a stop every 4 bars.", { { "mode", 2 }, { "length", 4 }, { "when", 3 }, { "crush", 70 } } },
                { "Backwards Bar", "Plays each half bar in reverse.", { { "mode", 1 }, { "length", 3 } } },
                { "Hyper Speed", "Double speed beats.", { { "mode", 5 }, { "length", 4 } } },
                { "DJ Hands", "A scratch on the last beat of 2 bars.", { { "mode", 6 }, { "length", 4 }, { "when", 2 }, { "smooth", 10 } } },
                { "Build Up", "Repeats get faster in the last bar of 4.", { { "mode", 7 }, { "length", 2 }, { "when", 4 } } },
            }, { "Controls" }, false, false };
        return i;
    }

    void prepare (double rate) override
    {
        for (auto& b : buf) b.prepare ((int) (rate * 34.0));
        for (auto& f : lp) f.reset();
        wet = 0.0f;
    }

    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        static const double beatsFor[] = { 16, 8, 4, 2, 1, 0.5, 0.25 };
        const double len = beatsFor[(int) v[length]];
        const double samples = std::min (len / t.beatsPerSample, sr * 16.0);
        const int m = (int) v[mode], w = (int) v[when];
        const float fade = juce::jlimit (0.0005f, 0.45f, (float) ((0.001 + 0.03 * v[smooth] / 100.0) * sr / samples));
        for (int i = 0; i < n; ++i)
        {
            buf[0].push (l[i]); buf[1].push (r[i]);
            const double beat = t.ppq + t.beatsPerSample * i;
            const float target = isOn (w, beat) ? 1.0f : 0.0f;
            wet += (target - wet) * (float) (1.0 / (sr * 0.003));
            const double p = wrap1 (beat / len);

            // Where in the past to read from, as a part of the length, and how fast that is moving.
            double ago = 0.0, edge = 1.0; float speed = 1.0f;
            switch (m)
            {
                case 0: ago = p * 0.5; speed = 0.5f; break;
                case 1: ago = p * 2.0; break;
                case 2: ago = p < 0.9 ? p * p / 1.8 : p - 0.45; speed = std::max (0.0f, 1.0f - (float) p / 0.9f); break;
                case 3: case 4:
                {
                    const double part = m == 3 ? 0.25 : 0.125;
                    ago = std::floor (p / part) * part; edge = part;
                    break;
                }
                case 5: ago = 1.0 - p; speed = 1.0f; break;
                case 6: ago = 0.18 * (1.0 - std::cos (p * 6.283185 * 2.0)); break;
                default:
                {
                    // Repeats that halve in length: 1/2, 1/4, 1/8 and so on.
                    double start = 0.0, part = 0.25;
                    while (p >= start + part * 2.0 && part > 1.0 / 64.0) { start += part * 2.0; part *= 0.5; }
                    ago = start + std::floor ((p - start) / part) * part; edge = part;
                    break;
                }
            }
            const float d = (float) (ago * samples) + 1.0f;
            const double q = edge < 1.0 ? wrap1 (p / edge) : p;
            const float f = std::min (0.45f, (float) (fade / edge));
            float g = 1.0f;
            if (q < f) g = (float) q / f; else if (q > 1.0f - f) g = (float) (1.0 - q) / f;
            if (m == 2 && p > 0.88) g = 0.0f;
            if (m == 2) g *= std::min (1.0f, speed * 6.0f);
            g = std::sin (juce::jlimit (0.0f, 1.0f, g) * kPi * 0.5f);
            if ((i & 15) == 0)
                for (auto& x : lp) x.set (sr, 20000.0f * std::pow (std::max (0.02f, speed), 1.6f * v[crush] / 100.0f));
            const float mix = wet * v[amount] / 100.0f;
            l[i] = lerp (l[i], lp[0].lowpass (buf[0].read (d)) * g, mix);
            r[i] = lerp (r[i], lp[1].lowpass (buf[1].read (d)) * g, mix);
        }
    }

private:
    static bool isOn (int w, double beat)
    {
        auto last = [beat] (double every, double part) { return wrap1 (beat / every) >= 1.0 - part / every - 1.0e-9; };
        switch (w)
        {
            case 1: return last (4.0, 1.0);
            case 2: return last (8.0, 1.0);
            case 3: return last (16.0, 1.0);
            case 4: return last (16.0, 4.0);
            case 5: return last (32.0, 4.0);
            default: return true;
        }
    }
    Delay buf[2];
    Filter lp[2];
    float wet = 0.0f;
};
} // namespace msg::fx
