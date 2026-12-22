#pragma once
#include "fx/Spectrum.h"

namespace msg::fx
{
// Nightcore and slowed pitch for whole songs, live.
class NightcoreMachine : public Engine
{
public:
    enum { pitch, fine, body, natural, sparkle, bounce, bass, space };

    static const Info& info()
    {
        static const Info i {
            "Nightcore Machine", "Pitches a whole song or stem up or down. The speed stays in time with your project, so change the tempo in your DAW too.",
            {
                { "pitch", "Pitch", "How many notes up or down. Nightcore is about +3 to +5.", -12, 12, 4, "st" },
                { "fine", "Fine tune", "Tiny pitch changes, in cents. 100 cents is one note.", -100, 100, 0 },
                { "body", "Voice size", "Makes the voice sound smaller (right) or bigger (left). Works when Natural voice is on.", -100, 100, 0 },
                onOff ("natural", "Natural voice", "Off is the real chipmunk sound. On keeps the voice human while the note changes."),
                { "sparkle", "Sparkle", "Adds bright air on top.", 0, 100, 30 },
                { "bounce", "Bounce", "A light pump on every beat.", 0, 100, 0 },
                { "bass", "Bass", "Turns the low end up or down after the pitch change.", -12, 12, 0, "dB" },
                { "space", "Space", "A short dreamy echo around the sound.", 0, 100, 0 },
            },
            {
                { "Nightcore", "Up four notes, bright and cute.", {} },
                { "Super Nightcore", "Up seven, with bounce.", { { "pitch", 7 }, { "sparkle", 50 }, { "bounce", 45 }, { "bass", 4 } } },
                { "Slowed and Sad", "Down three with space around it.", { { "pitch", -3 }, { "sparkle", 0 }, { "space", 60 }, { "bass", 2 } } },
                { "Tiny Idol", "A small voice at a higher note.", { { "pitch", 5 }, { "natural", 1 }, { "body", 45 }, { "sparkle", 45 } } },
                { "Demon Mode", "Down an octave and huge.", { { "pitch", -12 }, { "natural", 1 }, { "body", -60 }, { "sparkle", 0 }, { "bass", 3 } } },
                { "New Key, Same Voice", "Changes key but keeps the voice natural.", { { "pitch", 2 }, { "natural", 1 }, { "sparkle", 0 } } },
            } };
        return i;
    }

    void prepare (double rate) override
    {
        box.prepare (rate, 8); shift.prepare (box);
        for (int c = 0; c < 2; ++c) { air[c].reset(); low[c].reset(); echo[c].prepare ((int) (rate * 0.5)); damp[c].reset(); }
        gain = 1.0f;
    }
    int latency() const override { return box.latency(); }

    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        const float ratio = std::exp2 ((v[pitch] + v[fine] / 100.0f) / 12.0f), size = std::exp2 (v[body] / 100.0f * 0.6f);
        box.process (l, r, n, [&] (auto& a, auto& b)
        {
            if (std::abs (ratio - 1.0f) > 1.0e-4f || (v[natural] > 0.5f && std::abs (size - 1.0f) > 1.0e-3f))
                shift.process (a, b, box, ratio, size, v[natural] > 0.5f);
        });
        const float sp = v[sparkle] / 100.0f, room = v[space] / 100.0f;
        for (int c = 0; c < 2; ++c) { air[c].set (sr, 6500.0f); low[c].set (sr, 110.0f, 0.8f); damp[c].set (sr, 4500.0f); }
        const float lowGain = dbToGain (v[bass]);
        const float d1 = 0.083f * (float) sr, d2 = 0.127f * (float) sr;
        for (int i = 0; i < n; ++i)
        {
            const float beat = (float) wrap1 (t.ppq + t.beatsPerSample * (i - box.latency()));
            const float target = 1.0f - 0.75f * v[bounce] / 100.0f * std::pow (1.0f - std::min (1.0f, beat * 1.6f), 2.0f);
            gain += (target - gain) * (float) (1.0 / (sr * 0.002));
            const float el = damp[0].lowpass (echo[0].read (d1)), er = damp[1].lowpass (echo[1].read (d2));
            float* io[2] = { l + i, r + i };
            for (int c = 0; c < 2; ++c)
            {
                float x = *io[c];
                const float high = air[c].highpass (x);
                x += (std::tanh (high * 3.0f) * 0.5f + high * 0.3f) * sp;
                low[c].process (x);
                x += (lowGain - 1.0f) * low[c].low;
                *io[c] = x * gain;
            }
            echo[0].push (l[i] + er * 0.55f); echo[1].push (r[i] + el * 0.55f);
            l[i] += el * room * 0.7f; r[i] += er * room * 0.7f;
        }
    }

private:
    SpectrumBox box;
    SongShifter shift;
    Filter air[2], low[2], damp[2];
    Delay echo[2];
    float gain = 1.0f;
};
} // namespace msg::fx
