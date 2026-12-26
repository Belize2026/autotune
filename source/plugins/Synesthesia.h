#pragma once
#include "fx/More.h"

namespace msg::fx
{
// You see what you hear. Every colour is a sound, and every note paints one.
class Synesthesia : public Engine
{
public:
    enum { colour, light, own, chord, key, scale, soft_, stay, swirl, room };
    static constexpr int kVoices = 24, kDots = 16;
    static const Info& info()
    {
        static const Info i {
            "Synesthesia", "Some people hear colours. Turn the wheel: red is warm and rough, green is a soft flute, blue is deep glass, violet is air.",
            {
                { "colour", "Colour", "Red, orange, yellow, green, blue, violet, and back to red.", 0, 100, 62 },
                { "light", "Light", "Dark is muffled. Light is bright.", 0, 100, 50 },
                { "own", "Rainbow", "Zero gives every note the same colour. Full spreads them over the whole rainbow.", 0, 100, 30 },
                choice ("chord", "One key plays", "Let one finger play a whole chord that always fits.", { "One note", "A soft chord", "A big chord" }, 1, 1),
                choice ("key", "Key", "The key of your song. Only for the chords.", keyNames(), 0, 1),
                choice ("scale", "Scale", "Major is happy, minor is sad.", scaleNames(), 1, 1),
                { "soft", "Fade in", "How slowly a note appears.", 0, 100, 30 },
                { "stay", "Fade out", "How long the colour stays.", 0, 100, 45 },
                { "swirl", "Swirl", "The paint moves.", 0, 100, 40, "", {}, 1 },
                { "room", "Room", "A bigger canvas.", 0, 100, 40, "", {}, 1 },
            },
            {
                { "Blue Hour", "Deep, soft glass.", {} },
                { "Pink Sunset", "Warm and wide.", { { "colour", 95 }, { "light", 60 }, { "own", 15 }, { "chord", 2 }, { "stay", 65 }, { "output", -1.5f } } },
                { "Lime Pluck", "Quick and bright.", { { "colour", 30 }, { "soft", 0 }, { "stay", 20 }, { "light", 75 }, { "chord", 0 } } },
                { "Rainbow Chords", "Every note is its own colour.", { { "own", 100 }, { "chord", 2 }, { "light", 65 } } },
                { "Red Alert", "Rough and strong. Good for scene songs.", { { "colour", 0 }, { "light", 80 }, { "soft", 0 }, { "own", 0 }, { "swirl", 60 }, { "output", -2 } } },
                { "Violet Fog", "Mostly air.", { { "colour", 82 }, { "soft", 75 }, { "stay", 85 }, { "room", 80 }, { "light", 40 } } },
            }, { "Paint", "Notes" }, true, 0, 190 };
        return i;
    }
    // How much of each sound a colour has. The six sounds sit in a circle.
    static float part (float hue, int which) { float d = std::abs (hue - (float) which / 6.0f); d = std::min (d, 1.0f - d) * 6.0f; return d >= 1.0f ? 0.0f : 0.5f + 0.5f * std::cos (kPi * d); }
    static juce::Colour paint (float hue) { static const float real[] = { 0.98f, 0.08f, 0.15f, 0.36f, 0.6f, 0.77f, 0.98f }; const float x = wrapF (hue) * 6.0f; const int k = std::min (5, (int) x); float a = real[k], b = real[k + 1]; if (k == 0) a -= 1.0f; return juce::Colour::fromHSV (wrapF (a + (b - a) * (x - (float) k) + 1.0f), calm::on() ? 0.32f : 0.72f, calm::on() ? 0.78f : 0.98f, 1.0f); }
    void prepare (double rate) override { for (auto& v : voice) v = {}; for (auto& d : d_) d.prepare ((int) (rate * 0.05)); rm.prepare (rate); waiting.count = 0; offs = 0; turn = 0; bend = 0; noise = {}; }
    void noteOn (int note, float vel) override { waiting.add (note, vel); }
    void noteOff (int note) override { for (int k = 0; k < waiting.count; ++k) if (waiting.on[k].note == note) { late[(size_t) (offs++ & 15)] = note; return; } let (note); }
    void pitchBend (float s) override { bend = s; }
    void allNotesOff() override { waiting.count = 0; for (auto& v : voice) v.held = false; }
    void process (float* l, float* r, int n, const float* v, const Transport&) override
    {
        for (int k = 0; k < waiting.count; ++k) begin (waiting.on[k].note, waiting.on[k].vel, v);
        waiting.count = 0;
        for (int k = 0; k < std::min (offs, 16); ++k) let (late[(size_t) k]);
        offs = 0;
        const float dt = 1.0f / (float) sr, in = 1.0f / (float) (sr * (0.003 + 1.4 * std::pow (v[soft_] / 100.0, 2.0))), out = std::exp (-dt / (0.04f + 1.6f * std::pow (v[stay] / 100.0f, 2.0f))), lt = v[light] / 100.0f, sw = v[swirl] / 100.0f, w = v[room] / 100.0f, lean = std::exp2 (bend / 12.0f), move = glideFor (sr, 25.0);
        for (int i = 0; i < n; ++i) { l[i] = r[i] = 0; } const float g0 = v[chord] < 0.5f ? 0.3f : v[chord] < 1.5f ? 0.19f : 0.15f;
        for (auto& z : voice) if (z.on)
        {
            const float hue = wrapF (v[colour] / 100.0f + v[own] / 100.0f * (float) ((z.note * 7) % 12) / 12.0f); z.hue = hue; float want[6]; for (int k = 0; k < 6; ++k) want[k] = part (hue, k); const float hz = noteToHz ((float) z.note) * lean, open = std::exp2 (-1.5f + 5.5f * lt); z.f[0].set (sr, std::min (15000.0f, hz * 1.2f * open + 160.0f), 0.8f); z.f[1].set (sr, std::min (15000.0f, hz * 2.6f * open + 400.0f), 0.7f); z.f[2].set (sr, std::min (14000.0f, hz * 2.0f), 2.2f);
            for (int i = 0; i < n; ++i)
            {
                z.up = std::min (1.0f, z.up + in); if (! z.held) { z.down *= out; if (z.down < 0.0004f) { z.on = false; break; } } for (int k = 0; k < 6; ++k) z.mix[k] += (want[k] - z.mix[k]) * move; z.t += dt;
                const float e = z.up * z.up * (3.0f - 2.0f * z.up) * z.down * z.vel * g0; auto osc = [&] (int k, float ratio) { const float q = std::min (hz * ratio, (float) sr * 0.42f); z.ph[k] = wrapF (z.ph[k] + q * dt); return z.ph[k]; }; const float p0 = osc (0, 1.0f), p1 = osc (1, 1.0045f), p2 = osc (2, 0.9957f), inc = hz * dt; float a = 0, b = 0; auto add = [&] (float x, float y) { a += x; b += y; }; const float air = noise.next();
                if (z.mix[0] > 0.001f) { const float s1 = z.f[0].lowpass (sawWave (p1, inc) + 0.8f * sawWave (p2, inc) + 0.6f * pulseWave (p0, 0.5f, inc)); add (z.mix[0] * std::tanh (1.7f * s1) * 0.8f, z.mix[0] * std::tanh (1.9f * s1) * 0.76f); }      // red: warm and rough
                if (z.mix[1] > 0.001f) { const float s1 = z.f[1].lowpass (pulseWave (p1, 0.3f + 0.12f * std::sin (z.t * 2.2f), inc) + 0.5f * pulseWave (p2, 0.5f, inc)); add (z.mix[1] * s1 * 0.6f, z.mix[1] * s1 * 0.6f); }      // orange: a round brass
                if (z.mix[2] > 0.001f) { const float k = 1.0f + 2.6f * lt * std::exp (-z.t * 5.0f), x = std::sin (kTau * p1 + k * std::sin (kTau * wrapF (p0 * 3.0f))), y = std::sin (kTau * p2 + k * std::sin (kTau * wrapF (p0 * 2.0f))); add (z.mix[2] * x * 0.75f, z.mix[2] * y * 0.75f); }      // yellow: a bright bell
                if (z.mix[3] > 0.001f) { const float vib = 0.05f * std::sin (z.t * 31.0f) * std::min (1.0f, z.t * 1.5f), x = std::sin (kTau * p0 + vib) + 0.16f * std::sin (kTau * wrapF (p0 * 2.0f)) + z.f[2].bandpass (air) * (0.08f + 0.2f * lt); add (z.mix[3] * x * 0.8f, z.mix[3] * x * 0.8f); }      // green: a flute
                if (z.mix[4] > 0.001f) { const float x = std::sin (kTau * p1) + 0.5f * lt * std::sin (kTau * wrapF (p1 * 2.0f)) + 0.35f * std::sin (kTau * wrapF (p2 * 4.0f)) * std::exp (-z.t * 2.5f) * (0.3f + lt), y = std::sin (kTau * p2) + 0.5f * lt * std::sin (kTau * wrapF (p2 * 3.0f)) * 0.5f; add (z.mix[4] * x * 0.72f, z.mix[4] * y * 0.8f); }      // blue: deep glass
                if (z.mix[5] > 0.001f) { const float s1 = z.f[2].bandpass (sawWave (p1, inc) * 0.7f + air * 0.9f) , s2 = std::sin (kTau * p2); add (z.mix[5] * (s1 * (0.7f + lt) + 0.35f * s2), z.mix[5] * (s1 * (0.5f + 0.9f * lt) + 0.42f * s2)); }      // violet: air
                l[i] += e * a * std::min (1.0f, 1.0f - z.pan); r[i] += e * b * std::min (1.0f, 1.0f + z.pan);
            }
        }
        for (int i = 0; i < n; ++i)
        {
            turn = wrapF (turn + 0.31f * dt); d_[0].push (l[i]); d_[1].push (r[i]); const float s = (float) sr; if (sw > 0.002f) { const float x = d_[0].read (s * (0.013f + 0.005f * std::sin (kTau * turn))), y = d_[1].read (s * (0.017f + 0.005f * std::sin (kTau * wrapF (turn + 0.4f)))); l[i] += sw * 0.75f * (x - 0.35f * y); r[i] += sw * 0.75f * (y - 0.35f * x); }
            float a, b; rm.process (l[i] * w, r[i] * w, 2.6f, 0.75f, 0.5f, a, b); l[i] = softCeiling (l[i] + a * 1.5f); r[i] = softCeiling (r[i] + b * 1.5f);
        }
        int k = 0; for (auto& z : voice) if (k < kDots) { auto& d = dots[(size_t) k]; if (z.on) { d.note.store (z.note, std::memory_order_relaxed); d.hue.store (z.hue, std::memory_order_relaxed); d.size.store (z.up * z.down * z.vel, std::memory_order_relaxed); ++k; } } for (; k < kDots; ++k) dots[(size_t) k].size.store (0, std::memory_order_relaxed);
    }
    std::unique_ptr<juce::Component> createExtra (FxProcessor& p) override { return std::make_unique<Canvas> (*this, p); }
    struct Dot { std::atomic<int> note { 60 }; std::atomic<float> hue { 0.0f }, size { 0.0f }; }; std::array<Dot, kDots> dots;
private:
    struct Voice { bool on = false, held = false; int note = 60, from = 60; float vel = 1, up = 0, down = 1, t = 0, pan = 0, hue = 0, ph[3] {}, mix[6] {}; Filter f[3]; };
    void begin (int note, float vel, const float* v)
    {
        const int kind = (int) v[chord]; one (note, note, vel, 0, v); if (kind == 0) return; const bool minor = v[scale] > 0.5f; const int root = (int) v[key] + 24, d = nearestDegree (root, minor, (float) note), off = note - (root + scaleStep (minor, d)); static const int steps[] = { 2, 4, 6, 8 }; for (int k = 0; k < (kind == 1 ? 2 : 4); ++k) one (root + scaleStep (minor, d + steps[k]) + off, note, vel * 0.85f, (k & 1 ? 0.45f : -0.45f), v); if (kind == 2) one (note - 12, note, vel * 0.8f, 0, v);
    }
    void one (int note, int from, float vel, float pan, const float* v) { auto* z = &voice[0]; float least = 9; for (auto& q : voice) { const float s = ! q.on ? -1.0f : q.held ? 2.0f + q.down : q.down; if (s < least) { least = s; z = &q; } } *z = {}; z->on = z->held = true; z->note = note; z->from = from; z->vel = 0.35f + 0.65f * vel; z->pan = pan; z->ph[1] = 0.33f; z->ph[2] = 0.71f; const float hue = wrapF (v[colour] / 100.0f + v[own] / 100.0f * (float) ((note * 7) % 12) / 12.0f); for (int k = 0; k < 6; ++k) z->mix[k] = part (hue, k); }
    void let (int from) { for (auto& v : voice) if (v.on && v.held && v.from == from) v.held = false; }
    class Canvas : public juce::Component, private juce::Timer
    {
    public:
        Canvas (Synesthesia& e, FxProcessor& p) : engine (e), proc (p) { startTimerHz (30); }
        void paint (juce::Graphics& g) override
        {
            const auto b = getLocalBounds().toFloat().withTrimmedRight (4).reduced (1.5f); juce::Path clip; clip.addRoundedRectangle (b, 12); g.setColour (colours::ink); g.fillPath (clip);
            { juce::Graphics::ScopedSaveState s (g); g.reduceClipRegion (clip); const auto wheel = b.withTop (b.getBottom() - 20); const int parts = 60; for (int k = 0; k < parts; ++k) { g.setColour (Synesthesia::paint ((float) k / (float) parts)); g.fillRect (wheel.getX() + wheel.getWidth() * (float) k / (float) parts, wheel.getY(), wheel.getWidth() / (float) parts + 1.0f, wheel.getHeight()); }
              for (auto& p : blobs) if (p.size > 0.01f) { const float w = 34.0f + 90.0f * p.size; g.setColour (Synesthesia::paint (p.hue).withAlpha (std::min (0.75f, p.size))); g.fillEllipse (juce::Rectangle<float> (w, w).withCentre ({ p.x, p.y })); } }
            const float x = b.getX() + b.getWidth() * getControl (proc, "colour") / 100.0f; g.setColour (colours::paper); g.fillRoundedRectangle (juce::jlimit (b.getX() + 2, b.getRight() - 9, x - 3.5f), b.getBottom() - 26, 7, 25, 3); g.setColour (colours::ink); g.drawRoundedRectangle (b, 12, 2.5f); g.setColour (colours::paper); g.setFont (font (13.5f, true)); g.drawText ("Play some notes. Drag along the bottom to pick a colour.", b.reduced (14, 8), juce::Justification::topLeft);
        }
        void mouseDown (const juce::MouseEvent& e) override { mouseDrag (e); }
        void mouseDrag (const juce::MouseEvent& e) override { setControl (proc, "colour", 100.0f * clamp01 ((float) e.x / ((float) getWidth() - 4.0f))); }
    private:
        struct Blob { float x = 0, y = 0, size = 0, hue = 0; int note = -1; };
        // The paint appears where the note is, low to high, and dries slowly.
        void timerCallback() override
        {
            const float w = (float) getWidth(), h = (float) getHeight() - 24.0f; for (auto& b : blobs) b.size *= calm::on() ? 0.97f : 0.94f;
            for (auto& d : engine.dots) { const float s = d.size.load(); if (s < 0.02f) continue; const int note = d.note.load(); Blob* b = nullptr; for (auto& q : blobs) if (q.note == note) b = &q; if (b == nullptr) { b = &blobs[0]; for (auto& q : blobs) if (q.size < b->size) b = &q; b->note = note; b->size = 0; b->x = w * clamp01 (((float) note - 30.0f) / 66.0f); b->y = 20.0f + (h - 30.0f) * dice ((juce::uint32) note, 71); } b->size += (std::max (b->size, s) - b->size) * (calm::on() ? 0.08f : 0.3f); b->hue = d.hue.load(); } repaint();
        }
        Synesthesia& engine; FxProcessor& proc; std::array<Blob, 24> blobs;
    };
    std::array<Voice, kVoices> voice; Delay d_[2]; Room rm; Noise noise; Waiting waiting; std::array<int, 16> late {}; int offs = 0; float turn = 0, bend = 0;
};
} // namespace msg::fx
