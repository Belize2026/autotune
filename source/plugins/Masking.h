#pragma once
#include "fx/Stretch.h"
#include "fx/Rack.h"

namespace msg::fx
{
// Two voices in one plugin: the polished one that everybody expects, and the one underneath.
class Masking : public Engine
{
public:
    enum { mask, under, polish, wild, slips, length, both };
    static const Info& info()
    {
        static const Info i {
            "Masking", "Left is the mask: tidy, polite and polished. Right is what is underneath: loud, strange and free. Let it slip when you want.",
            {
                { "mask", "Take off the mask", "Left is mask on. Right is mask off. Draw this in your song.", 0, 100, 50 },
                choice ("under", "Underneath", "Who is behind the mask.", { "Loud", "Strange", "Sparkly", "Monster" }, 0),
                { "polish", "How perfect", "How tidy and polished the mask is.", 0, 100, 65 },
                { "wild", "How free", "How far the real you goes.", 0, 100, 60 },
                { "slips", "Slips by itself", "The mask falls off for a moment, in time with your song.", 0, 100, 0 },
                choice ("length", "Each slip lasts", "How long before the mask is back on.", { "1/4 beat", "1/2 beat", "1 beat", "2 beats" }, 1),
                { "both", "Both at once", "You hear a little of the hidden voice through the mask.", 0, 100, 10 },
            },
            {
                { "Half And Half", "Both of you at the same time.", {} },
                { "Polite At Work", "Only the mask.", { { "mask", 0 }, { "polish", 90 }, { "both", 0 } } },
                { "It Slipped", "Tidy, with sudden moments of you.", { { "mask", 0 }, { "slips", 55 }, { "both", 0 }, { "under", 1 } } },
                { "Finally Me", "No mask. Loud and wide.", { { "mask", 100 }, { "wild", 80 } } },
                { "Glitter Underneath", "A shiny voice an octave up.", { { "mask", 65 }, { "under", 2 }, { "wild", 75 } } },
                { "Do Not Wake It", "Something big behind a kind smile.", { { "mask", 10 }, { "under", 3 }, { "both", 45 }, { "wild", 90 }, { "slips", 25 }, { "length", 0 } } },
            } };
        return i;
    }
    int latency() const override { return shift[0].middle(); }
    void prepare (double rate) override
    {
        for (int c = 0; c < 2; ++c) { shift[c].prepare (rate); late[c].prepare (shift[c].middle()); hp[c].reset(); top[c].reset(); front[c].reset(); ess[c].reset(); essCut[c].reset(); clip[c].reset(); dc[c].reset(); twin[c].prepare ((int) (rate * 0.04)); }
        key.setup (rate, 2.0f, 90.0f); key.reset(); hiss.setup (rate, 0.5f, 25.0f); hiss.reset(); now = -1; turn = growl = 0;
    }
    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        const float p = v[polish] / 100.0f, w = v[wild] / 100.0f, dt = 1.0f / (float) sr, go = glideFor (sr, 4.0); const int kind = (int) v[under]; static const double lens[] = { 0.25, 0.5, 1, 2 }; const double slip = lens[(size_t) v[length]], grid = std::max (0.5, slip);
        static const float jump[] = { 0, 7, 12, -12 }; const float ratio = std::exp2 (jump[kind] / 12.0f), drive = 1.0f + w * w * (kind == 0 ? 16.0f : kind == 3 ? 20.0f : 4.0f), trim = std::pow (drive, -0.62f), wetPitch = kind == 0 ? 0.0f : 0.35f + 0.65f * w;
        for (int c = 0; c < 2; ++c) { hp[c].set (sr, 90.0f); top[c].set (sr, 8000.0f, 0.6f); front[c].set (sr, kind == 3 ? 350.0f : kind == 2 ? 5500.0f : 2600.0f, 0.7f); ess[c].set (sr, 5800.0f, 0.8f); essCut[c].set (sr, 7500.0f, 0.5f); } const float air = dbToGain (4.0f * p) - 1.0f, push = dbToGain (7.0f * w), slope = 0.72f * p, line = -20.0f - 10.0f * p, make = dbToGain (5.0f * p);
        for (int i = 0; i < n; ++i)
        {
            const double b = t.ppq + t.beatsPerSample * i; const auto step = floorTo (b / grid); const bool out = v[slips] > 0.5f && dice ((juce::uint32) (step & 0xffffff), 77) < v[slips] / 100.0f * 0.75f && b - (double) step * grid < slip; const float want = out ? 1.0f : std::max (v[mask] / 100.0f, v[both] / 100.0f * 0.5f); if (now < 0) now = want; now += (want - now) * go;
            const float x[2] = { l[i], r[i] }; float a[2], z[2], h[2]; for (int c = 0; c < 2; ++c) { a[c] = hp[c].highpass (late[c].process (x[c])); h[c] = ess[c].highpass (a[c]); }
            const float g = dbToGain (-squash (gainToDb (key.process (std::max (std::abs (a[0]), std::abs (a[1]))) + 1.0e-6f), line, slope)) * lerp (1.0f, make, p), s = hiss.process (std::max (std::abs (h[0]), std::abs (h[1])) * g), soft = s > 0.03f ? lerp (1.0f, std::max (0.2f, 0.03f / s), p) : 1.0f;
            turn = wrapF (turn + 0.7f * dt); growl = wrapF (growl + 43.0f * dt); const float am = kind == 3 ? 1.0f - 0.55f * w * (0.5f + 0.5f * std::sin (kTau * growl)) : 1.0f;
            for (int c = 0; c < 2; ++c)
            {
                const float up = shift[c].process (x[c], ratio), base = kind == 0 ? late0 (c) : up; a[c] *= g; a[c] = essCut[c].bell (a[c], soft); a[c] += air * top[c].highpass (a[c]);
                float q = lerp (late0 (c), base, wetPitch) * am; if (kind == 1) q = lerp (q, q * std::sin (kTau * wrapF (turn * 160.0f)), 0.3f * w); q = front[c].bell (q, push); twin[c].push (q); const float d = twin[c].read ((float) sr * (0.013f + 0.007f * (float) c + 0.003f * std::sin (kTau * wrapF (turn + 0.4f * (float) c)))); z[c] = dc[c].process (clip[c].process ((q + d * 0.8f * w) * drive) * trim);
            }
            const float m = smooth (now), k0 = std::sqrt (1.0f - m), k1 = std::sqrt (m); l[i] = softCeiling (a[0] * k0 + z[0] * k1); r[i] = softCeiling (a[1] * k0 + z[1] * k1);
        }
        shown.store (now, std::memory_order_relaxed); who.store (kind, std::memory_order_relaxed);
    }
    bool draw (juce::Graphics& g, juce::Rectangle<float> r) override
    {
        const float m = shown.load(); static const char* names[] = { "loud", "strange", "sparkly", "monster" }; g.setColour (colours::ink); g.setFont (font (14.0f, true)); g.drawText (m < 0.15f ? "Mask on" : m > 0.85f ? juce::String ("Mask off: ") + names[who.load()] : "Slipping", r.removeFromTop (20.0f), juce::Justification::left);
        const float s = std::min (r.getHeight(), 116.0f); const auto face = juce::Rectangle<float> (s * 0.82f, s).withCentre (r.getCentre()); auto eye = [&] (juce::Rectangle<float> f, float x, float size, juce::Colour c) { g.setColour (c); g.fillEllipse (juce::Rectangle<float> (size, size).withCentre ({ f.getCentreX() + x * f.getWidth(), f.getCentreY() - 0.1f * f.getHeight() })); };
        g.setColour (colours::pink); g.fillEllipse (face); g.setColour (colours::ink); g.drawEllipse (face, 3.0f); eye (face, -0.18f, 18.0f, colours::yellow); eye (face, 0.18f, 18.0f, colours::yellow); eye (face, -0.18f, 7.0f, colours::ink); eye (face, 0.18f, 7.0f, colours::ink); juce::Path mouth; const float y = face.getCentreY() + 0.2f * s; mouth.startNewSubPath (face.getCentreX() - 0.24f * s, y); for (int k = 1; k <= 6; ++k) mouth.lineTo (face.getCentreX() + (-0.24f + 0.08f * (float) k) * s, y + (k & 1 ? 8.0f : -4.0f)); g.strokePath (mouth, juce::PathStrokeType (3.0f));
        const auto cover = face.translated (m * r.getWidth() * 0.36f, -m * 6.0f); g.setColour (colours::paper); g.fillEllipse (cover); g.setColour (colours::ink); g.drawEllipse (cover, 3.0f); eye (cover, -0.18f, 9.0f, colours::ink); eye (cover, 0.18f, 9.0f, colours::ink); juce::Path smile; smile.addCentredArc (cover.getCentreX(), cover.getCentreY() + 0.08f * s, 0.2f * s, 0.16f * s, 0, kPi * 0.6f, kPi * 1.4f, true); g.strokePath (smile, juce::PathStrokeType (3.0f)); return true;
    }
private:
    static float smooth (float x) { return x * x * (3.0f - 2.0f * x); }
    static float squash (float db, float line, float slope) { return db > line ? (db - line) * slope : 0.0f; }
    // The same moment of the sound as the shifted one, before the mask touched it.
    float late0 (int c) const { return hp[c].high; }
    QuickShifter shift[2]; msg::FixedDelay late[2]; Filter hp[2], top[2], front[2], ess[2], essCut[2]; SoftClip clip[2]; DcBlock dc[2]; Delay twin[2]; Envelope key, hiss; float now = -1, turn = 0, growl = 0; std::atomic<float> shown { 0.5f }; std::atomic<int> who { 0 };
};
} // namespace msg::fx
