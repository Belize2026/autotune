#pragma once
#include "fx/More.h"

namespace msg::fx
{
// Very fast movement, so fast that you hear a new sound and not a wobble.
class StaticShock : public Engine
{
public:
    enum { amount, kind, hz, follow, sparks, body, tame, wide };
    static const Info& info()
    {
        static const Info i {
            "Static Shock", "It shakes your sound so fast that it turns electric. Sharp, buzzing and alive. Very hyperpop.",
            {
                { "amount", "Shock", "How big the shock is.", 0, 100, 45, "%" },
                choice ("kind", "Kind of shock", "Four ways to get electric.", { "It shocks itself", "Buzz", "Metal ring", "Folds over" }, 0),
                { "hz", "Buzz note", "How fast it shakes. Used by Buzz and Metal ring.", 20, 3000, 180, "Hz" },
                onOff ("follow", "Follow my note", "The buzz stays in tune with one voice or one synth note."),
                { "sparks", "Sparks", "The shock comes and goes, in 1/16 steps.", 0, 100, 0 },
                { "body", "Keep the bass", "Leaves the low sounds alone.", 0, 100, 50 },
                { "tame", "Tame it", "Softens the sharp top.", 0, 100, 25 },
                { "wide", "Wide", "The two sides get a different shock.", 0, 100, 30 },
            },
            {
                { "Woolly Jumper", "A small crackle.", {} },
                { "Finger In The Socket", "Do not do this for real.", { { "amount", 95 }, { "tame", 0 }, { "body", 40 } } },
                { "Robot Bee", "Buzzes in tune with you.", { { "kind", 1 }, { "follow", 1 }, { "amount", 60 } } },
                { "Metal Plate", "Rings like metal.", { { "kind", 2 }, { "hz", 430 }, { "amount", 65 } } },
                { "Origami", "Folds the sound again and again.", { { "kind", 3 }, { "amount", 70 }, { "output", -4 } } },
                { "Loose Cable", "Sparks in time.", { { "sparks", 75 }, { "amount", 90 }, { "wide", 80 } } },
                { "Octave Zap", "Follows your note, half as fast.", { { "kind", 2 }, { "follow", 1 }, { "amount", 80 }, { "tame", 45 } } },
            }, { "Controls" }, false, 0 };
        return i;
    }
    void prepare (double rate) override { for (int c = 0; c < 2; ++c) { d[c].prepare ((int) (rate * 0.02)); hi[c].prepare ((int) (rate * 0.02)); lp[c].reset(); split[c].reset(); key[c].reset(); dc[c].reset(); } env.setup (rate, 1.0f, 40.0f); env.reset(); pitch.prepare (rate); phase = 0; now = 0; note = 0; }
    int latency() const override { return (int) (sr * 0.003); }
    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        const int k = (int) v[kind]; const float a = v[amount] / 100.0f, apart = v[wide] / 100.0f, sp = v[sparks] / 100.0f, base = (float) latency(); const bool fo = v[follow] > 0.5f; for (int c = 0; c < 2; ++c) { split[c].set (sr, 40.0f * std::exp2 (3.6f * v[body] / 100.0f)); lp[c].set (sr, 19000.0f * std::exp2 (-3.6f * v[tame] / 100.0f), 0.7f); key[c].set (sr, 2600.0f, 0.6f); }
        for (int i = 0; i < n; ++i)
        {
            const float m = 0.5f * (l[i] + r[i]), level = env.process (std::max (std::abs (l[i]), std::abs (r[i]))); if (fo) { pitch.push (m); if (pitch.voiced) note = pitch.hz; } const float f = fo && note > 0 ? note * (k == 2 ? 0.5f : 1.0f) : v[hz]; phase = wrap1 (phase + (double) f / sr);
            const auto step = (juce::int64) std::floor ((t.ppq + t.beatsPerSample * i) * 4.0); auto z = (juce::uint32) step * 2654435761u + 99u; z ^= z >> 15; z *= 2246822519u; z ^= z >> 13; const float to = (float) (z >> 8) / 16777216.0f < sp * 0.75f ? 0.0f : 1.0f; now += (to - now) * 0.01f; const float amt = a * now, loud = 1.0f / (level + 0.02f); float* io[2] = { l + i, r + i };
            for (int c = 0; c < 2; ++c)
            {
                const float x = *io[c]; d[c].push (x); float low = 0, high = 0; split[c].process (x, low, high); hi[c].push (high); const float dry = d[c].at ((int) base), h = hi[c].at ((int) base), under = c == 0 ? 1.0f : 1.0f - 0.45f * apart; float y = 0;
                if (k == 0) y = hi[c].read (base + (base - 4.0f) * std::tanh (key[c].lowpass (high) * loud * (0.3f + 2.2f * amt) * under) * std::min (1.0f, amt * 1.5f));
                else if (k == 1) y = hi[c].read (base + (base - 4.0f) * std::min (1.0f, amt * 1.1f) * 0.6f * std::sin (kTau * ((float) phase + (c == 1 ? 0.25f * apart : 0.0f))));
                else if (k == 2) y = h * std::sin (kTau * ((float) phase + (c == 1 ? 0.25f * apart : 0.0f))) * 1.4f;
                else { const float g = 1.0f + 9.0f * amt * under; y = std::sin (h * loud * g * 0.8f) / (loud + 0.0001f) * 1.1f; }
                // The low part has to arrive at the same time as the rest.
                y = lp[c].lowpass (dc[c].process (y)); const float w = std::min (1.0f, amt * (k == 2 ? 1.0f : 3.0f)); *io[c] = amt < 0.0005f ? dry : lerp (dry, softCeiling (dry - h + y), w);
            }
        }
        shown = a * now * std::min (1.0f, env.process (0.0f) * 6.0f);
    }
    bool draw (juce::Graphics& g, juce::Rectangle<float> r) override
    {
        g.setColour (colours::ink); g.setFont (font (14.0f, true)); g.drawText ("Sparks", r.removeFromTop (20.0f), juce::Justification::left); const float s = 0.15f + shown.load(); auto& rnd = juce::Random::getSystemRandom(); const auto a = r.getCentre().translated (-100, 0), b = r.getCentre().translated (100, 0);
        for (int q = 0; q < (calm::on() ? 1 : 3); ++q) { juce::Path p; p.startNewSubPath (a); for (int k = 1; k < 12; ++k) p.lineTo (a.x + 200.0f * (float) k / 12.0f, a.y + r.getHeight() * 0.42f * s * (calm::on() ? (k % 2 ? 0.6f : -0.6f) : rnd.nextFloat() * 2.0f - 1.0f)); p.lineTo (b); g.setColour (q == 0 ? colours::pink : q == 1 ? colours::teal : colours::paper); g.strokePath (p, juce::PathStrokeType (q == 0 ? 4.0f : 2.5f)); }
        for (auto c : { a, b }) { const auto e = juce::Rectangle<float> (26, 26).withCentre (c); g.setColour (colours::paper); g.fillEllipse (e); g.setColour (colours::ink); g.drawEllipse (e, 3.0f); } return true;
    }
private:
    Delay d[2], hi[2]; Filter lp[2], key[2]; Split split[2]; DcBlock dc[2]; Envelope env; VoicePitch pitch; double phase = 0; float now = 0, note = 0; std::atomic<float> shown { 0 };
};
} // namespace msg::fx
