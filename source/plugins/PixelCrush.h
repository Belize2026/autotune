#pragma once
#include "fx/Tools.h"

namespace msg::fx
{
// Turns any sound into an old games console.
class PixelCrush : public Engine
{
public:
    enum { amount, crunch, pixels, square, glitch, follow, stereo, tone };

    static const Info& info()
    {
        static const Info i {
            "Pixel Crush", "Turns any sound into an old games console. Great on drums, synths and vocal chops.",
            {
                { "amount", "Crush", "How broken it sounds. Turns all the crush controls up together.", 0, 100, 60, "%" },
                { "crunch", "Crunch", "Fewer volume steps, like old 8 bit games. High is very noisy and rough.", 0, 100, 50 },
                { "pixels", "Pixels", "Lowers the sample rate, so the top turns into metallic ringing.", 0, 100, 40 },
                { "square", "Square", "Pushes the wave towards a square, like a game beep.", 0, 100, 0 },
                { "glitch", "Glitch", "Random moments get stuck, like a scratched game.", 0, 100, 0 },
                { "follow", "Follow", "Loud parts stay clearer and quiet tails break up more.", 0, 100, 20 },
                { "stereo", "Stereo", "Crushes left and right differently, so it sounds wide.", 0, 100, 20 },
                { "tone", "Tone", "Takes the harsh top off. 100 is fully open.", 0, 100, 80 },
            },
            {
                { "Handheld", "Crunchy but clear. A good starting point.", {} },
                { "8 Bit Hero", "Square and beepy, like a game lead.", { { "square", 70 }, { "crunch", 60 }, { "pixels", 35 }, { "tone", 90 } } },
                { "Crunchy Drums", "Dirt for drums that keeps the hit.", { { "amount", 45 }, { "crunch", 65 }, { "pixels", 30 }, { "follow", 60 } } },
                { "Broken Cartridge", "Glitchy and stuck. Good for breaks.", { { "amount", 80 }, { "glitch", 65 }, { "pixels", 60 } } },
                { "Digicore Dust", "Light crush for vocals and pads.", { { "amount", 30 }, { "crunch", 35 }, { "pixels", 35 }, { "tone", 100 } } },
                { "Total Meltdown", "Hardly a song any more.", { { "amount", 100 }, { "crunch", 90 }, { "pixels", 85 }, { "square", 40 }, { "glitch", 45 }, { "stereo", 70 } } },
            } };
        return i;
    }

    void prepare (double rate) override
    {
        for (auto& c : ch) c = {};
        env.setup (rate, 2.0f, 120.0f); env.reset();
        stuck = 0; noise = {};
    }

    void process (float* l, float* r, int n, const float* v, const Transport&) override
    {
        const float a = v[amount] / 100.0f;
        const float cr = v[crunch] / 100.0f * a, sq = v[square] / 100.0f * a, gl = v[glitch] / 100.0f * a;
        const float hz = 32000.0f * std::pow (0.03f, v[pixels] / 100.0f * a);
        const float wide = v[stereo] / 100.0f * a;
        for (auto& c : ch) c.lp.set (sr, 900.0f * std::pow (22.0f, 1.0f - (1.0f - v[tone] / 100.0f) * a));
        for (int i = 0; i < n; ++i)
        {
            const float level = env.process (std::max (std::abs (l[i]), std::abs (r[i])));
            const float quiet = 1.0f - juce::jlimit (0.0f, 1.0f, level * 3.0f);
            const float steps = std::exp2 (12.0f * (1.0f - cr) - 3.0f * quiet * v[follow] / 100.0f * a + 1.2f);
            if (stuck > 0) --stuck;
            else if (gl > 0.0f && noise.next01() < gl * 6.0f / (float) sr) stuck = (int) (sr * (0.02 + 0.08 * noise.next01()));
            float* io[2] = { l + i, r + i };
            for (int c = 0; c < 2; ++c)
            {
                auto& s = ch[c];
                s.phase += hz * (c == 1 ? 1.0f - 0.4f * wide : 1.0f) / (float) sr;
                float x = *io[c];
                s.loop[(size_t) s.loopPos] = x;
                if (stuck > 0) x = s.loop[(size_t) ((s.loopPos / 256) * 256 + (s.loopPos % 256) / 2)];
                s.loopPos = (s.loopPos + 1) & 1023;
                if (s.phase >= 1.0f)
                {
                    s.phase -= std::floor (s.phase);
                    float y = x + (std::copysign (level * 0.8f, x) * std::min (1.0f, std::abs (x) * 60.0f) - x) * sq;
                    s.held = cr > 0.001f ? std::round (y * steps) / steps : y;
                }
                const float out = v[pixels] * a > 0.5f ? s.held : (cr > 0.001f || sq > 0.001f || stuck > 0 ? s.held : x);
                *io[c] = v[tone] < 99.5f ? s.lp.lowpass (out) : out;
            }
        }
    }

private:
    struct Channel { float phase = 1.0f, held = 0.0f; int loopPos = 0; std::array<float, 1024> loop {}; Filter lp; };
    Channel ch[2];
    Envelope env;
    Noise noise;
    int stuck = 0;
};
} // namespace msg::fx
