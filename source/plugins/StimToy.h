#pragma once
#include "fx/More.h"

namespace msg::fx
{
// Eight satisfying little sounds that you can click, play and loop.
class StimToy : public Engine
{
public:
    enum { feel, pitch, size, never, loop, tidy, tap, room };
    static constexpr int kToys = 8, kSteps = 32;
    static const char* toyName (int k) { static const char* n[] = { "Clicky switch", "Bubble pop", "Spinner", "Zip", "Crunch", "Marble", "Squish", "Thock" }; return n[k & 7]; }
    static const Info& info()
    {
        static const Info i {
            "Stim Toy", "Eight little sounds that feel really good. Click them, or play them on your keys. Whatever you do can turn into a beat.",
            {
                { "feel", "How satisfying", "More body and more snap. Try it all the way up.", 0, 100, 60 },
                { "pitch", "Pitch", "Small toys are high. Big toys are low.", -12, 12, 0, "st" },
                { "size", "Length", "Short and dry, or long and slow.", 0, 100, 40 },
                { "never", "Never quite the same", "Every click is a tiny bit different, like a real toy.", 0, 100, 25 },
                choice ("loop", "Keep my clicks", "Remembers what you click and plays it again in time.", { "No", "In a 1 bar loop", "In a 2 bar loop" }, 1),
                onOff ("tidy", "In time", "Moves your clicks onto the beat.", true),
                { "tap", "Soft touch", "Makes the sounds close and quiet, like ASMR.", 0, 100, 0 },
                { "room", "Room", "Puts it in a space.", 0, 100, 10 },
            },
            {
                { "Desk Drawer", "All your toys.", {} },
                { "Tiny And Fast", "Small, high and dry.", { { "pitch", 7 }, { "size", 10 }, { "room", 0 } } },
                { "Giant Buttons", "Big, low and heavy.", { { "pitch", -12 }, { "size", 75 }, { "feel", 95 } } },
                { "ASMR", "Very close and very soft.", { { "tap", 85 }, { "feel", 45 }, { "never", 60 } } },
                { "Bubble Wrap", "Never the same twice.", { { "never", 100 }, { "pitch", 3 }, { "size", 25 } } },
                { "Fidget Beat", "Loud and snappy, for drums.", { { "feel", 100 }, { "size", 30 }, { "never", 5 }, { "room", 25 } } },
            }, { "Controls" }, true, 0, 214 };
        return i;
    }
    // White keys are the toys. The black keys all play the last one.
    static int toyOf (int note) { static const int m[] = { 0, 7, 1, 7, 2, 3, 7, 4, 7, 5, 7, 6 }; return m[((note % 12) + 12) % 12]; }
    void prepare (double rate) override { for (auto& h : hand) h.on = false; rm.prepare (rate); for (int c = 0; c < 2; ++c) soft[c].reset(); hits = 0; waiting.count = 0; last = -1; noise = {}; }
    void noteOn (int note, float vel) override { waiting.add (note, vel); }
    void allNotesOff() override { waiting.count = 0; }
    // From the screen.
    void press (int toy) { clicks[(size_t) (toy & 7)].fetch_add (1); }
    void wipe() { for (auto& s : steps) s = 0; }

    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        std::fill (l, l + n, 0.0f); std::fill (r, r + n, 0.0f); const int bars = (int) v[loop], many = bars * 16; const double at = t.ppq * 4.0; const float a = v[tap] / 100.0f, w = v[room] / 100.0f; float light[kToys] {};
        for (int k = 0; k < waiting.count; ++k) { const int note = waiting.on[k].note, toy = toyOf (note); const int up = toy == 7 && note % 12 != 11 ? note - 61 : (note / 12 - 5) * 12; start (v, toy, (float) juce::jlimit (-24, 24, up), waiting.on[k].vel); if (t.playing) keep (toy, at, many, v[tidy] > 0.5f); } waiting.count = 0;
        for (int k = 0; k < kToys; ++k) { const int c = clicks[(size_t) k].load(); if (c != seen[k]) { seen[k] = c; start (v, k, 0, 0.9f); if (t.playing) keep (k, at, many, v[tidy] > 0.5f); } }
        for (int i = 0; i < n; ++i)
        {
            if (many > 0 && t.playing) { const auto k = floorTo (at + t.beatsPerSample * 4.0 * i); if (k != last) { last = k; const int q = modTo (k, many); const int on = steps[(size_t) q].load(); for (int z = 0; z < kToys; ++z) if ((on >> z & 1) != 0 && fresh[z] != k) start (v, z, 0, 0.8f); shown.store (q, std::memory_order_relaxed); } }
            float y[2] {}; for (auto& h : hand) if (h.on) { const float s = play (h) * h.vel; y[0] += s * std::min (1.0f, 1.0f - h.pan); y[1] += s * std::min (1.0f, 1.0f + h.pan); light[h.toy] = std::max (light[h.toy], h.t < 0.25f ? 1.0f - 4.0f * h.t : 0.0f); }
            for (int c = 0; c < 2; ++c) { if ((i & 31) == 0) soft[c].set (sr, 18000.0f * std::pow (0.2f, a), 0.7f); y[c] = lerp (y[c], soft[c].lowpass (y[c]) * 0.7f, std::min (1.0f, a * 5.0f)); } float p, q; rm.process (y[0] * w, y[1] * w, 1.1f, 0.45f, 0.6f, p, q); l[i] = softCeiling (y[0] + p); r[i] = softCeiling (y[1] + q);
        }
        if (! t.playing || many == 0) { last = -1; shown.store (-1, std::memory_order_relaxed); } for (int k = 0; k < kToys; ++k) glow[(size_t) k].store (std::max (light[k], glow[(size_t) k].load() - (float) n / (float) sr * 5.0f), std::memory_order_relaxed);
    }
    void save (juce::ValueTree& t) override { juce::String s; for (auto& q : steps) s << q.load() << ","; t.setProperty ("clicks", s, nullptr); }
    void load (const juce::ValueTree& t) override { const auto s = juce::StringArray::fromTokens (t["clicks"].toString(), ",", ""); if (s.size() >= kSteps) for (int k = 0; k < kSteps; ++k) steps[(size_t) k] = s[k].getIntValue() & 255; }
    void surprise (juce::Random& g) override { wipe(); for (int k = 0; k < kSteps; ++k) for (int z = 0; z < kToys; ++z) if (g.nextFloat() < (k % 4 == 0 ? 0.16f : 0.07f)) steps[(size_t) k] = steps[(size_t) k] | 1 << z; }
    std::unique_ptr<juce::Component> createExtra (FxProcessor& p) override { return std::make_unique<Desk> (*this, p); }
    std::array<std::atomic<int>, kSteps> steps {}; std::atomic<int> shown { -1 }; std::array<std::atomic<float>, kToys> glow {};
private:
    struct Hand { bool on = false; int toy = 0; float t = 0, vel = 1, up = 1, len = 1, pan = 0, body = 0, snap = 1, next = 0, gap = 0, amp = 0, tone = 0, ph[3] {}, hz = 1000, decay = 0; int count = 0; Filter f, g; };
    void keep (int toy, double at, int many, bool grid) { if (many <= 0) return; const auto k = grid ? (juce::int64) std::llround (at) : floorTo (at); auto& s = steps[(size_t) modTo (k, many)]; s = s.load() | 1 << toy; fresh[toy] = k; }
    void start (const float* v, int toy, float semis, float vel)
    {
        auto* h = &hand[0]; for (auto& q : hand) { if (! q.on) { h = &q; break; } if (q.t > h->t) h = &q; } const auto k = (juce::uint32) ++hits; const float odd = v[never] / 100.0f; auto away = [&] (juce::uint32 z) { return (dice (k, z) * 2.0f - 1.0f) * odd; };
        *h = {}; h->on = true; h->toy = toy; h->vel = vel * (1.0f + 0.35f * away (1)); h->up = std::exp2 ((v[pitch] + semis + 4.0f * away (2)) / 12.0f); h->len = 0.35f * std::pow (7.0f, v[size] / 100.0f) * (1.0f + 0.4f * away (3)); h->pan = 0.35f * away (4); h->body = v[feel] / 100.0f; h->snap = 0.5f + 0.9f * v[feel] / 100.0f; h->amp = 0;
    }
    void tick (Hand& h, float amp, float hz, float decay) { h.amp = amp; h.tone = amp; h.hz = hz * h.up; h.decay = std::exp (-1.0f / ((float) sr * decay)); ++h.count; h.f.set (sr, juce::jlimit (60.0f, 15000.0f, hz * 1.4f * h.up), 1.4f); }
    float play (Hand& h)
    {
        const float dt = 1.0f / (float) sr, t = h.t; h.t += dt; float o = 0; auto sine = [&] (int k, float hz) { h.ph[k] = wrapF (h.ph[k] + std::min (hz, (float) sr * 0.4f) * dt); return std::sin (kTau * h.ph[k]); }; auto due = [&] { if (t < h.next) return false; h.next += h.gap; return true; }; float end = 0.5f * h.len;
        switch (h.toy)
        {
            case 0: { const float second = 0.03f + 0.05f * h.len; if (h.count == 0) tick (h, 1, 2300, 0.0035f); else if (h.count == 1 && t > second) tick (h, 0.75f, 3100, 0.003f); end = second + 0.12f; o = h.f.bandpass (noise.next()) * h.amp * 2.2f * h.snap + h.tone * (0.55f * sine (0, h.hz) + h.body * 0.9f * sine (1, h.hz * 0.17f)); h.amp *= h.decay; h.tone *= h.decay; break; }
            case 1: { const float d = 0.075f * h.len, x = t / d, e = std::exp (-3.0f * x) * std::min (1.0f, t * 900.0f); end = d * 3; o = e * (1.15f * sine (0, h.up * (330.0f + 1000.0f * std::min (1.5f, x * x * 0.8f + x * 0.4f))) + h.body * 0.5f * sine (1, h.up * 190.0f)) + (t < 0.004f ? noise.next() * 0.5f * h.snap * (1.0f - t * 250.0f) : 0.0f); break; }
            case 2: { const float all = 1.6f * h.len, x = std::min (1.0f, t / all); h.gap = (0.022f + 0.11f * x * x); end = all; if (due()) tick (h, 0.75f * (1.0f - 0.6f * x) * (h.count % 3 == 0 ? 1.0f : 0.65f), 2700 - 500 * x, 0.0025f); h.g.set (sr, h.up * (900.0f - 500.0f * x), 2.0f); o = h.f.bandpass (noise.next()) * h.amp * 2.0f * h.snap + h.tone * 0.4f * sine (0, h.hz) + h.g.bandpass (noise.next()) * 0.16f * (1.0f - x) * h.body * (0.6f + 0.4f * std::sin (kTau * t / h.gap)); h.amp *= h.decay; h.tone *= h.decay; break; }
            case 3: { const float all = 0.24f * h.len + 0.05f, x = std::min (1.0f, t / all); h.gap = 0.011f - 0.0065f * x; end = all + 0.08f; if (x < 1.0f && due()) tick (h, 0.5f + 0.5f * x, 1200 + 3600 * x, 0.0022f); o = h.f.bandpass (noise.next()) * h.amp * 2.6f * h.snap + h.tone * (0.3f + 0.4f * h.body) * sine (0, h.hz * 0.5f); h.amp *= h.decay; h.tone *= h.decay; break; }
            case 4: { const float all = 0.26f * h.len + 0.05f; end = all + 0.05f; if (t < all && noise.next01() < dt * 420.0f) tick (h, (0.35f + 0.65f * noise.next01()) * (1.0f - t / all * 0.6f), 700 + 3800 * noise.next01() * noise.next01(), 0.0012f + 0.004f * noise.next01()); o = h.f.bandpass (noise.next()) * h.amp * 3.2f * h.snap + h.tone * h.body * 0.7f * sine (0, h.hz * 0.18f); h.amp *= h.decay; h.tone *= h.decay; break; }
            case 5: { if (h.count == 0) h.gap = 0.19f * h.len; end = 1.3f * h.len; if (h.count < 9 && due()) { tick (h, std::pow (0.66f, (float) h.count), 2650, 0.022f); h.gap *= 0.7f; } o = h.tone * (0.6f * sine (0, h.hz) + 0.35f * sine (1, h.hz * 2.71f) + h.body * 0.5f * sine (2, h.hz * 0.13f)) + h.f.bandpass (noise.next()) * h.amp * h.amp * 0.8f * h.snap; h.amp *= h.decay * h.decay; h.tone *= h.decay; break; }
            case 6: { const float d = 0.2f * h.len + 0.05f, x = std::min (1.0f, t / d), e = std::sin (kPi * std::pow (x, 0.6f)); end = d; h.f.set (sr, h.up * (280.0f + 900.0f * std::sin (kPi * std::pow (x, 1.4f))), 5.0f); h.g.set (sr, h.up * (700.0f + 1500.0f * x), 6.0f); const float wet = noise.next() * (noise.next01() < 0.25f + 0.3f * x ? 1.6f : 0.25f); o = e * (h.f.bandpass (wet) * 1.5f + h.g.bandpass (wet) * 0.7f * h.snap + h.body * 0.35f * sine (0, h.up * (95.0f + 60.0f * x))); break; }
            default: { if (h.count == 0) { tick (h, 1, 390, 0.035f * h.len); h.g.set (sr, h.up * 1700.0f, 0.8f); } end = 0.28f * h.len + 0.03f; const float c = std::exp (-t * 420.0f); o = h.tone * (0.95f * sine (0, h.up * 172.0f) * (0.45f + h.body) + 0.5f * sine (1, h.up * 415.0f) * h.tone + 0.25f * sine (2, h.up * 905.0f) * h.tone * h.tone) + h.g.bandpass (noise.next()) * c * 2.4f * h.snap; h.tone *= h.decay; break; }
        }
        if (t > end - 0.004f) o *= clamp01 ((end - t) * 250.0f);
        if (t >= end) h.on = false;
        return o * 0.75f;
    }
    class Desk : public juce::Component, private juce::Timer
    {
    public:
        Desk (StimToy& e, FxProcessor& p) : engine (e), proc (p) { clear.setButtonText ("Clear the loop"); clear.onClick = [this] { engine.wipe(); proc.updateHostDisplay (juce::AudioProcessor::ChangeDetails().withNonParameterStateChanged (true)); }; addAndMakeVisible (clear); startTimerHz (30); }
        void resized() override { clear.setBounds (getWidth() - 154, getHeight() - 34, 150, 32); }
        void paint (juce::Graphics& g) override
        {
            static const int colour[] = { 0, 1, 2, 3, 1, 0, 3, 2 }; const juce::Colour cols[] = { colours::pink, colours::teal, colours::yellow, colours::tealLt };
            for (int k = 0; k < kToys; ++k) { const auto b = spot (k); const float d = engine.glow[(size_t) k].load(); auto q = b.reduced (3).withTrimmedBottom (22); q = q.withSizeKeepingCentre (std::min (q.getWidth(), q.getHeight() * 2.4f), q.getHeight()).reduced (d * 5.0f); g.setColour (colours::ink); g.fillRoundedRectangle (q.translated (0, 5.0f - 4.0f * d), 20); g.setColour (cols[colour[k]].interpolatedWith (colours::paper, 0.45f * d)); g.fillRoundedRectangle (q, 20); g.setColour (colours::ink); g.drawRoundedRectangle (q, 20, 3); picture (g, k, q.reduced (q.getWidth() * 0.27f, q.getHeight() * 0.22f), d); g.setFont (font (13.5f, true)); g.drawFittedText (toyName (k), b.withTop (b.getBottom() - 20).toNearestInt(), juce::Justification::centred, 1, 0.8f); }
            const int many = juce::roundToInt (getControl (proc, "loop")) * 16; const auto row = getLocalBounds().toFloat().removeFromBottom (34).withTrimmedRight (164); g.setFont (font (13.5f)); g.setColour (colours::ink); if (many == 0) { g.drawText ("Click a toy, or play the white keys.", row, juce::Justification::centredLeft); return; }
            const float w = row.getWidth() / (float) many; const int now = engine.shown.load(); for (int k = 0; k < many; ++k) { const int on = juce::countNumberOfBits ((juce::uint32) engine.steps[(size_t) k].load()); const auto c = juce::Rectangle<float> (row.getX() + w * (float) k, row.getY() + 6, w, 22).reduced (1.5f, 0); g.setColour (k == now ? colours::teal : on > 0 ? colours::pink : k % 4 == 0 ? colours::soft.darker (0.12f) : colours::soft); g.fillRoundedRectangle (c, 5); if (on > 1) { g.setColour (colours::paper); g.setFont (font (13, true)); g.drawText (juce::String (on), c, juce::Justification::centred); } }
        }
        void mouseDown (const juce::MouseEvent& e) override { for (int k = 0; k < kToys; ++k) if (spot (k).contains (e.position)) { engine.press (k); proc.updateHostDisplay (juce::AudioProcessor::ChangeDetails().withNonParameterStateChanged (true)); } }
    private:
        juce::Rectangle<float> spot (int k) const { const float w = ((float) getWidth() - 4.0f) / 4.0f, h = ((float) getHeight() - 38.0f) / 2.0f; return { w * (float) (k % 4), h * (float) (k / 4), w, h }; }
        static void picture (juce::Graphics& g, int k, juce::Rectangle<float> r, float d)
        {
            g.setColour (colours::ink); const auto c = r.getCentre(); const float s = std::min (r.getWidth(), r.getHeight()); auto dot = [&] (float x, float y, float w) { g.fillEllipse (juce::Rectangle<float> (w, w).withCentre ({ x, y })); };
            switch (k)
            {
                case 0: g.drawRoundedRectangle (r.withSizeKeepingCentre (s * 1.5f, s * 0.7f), s * 0.35f, 3); dot (c.x + (d > 0.4f ? s * 0.35f : -s * 0.35f), c.y, s * 0.45f); break;
                case 1: for (int q = 0; q < 6; ++q) dot (c.x + (float) (q % 3 - 1) * s * 0.55f, c.y + (q < 3 ? -0.27f : 0.27f) * s, q == 1 && d > 0.2f ? s * 0.12f : s * 0.36f); break;
                case 2: for (int q = 0; q < 3; ++q) { const float a = kTau * ((float) q / 3.0f + (calm::on() ? 0.0f : d * 1.5f)); g.drawLine (c.x, c.y, c.x + std::sin (a) * s * 0.45f, c.y - std::cos (a) * s * 0.45f, 5); dot (c.x + std::sin (a) * s * 0.45f, c.y - std::cos (a) * s * 0.45f, s * 0.34f); } break;
                case 3: { juce::Path p; p.startNewSubPath (c.x - s * 0.8f, c.y); for (int q = 1; q < 12; ++q) p.lineTo (c.x - s * 0.8f + s * 1.6f * (float) q / 11.0f, c.y + (q & 1 ? -0.2f : 0.2f) * s); g.strokePath (p, juce::PathStrokeType (3)); break; }
                case 4: for (int q = 0; q < 7; ++q) dot (c.x + (dice ((juce::uint32) q, 1) - 0.5f) * s * 1.5f, c.y + (dice ((juce::uint32) q, 2) - 0.5f) * s * 0.9f, s * (0.12f + 0.2f * dice ((juce::uint32) q, 3))); break;
                case 5: dot (c.x, c.y - s * 0.12f - d * s * 0.25f, s * 0.5f); g.drawLine (c.x - s * 0.7f, c.y + s * 0.42f, c.x + s * 0.7f, c.y + s * 0.42f, 3); break;
                case 6: g.fillEllipse (r.withSizeKeepingCentre (s * (1.1f + 0.5f * d), s * (0.75f - 0.4f * d))); break;
                default: g.drawRoundedRectangle (r.withSizeKeepingCentre (s * 0.95f, s * 0.95f), 7, 3); g.drawRoundedRectangle (r.withSizeKeepingCentre (s * 0.6f, s * 0.55f).translated (0, d * 4.0f - 2.0f), 5, 3); break;
            }
        }
        void timerCallback() override { repaint(); }
        StimToy& engine; FxProcessor& proc; juce::TextButton clear;
    };
    std::array<Hand, 14> hand; Room rm; Filter soft[2]; Noise noise; Waiting waiting; int hits = 0, seen[kToys] {}; juce::int64 last = -1, fresh[kToys] { -9, -9, -9, -9, -9, -9, -9, -9 }; std::array<std::atomic<int>, kToys> clicks {};
};
} // namespace msg::fx
