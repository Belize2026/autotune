#pragma once
#include "fx/Parts.h"
#include "fx/Spectrum.h"

namespace msg::fx
{
// Turns your voice into somebody else.
class VoiceSwap : public Engine
{
public:
    enum { pitch, size, flat, flatNote, breath, growl, wobble, bright };

    static const Info& info()
    {
        static const Info i {
            "Voice Swap", "Turns your voice into somebody else. Good for skits, ad libs, features with yourself and scary intros.",
            {
                { "pitch", "Pitch", "Moves your voice up or down.", -24, 24, 5, "st" },
                { "size", "Body size", "Left is a giant, right is a tiny person. The note stays the same.", -100, 100, 35 },
                { "flat", "One note", "Pulls everything you say onto one note, like an old robot.", 0, 100, 0 },
                choice ("flatnote", "Which note", "The note used by One note.", keyNames(), 0),
                { "breath", "Whisper", "Turns the voice into air.", 0, 100, 0 },
                { "growl", "Growl", "Adds a rough rattle, like a monster.", 0, 100, 0 },
                { "wobble", "Shaky", "The pitch shakes, like someone nervous or a ghost.", 0, 100, 0 },
                { "bright", "Bright", "Darker or brighter.", -100, 100, 0 },
            },
            {
                { "Cartoon", "Small, high and cute.", {} },
                { "Anime Side Character", "Higher, but still a real person.", { { "pitch", 7 }, { "size", 45 }, { "bright", 25 } } },
                { "Giant", "Huge and slow.", { { "pitch", -7 }, { "size", -70 }, { "bright", -10 } } },
                { "Movie Trailer", "Deep and serious.", { { "pitch", -4 }, { "size", -35 }, { "growl", 15 } } },
                { "Old Robot", "Every word on one note.", { { "pitch", 0 }, { "size", 0 }, { "flat", 100 }, { "bright", 20 } } },
                { "Ghost In The Room", "Only air, and shaking.", { { "pitch", 2 }, { "size", 10 }, { "breath", 85 }, { "wobble", 60 }, { "output", 2.5f } } },
                { "Demon", "Low, rough and big.", { { "pitch", -12 }, { "size", -55 }, { "growl", 70 }, { "bright", 15 }, { "output", -3 } } },
                { "Someone Else", "Nearly normal, but nobody will know it is you.", { { "pitch", -2 }, { "size", 25 } } },
            } };
        return i;
    }

    void prepare (double rate) override
    {
        box.prepare (rate, 4); shifter.prepare (box); follow.prepare (rate); noise = {}; phase = sub = 0.0f; rattle = 1.0f; note = 57.0f; flatNow = 0.0f;
        for (int c = 0; c < 2; ++c) { shelf[c].reset(); rough[c].reset(); }
        env.setup (rate, 4.0f, 60.0f); env.reset();
    }
    int latency() const override { return box.latency(); }

    void process (float* l, float* r, int n, const float* v, const Transport&) override
    {
        for (int i = 0; i < n; ++i) if (follow.push (0.5f * (l[i] + r[i])) && follow.voiced) note = follow.note();
        phase = wrapF (phase + 6.3f * (float) n / (float) sr);
        const float shake = v[wobble] / 100.0f * (std::sin (kTau * phase) * 0.8f + noise.next() * 0.25f);
        const float base = std::round ((note - v[flatNote]) / 12.0f) * 12.0f + v[flatNote];
        flatNow += (juce::jlimit (-7.0f, 7.0f, base - note) - flatNow) * 0.12f;
        const float ratio = std::exp2 ((v[pitch] + shake + flatNow * v[flat] / 100.0f) / 12.0f), body = std::exp2 (v[size] / 100.0f * 0.75f), air = v[breath] / 100.0f;
        box.process (l, r, n, [&] (SpectrumBox::Bins& a, SpectrumBox::Bins& b)
        {
            shifter.process (a, b, box, ratio, body, true);
            if (air > 0.001f)
                for (size_t k = 0; k < a.size(); ++k)
                {
                    const auto turn = std::polar (1.0f, kPi * noise.next());
                    a[k] = a[k] * (1.0f - air) + std::abs (a[k]) * turn * air * 1.3f;
                    b[k] = b[k] * (1.0f - air) + std::abs (b[k]) * turn * air * 1.3f;
                }
        });
        const float gr = v[growl] / 100.0f, tilt = std::pow (10.0f, v[bright] / 100.0f * 0.5f);
        for (int c = 0; c < 2; ++c) { shelf[c].set (sr, 2200.0f, 0.6f); rough[c].set (sr, 1800.0f, 0.8f); }
        for (int i = 0; i < n; ++i)
        {
            const float level = env.process (std::max (std::abs (l[i]), std::abs (r[i])));
            // The growl beats at half and a third of the note, which is what a rough throat does.
            const float hz = juce::jlimit (22.0f, 75.0f, noteToHz (note + v[pitch]) * 0.33f);
            sub = wrapF (sub + hz * (1.0f + 0.25f * noise.next()) / (float) sr);
            const float beat = 1.0f - gr * 0.85f * (sub < 0.45f ? 1.0f : 0.0f);
            rattle += (beat - rattle) * 0.02f;
            float* io[2] = { l + i, r + i };
            for (int c = 0; c < 2; ++c)
            {
                float x = *io[c];
                if (gr > 0.001f) x = lerp (x, std::tanh (x * rattle * (1.0f + 5.0f * gr)) * 0.6f + rough[c].bandpass (noise.next()) * level * 0.5f * gr, std::min (1.0f, gr * 1.4f));
                const float low = shelf[c].lowpass (x);
                *io[c] = low / std::sqrt (tilt) + (x - low) * tilt;
            }
        }
    }

private:
    SpectrumBox box; SongShifter shifter; VoicePitch follow; Noise noise; Filter shelf[2], rough[2]; Envelope env;
    float phase = 0.0f, sub = 0.0f, note = 57.0f, flatNow = 0.0f, rattle = 1.0f;
};
} // namespace msg::fx
