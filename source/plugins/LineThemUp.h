#pragma once
#include "fx/More.h"

namespace msg::fx
{
// A row of toys, all lined up. A big toy is a low note and a small toy is a high note. Sorting them is the best part.
class LineThemUp : public Engine
{
public:
    enum { straight, order, speed, play, key, scale, second, ring, room };
    static constexpr int kPlaces = 16, kSizes = 8;
    static const Info& info()
    {
        static const Info i {
            "Line Them Up", "Put your toys in a row and they play a tune. Small toys are high, big toys are low. Then press sort, because sorting is the best part.",
            {
                { "straight", "Perfectly straight", "How neat the line is. Lower is a little crooked, like a person played it.", 0, 100, 85 },
                choice ("order", "Sort them", "Plays the same toys in a new order. Your own line is never lost.", { "The way I put them", "Small to big", "Big to small", "Up and down", "By colour" }, 0),
                choice ("speed", "Speed", "How long each toy lasts.", { "1/2 beat", "1/4 beat", "1/6 beat", "1/8 beat" }, 1),
                choice ("play", "Play", "Hold a key to play it. A higher key makes the tune higher.", { "With my DAW", "While I hold a key" }, 0, 1),
                choice ("key", "Key", "The key of your song.", keyNames(), 0, 1),
                choice ("scale", "Scale", "Major is happy, minor is sad.", scaleNames(), 0, 1),
                { "second", "A second line", "The same toys once more, a little later and higher.", 0, 100, 35 },
                { "ring", "Ring", "How long each toy rings.", 0, 100, 40 },
                { "room", "Room", "Puts it in a space.", 0, 100, 25, "", {}, 1 },
            },
            {
                { "All In A Row", "A happy little tune.", { { "output", -3.5f } } },
                { "Sorted", "Small to big. Perfect.", { { "order", 1 }, { "straight", 100 }, { "output", -4 } } },
                { "By Colour", "First all the ducks, then all the cars.", { { "order", 4 }, { "straight", 95 }, { "second", 0 }, { "output", -3.5f } } },
                { "Up And Down", "Fast and sparkly.", { { "order", 3 }, { "speed", 3 }, { "ring", 25 }, { "second", 60 }, { "output", -4.5f } } },
                { "Someone Moved One", "Crooked on purpose.", { { "straight", 0 }, { "scale", 1 }, { "ring", 60 }, { "output", -2 } } },
                { "Bedroom Floor", "Slow and dreamy.", { { "speed", 0 }, { "ring", 95 }, { "room", 70 }, { "scale", 1 }, { "second", 50 }, { "output", -8.5f } } },
            }, { "Toys", "Notes" }, true, 0, 196 };
        return i;
    }
    // Toys: 0 block, 1 duck, 2 car, 3 dinosaur, -1 is a gap.
    struct Toy { int kind = 0, size = 3; };
    LineThemUp() { static const int kinds[] = { 0, -1, 1, 0, 2, -1, 0, 1, 3, -1, 0, 2, 1, 0, -1, 0 }, sizes[] = { 7, 0, 3, 5, 6, 0, 2, 0, 7, 0, 4, 3, 1, 2, 0, 5 }; for (int k = 0; k < kPlaces; ++k) put (k, { kinds[k], sizes[k] }); }
    Toy at (int k) const { const int v = line[(size_t) k].load(); return { (v >> 4) - 1, v & 7 }; }
    void put (int k, Toy t) { line[(size_t) k] = ((t.kind + 1) << 4) | (t.size & 7); }
    // Which toy stands at each place after sorting. Gaps go to the end.
    std::array<int, kPlaces> sorted (int how) const
    {
        std::array<int, kPlaces> o; for (int k = 0; k < kPlaces; ++k) o[(size_t) k] = k; if (how == 0) return o; auto rank = [&] (int k) { const auto t = at (k); if (t.kind < 0) return 100000 + k; const int s = how == 2 ? 7 - t.size : t.size; return (how == 4 ? t.kind * 1000 : 0) + s * 20 + k; };
        // Insertion sort: no memory is taken, so it is safe while the sound runs.
        for (int a = 1; a < kPlaces; ++a) { const int q = o[(size_t) a]; int b = a - 1; while (b >= 0 && rank (o[(size_t) b]) > rank (q)) { o[(size_t) b + 1] = o[(size_t) b]; --b; } o[(size_t) b + 1] = q; }
        if (how == 3) { int many = 0; for (int k = 0; k < kPlaces; ++k) many += at (k).kind >= 0; std::array<int, kPlaces> z = o; int up = 0, down = many - 1; for (int k = 0; k < many; ++k) z[(size_t) (k & 1 ? down-- : up++)] = o[(size_t) k]; o = z; } return o;
    }
    void prepare (double rate) override { space.prepare (rate); for (auto& v : voice) v.on = false; last = -1; held = -1; keyBeat = 0; for (auto& w : wait) w.left = -1; noise = {}; }
    void noteOn (int note, float) override { if (held < 0) { keyBeat = 0; last = -1; } held = note; }
    void noteOff (int note) override { if (note == held) held = -1; }
    void allNotesOff() override { held = -1; }
    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        std::fill (l, l + n, 0.0f); std::fill (r, r + n, 0.0f); static const double sizes[] = { 0.5, 0.25, 1.0 / 6, 0.125 }; const double len = sizes[(int) v[speed]]; const bool byKey = v[play] > 0.5f || ! t.playing, run = ! byKey || held >= 0; if (! run) { last = -1; shown.store (-1, std::memory_order_relaxed); } const float mess = 1.0f - v[straight] / 100.0f, slot = (float) (len / t.beatsPerSample);
        for (int i = 0; i < n; ++i)
        {
            const double beat = byKey ? keyBeat : t.ppq + t.beatsPerSample * i; if (byKey) keyBeat += t.beatsPerSample;
            if (run) if (const auto k = floorTo (beat / len); k != last)
            {
                last = k; const auto o = sorted ((int) v[order]); const int q = modTo (k, kPlaces); shown.store (o[(size_t) q], std::memory_order_relaxed); const int up = byKey && held >= 0 ? held - 60 - (int) v[key] : 0; line_ (at (o[(size_t) q]), up, 1.0f, mess * slot * 0.3f * dice ((juce::uint32) q, 31), mess, v, (juce::uint32) q);
                if (v[second] > 0.5f) line_ (at (o[(size_t) ((q + 11) % kPlaces)]), up + 12, 0.55f * v[second] / 100.0f, slot * 0.02f + mess * slot * 0.3f * dice ((juce::uint32) q, 32), mess, v, (juce::uint32) q + 40);
            }
            for (auto& w : wait) if (w.left >= 0 && --w.left < 0) begin (w);
            float y[2] {};
            for (auto& z : voice) if (z.on) { const float s = sound (z) * z.gain; y[0] += s * std::min (1.0f, 1.0f - z.pan); y[1] += s * std::min (1.0f, 1.0f + z.pan); }
            l[i] = y[0]; r[i] = y[1];
        }
        space.process (l, r, n, 0.5f * v[room] / 100.0f, v[room] / 100.0f, t);
    }
    void save (juce::ValueTree& t) override { juce::String s; for (auto& q : line) s << q.load() << ","; t.setProperty ("line", s, nullptr); }
    void load (const juce::ValueTree& t) override { const auto s = juce::StringArray::fromTokens (t["line"].toString(), ",", ""); if (s.size() >= kPlaces) for (int k = 0; k < kPlaces; ++k) line[(size_t) k] = juce::jlimit (0, 79, s[k].getIntValue()); }
    void surprise (juce::Random& g) override { for (int k = 0; k < kPlaces; ++k) put (k, { g.nextFloat() < 0.22f && k > 0 ? -1 : g.nextInt (4), g.nextInt (kSizes) }); }
    // Makes the sorted order the real order.
    void leaveItSorted (int how) { const auto o = sorted (how); std::array<int, kPlaces> now; for (int k = 0; k < kPlaces; ++k) now[(size_t) k] = line[(size_t) o[(size_t) k]].load(); for (int k = 0; k < kPlaces; ++k) line[(size_t) k] = now[(size_t) k]; }
    std::unique_ptr<juce::Component> createExtra (FxProcessor& p) override { return std::make_unique<Row> (*this, p); }
    std::array<std::atomic<int>, kPlaces> line {}; std::atomic<int> shown { -1 };
private:
    struct Voice { bool on = false; int kind = 0; float hz = 440, gain = 1, pan = 0, t = 0, fall = 0.2f, ph[3] {}; Filter f; }; struct Wait { int left = -1; Voice v; };
    void line_ (Toy toy, int up, float gain, float late, float mess, const float* v, juce::uint32 q)
    {
        if (toy.kind < 0) return;
        static const int drop[] = { 0, 0, -12, -24 }; const int deg = (kSizes - 1 - toy.size); const bool minor = v[scale] > 0.5f; Voice z; z.on = true; z.kind = toy.kind; z.hz = noteToHz ((float) (60 + (int) v[key] + scaleStep (minor, deg) + up + drop[toy.kind]) + mess * 0.5f * (dice (q, 33) - 0.5f)); z.gain = gain * (1.0f - mess * 0.6f * dice (q, 34)); z.pan = (dice (q, 35) - 0.5f) * 0.6f; z.fall = (0.06f + 0.75f * std::pow (v[ring] / 100.0f, 1.6f)) * (toy.kind == 0 ? 1.0f : 0.7f);
        for (auto& w : wait) if (w.left < 0) { w.left = std::max (0, (int) late); w.v = z; return; }
    }
    void begin (const Wait& w) { auto* z = &voice[0]; for (auto& q : voice) { if (! q.on) { z = &q; break; } if (q.t > z->t) z = &q; } *z = w.v; }
    float sound (Voice& z)
    {
        const float dt = 1.0f / (float) sr, t = z.t, e = std::exp (-t / z.fall) * std::min (1.0f, t * 1200.0f); z.t += dt; if (t > z.fall * 7.0f + 0.05f) z.on = false; auto osc = [&] (int k, float hz) { hz = std::min (hz, (float) sr * 0.42f); z.ph[k] = wrapF (z.ph[k] + hz * dt); return z.ph[k]; };
        switch (z.kind)
        {
            case 0: return e * (0.62f * std::sin (kTau * osc (0, z.hz)) + 0.28f * std::sin (kTau * osc (1, z.hz * 3.93f)) * std::exp (-t * 14.0f) + 0.12f * std::sin (kTau * osc (2, z.hz * 9.2f)) * std::exp (-t * 45.0f));
            case 1: { const float bend = 1.0f + 0.5f * std::exp (-t * 30.0f) - 0.12f * std::min (1.0f, t * 6.0f); z.f.set (sr, std::min (9000.0f, z.hz * (2.2f + 2.5f * std::exp (-t * 12.0f))), 3.0f); return e * z.f.bandpass (pulseWave (osc (0, z.hz * bend), 0.3f, z.hz * dt)) * 1.15f; }
            case 2: { const float hz = z.hz * (1.0f + 0.006f * std::sin (kTau * osc (2, 7.0f))); z.f.set (sr, std::min (12000.0f, z.hz * 7.0f), 0.8f); return e * 0.5f * z.f.lowpass (pulseWave (osc (0, hz), 0.5f, hz * dt) + 0.5f * pulseWave (osc (1, hz * 1.007f), 0.25f, hz * dt)); }
            default: { z.f.set (sr, std::min (6000.0f, z.hz * (2.0f + 14.0f * std::exp (-t * 7.0f))), 1.8f); const float g = 0.75f + 0.25f * std::sin (kTau * osc (2, 26.0f)); return e * g * std::tanh (1.6f * z.f.lowpass (sawWave (osc (0, z.hz), z.hz * dt) + 0.8f * sawWave (osc (1, z.hz * 0.5f), z.hz * 0.5f * dt))) * 0.75f; }
        }
    }
    class Row : public juce::Component, private juce::Timer
    {
    public:
        Row (LineThemUp& e, FxProcessor& p) : engine (e), proc (p) { stay.setButtonText ("Keep this order"); stay.setTooltip ("Your line becomes the sorted line."); stay.onClick = [this] { engine.leaveItSorted (juce::roundToInt (getControl (proc, "order"))); setControl (proc, "order", 0); changed(); }; addAndMakeVisible (stay); startTimerHz (30); }
        void resized() override { stay.setBounds (getWidth() - 164, getHeight() - 32, 160, 30); walk (1.0f); }
        void paint (juce::Graphics& g) override
        {
            const auto b = getLocalBounds().toFloat().withTrimmedRight (4).withTrimmedBottom (38).reduced (1.5f); g.setColour (colours::soft); g.fillRoundedRectangle (b, 12); g.setColour (colours::ink); g.fillRect (b.getX() + 8, b.getBottom() - 12, b.getWidth() - 16, 3.0f); const int now = engine.shown.load(); 
            for (int k = 0; k < kPlaces; ++k) { const auto t = engine.at (k); const float x = where[(size_t) k], h = high (t.size), y = b.getBottom() - 13; if (t.kind < 0) { g.setColour (colours::mute.withAlpha (0.35f)); g.drawEllipse (juce::Rectangle<float> (9, 9).withCentre ({ x, y - 10 }), 2); continue; } draw (g, t.kind, juce::Rectangle<float> (wide (t) * fit - 4.0f, h).withCentre ({ x, y - h * 0.5f }).translated (0, k == now && ! calm::on() ? -7.0f : 0.0f), k == now); }
            g.setColour (colours::ink); g.setFont (font (13.5f)); g.drawText ("Drag up or down for the size. Click to change the toy.", getLocalBounds().removeFromBottom (32).withTrimmedRight (170), juce::Justification::centredLeft);
        }
        void mouseDown (const juce::MouseEvent& e) override { grabbed = -1; moved = false; if (e.y > getHeight() - 38) return; const float x = (float) e.x; float best = 34.0f; for (int k = 0; k < kPlaces; ++k) if (std::abs (where[(size_t) k] - x) < best) { best = std::abs (where[(size_t) k] - x); grabbed = k; } if (grabbed >= 0) from = engine.at (grabbed); }
        void mouseDrag (const juce::MouseEvent& e) override { if (grabbed < 0 || std::abs (e.getDistanceFromDragStartY()) < 6) return; moved = true; engine.put (grabbed, { std::max (0, from.kind), juce::jlimit (0, kSizes - 1, from.size - (int) std::round ((float) e.getDistanceFromDragStartY() / 12.0f)) }); }
        void mouseUp (const juce::MouseEvent&) override { if (grabbed < 0) return; if (! moved) engine.put (grabbed, { from.kind >= 3 ? -1 : from.kind + 1, from.size }); changed(); }
    private:
        static void draw (juce::Graphics& g, int kind, juce::Rectangle<float> r, bool on)
        {
            const juce::Colour cols[] = { colours::pink, colours::yellow, colours::teal, colours::tealLt }; const auto c = on ? colours::paper : cols[kind]; const juce::PathStrokeType pen (2.2f); auto fill = [&] (const juce::Path& p) { g.setColour (c); g.fillPath (p); g.setColour (colours::ink); g.strokePath (p, pen); }; const float w = r.getWidth(), h = r.getHeight(), x = r.getX(), y = r.getY(); juce::Path p;
            if (kind == 0) { p.addRoundedRectangle (r.reduced (1), 5); fill (p); juce::Path q; q.addRectangle (r.reduced (w * 0.28f, h * 0.3f)); g.strokePath (q, juce::PathStrokeType (1.8f)); return; }
            if (kind == 1) { p.addEllipse (x, y + h * 0.42f, w, h * 0.58f); fill (p); juce::Path q; q.addEllipse (x + w * 0.42f, y, w * 0.5f, h * 0.52f); fill (q); juce::Path k; k.addTriangle (x + w * 0.88f, y + h * 0.2f, x + w * 0.88f, y + h * 0.36f, x + w * 1.06f, y + h * 0.3f); g.setColour (colours::pink); g.fillPath (k); g.setColour (colours::ink); g.strokePath (k, juce::PathStrokeType (1.5f)); g.fillEllipse (x + w * 0.68f, y + h * 0.14f, 4, 4); return; }
            if (kind == 2) { p.addRoundedRectangle (x, y + h * 0.38f, w, h * 0.42f, 5); fill (p); juce::Path q; q.addRoundedRectangle (x + w * 0.2f, y + h * 0.08f, w * 0.55f, h * 0.34f, 5); fill (q); const float d = std::min (w * 0.34f, h * 0.36f); g.fillEllipse (x + w * 0.1f, y + h - d, d, d); g.fillEllipse (x + w * 0.9f - d, y + h - d, d, d); return; }
            p.startNewSubPath (x, y + h); p.lineTo (x + w * 0.08f, y + h * 0.62f); p.quadraticTo (x + w * 0.2f, y + h * 0.4f, x + w * 0.5f, y + h * 0.42f); p.lineTo (x + w * 0.56f, y + h * 0.1f); p.quadraticTo (x + w * 0.6f, y, x + w, y + h * 0.06f); p.lineTo (x + w, y + h * 0.26f); p.lineTo (x + w * 0.8f, y + h * 0.3f); p.lineTo (x + w * 0.84f, y + h); p.lineTo (x + w * 0.6f, y + h); p.lineTo (x + w * 0.58f, y + h * 0.78f); p.lineTo (x + w * 0.34f, y + h * 0.78f); p.lineTo (x + w * 0.32f, y + h); p.closeSubPath(); fill (p); g.fillEllipse (x + w * 0.72f, y + h * 0.08f, 4, 4);
        }
        void changed() { proc.updateHostDisplay (juce::AudioProcessor::ChangeDetails().withNonParameterStateChanged (true)); }
        // The toys walk to their new places.
        static float high (int size) { return 24.0f + 12.0f * (float) size; }
        static float wide (Toy t) { return t.kind < 0 ? 22.0f : 26.0f + 6.4f * (float) t.size; }
        void walk (float how) { const auto o = engine.sorted (juce::roundToInt (getControl (proc, "order"))); float all = 0; for (int k = 0; k < kPlaces; ++k) all += wide (engine.at (k)); fit = std::min (1.35f, ((float) getWidth() - 26.0f) / all); float x = 11.0f + 0.5f * ((float) getWidth() - 26.0f - all * fit); for (int k = 0; k < kPlaces; ++k) { const float w = wide (engine.at (o[(size_t) k])) * fit; auto& q = where[(size_t) o[(size_t) k]]; q += (x + 0.5f * w - q) * how; x += w; } }
        void timerCallback() override { walk (0.18f); stay.setEnabled (getControl (proc, "order") > 0.5f); repaint(); }
        LineThemUp& engine; FxProcessor& proc; juce::TextButton stay; std::array<float, kPlaces> where {}; float fit = 1.0f; int grabbed = -1; bool moved = false; Toy from;
    };
    std::array<Voice, 18> voice; std::array<Wait, 8> wait; Space space; Noise noise; juce::int64 last = -1; int held = -1; double keyBeat = 0;
};
} // namespace msg::fx
