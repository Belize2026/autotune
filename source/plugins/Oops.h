#pragma once
#include "fx/More.h"

namespace msg::fx
{
// Always recording, so the best take is never lost.
class Oops : public Engine
{
public:
    enum { yours, back, loud, tidy };
    static constexpr double kKeep = 120.0;      // seconds it remembers
    static constexpr int kBars = 600;           // columns in the picture

    static const Info& info()
    {
        static const Info i {
            "Oops", "Forgot to press record? It remembers the last 2 minutes, always. Drag the part you want into your song.",
            {
                { "yours", "My sound", "How loud your sound is while it listens.", 0, 100, 100, "%" },
                { "back", "Hear it volume", "How loud the part is when you press Hear it.", 0, 100, 80, "%" },
                onOff ("loud", "Make it loud", "Turns quiet takes up to full volume when you drag them out.", false),
                onOff ("tidy", "Cut the silence", "Takes away silence at the start and the end. Leave it off to stay in time.", false),
            },
            {
                { "Always Listening", "Changes nothing. Just remembers.", {} },
                { "Quiet Singer", "Makes your takes loud when you drag them.", { { "loud", 1 } } },
                { "Voice Memo", "Loud and with no silence.", { { "loud", 1 }, { "tidy", 1 } } },
                { "Quiet Catcher", "Turns you down while it listens.", { { "yours", 25 } } },
            }, { "Controls" }, false, 0, 296, 0, false };
        return i;
    }
    void prepare (double rate) override
    {
        const auto n = (size_t) (rate * kKeep); if (ring[0].size() != n) { for (auto& q : ring) { std::vector<std::atomic<float>> f (n); q.swap (f); } count = 0; ringRate = rate; playFrom = 0; endAt = 0; endBeat = 0; for (auto& p : peaks) p = 0; hearing = false; } quiet = 0;
    }
    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        if (ring[0].empty()) return;
        const auto size = (juce::int64) ring[0].size(); auto c = count.load (std::memory_order_relaxed); const float me = v[yours] / 100.0f, bk = v[back] / 100.0f; bpm.store (t.bpm, std::memory_order_relaxed);
        if (t.playing && ! was) playFrom.store (c, std::memory_order_relaxed);
        was = t.playing; const auto per = size / kBars;
        for (int i = 0; i < n; ++i)
        {
            const float m = std::max (std::abs (l[i]), std::abs (r[i])); quiet = m > 1.0e-4f ? 0 : quiet + 1;
            if (t.playing || quiet < (int) (sr * 2.0))        // when nothing happens it waits, so old ideas stay longer
            {
                const auto at = (size_t) (c % size); ring[0][at].store (l[i], std::memory_order_relaxed); ring[1][at].store (r[i], std::memory_order_relaxed); const auto col = (size_t) ((c / per) % kBars); if (c % per == 0) peaks[col].store (0, std::memory_order_relaxed); if (m > peaks[col].load (std::memory_order_relaxed)) peaks[col].store (m, std::memory_order_relaxed); ++c;
            }
            l[i] *= me; r[i] *= me;
            if (hearing.load (std::memory_order_relaxed)) { const auto a = hearAt.load (std::memory_order_relaxed), z = hearTo.load (std::memory_order_relaxed); if (a >= z || a < c - size) hearing = false; else { const auto q = (size_t) (a % size); const float g = bk * std::min (1.0f, (float) std::min (a - hearFrom.load (std::memory_order_relaxed), z - a) / 200.0f); l[i] += ring[0][q].load (std::memory_order_relaxed) * g; r[i] += ring[1][q].load (std::memory_order_relaxed) * g; hearAt.store (a + 1, std::memory_order_relaxed); } }
        }
        count.store (c, std::memory_order_release); if (t.playing) { endAt.store (c, std::memory_order_relaxed); endBeat.store (t.ppq + t.beatsPerSample * n, std::memory_order_relaxed); }
    }
    struct Part { juce::int64 from = 0, to = 0; bool ok() const { return to - from > 200; } };
    Part whole() const { const auto c = count.load (std::memory_order_acquire); return { std::max ((juce::int64) 0, c - (juce::int64) ring[0].size() + 4096), c }; }
    // The last whole bars, cut exactly on the beat.
    Part lastBars (int bars) const
    {
        const auto w = whole(); const double beat = 60.0 / bpm.load() * ringRate; auto end = w.to; if (endAt.load() > 0) { const double b = endBeat.load(), over = b - std::floor (b / 4.0 + 1.0e-6) * 4.0; end = endAt.load() - (juce::int64) std::round (std::max (0.0, over) * beat); } return { std::max (w.from, end - (juce::int64) std::round (bars * 4 * beat)), std::max (w.from, end) };
    }
    Part sincePlay() const { const auto w = whole(); return { std::max (w.from, playFrom.load()), std::max (w.from, std::max (endAt.load(), playFrom.load())) }; }
    juce::AudioBuffer<float> cut (Part p, bool makeLoud, bool noSilence) const
    {
        juce::AudioBuffer<float> b (2, 0); if (! p.ok()) return b; const int n = (int) (p.to - p.from); b.setSize (2, n); const auto size = (juce::int64) ring[0].size(); for (int c = 0; c < 2; ++c) for (int i = 0; i < n; ++i) b.setSample (c, i, ring[c][(size_t) ((p.from + i) % size)].load (std::memory_order_relaxed));
        const float peak = b.getMagnitude (0, n); if (noSilence && peak > 1.0e-4f) { auto on = [&] (int i) { return std::max (std::abs (b.getSample (0, i)), std::abs (b.getSample (1, i))) > std::max (0.0008f, peak * 0.01f); }; int a = 0, z = n - 1; while (a < z && ! on (a)) ++a; while (z > a && ! on (z)) --z; a = std::max (0, a - (int) (ringRate * 0.02)); z = std::min (n - 1, z + (int) (ringRate * 0.15)); juce::AudioBuffer<float> o (2, z - a + 1); for (int c = 0; c < 2; ++c) o.copyFrom (c, 0, b, c, a, z - a + 1); b = std::move (o); }
        if (makeLoud && peak > 1.0e-4f) b.applyGain (0.89f / peak);
        const int m = b.getNumSamples(), f = std::min (m / 2, 64); b.applyGainRamp (0, f, 0, 1); b.applyGainRamp (m - f, f, 1, 0); return b;
    }
    void hear (Part p) { hearing = false; if (! p.ok()) return; hearFrom = p.from; hearTo = p.to; hearAt = p.from; hearing = true; }
    std::unique_ptr<juce::Component> createExtra (FxProcessor& p) override { return std::make_unique<Panel> (*this, p); }
    std::atomic<juce::int64> count { 0 }, playFrom { 0 }, endAt { 0 }, hearFrom { 0 }, hearTo { 0 }, hearAt { 0 }; std::atomic<double> bpm { 120 }, endBeat { 0 }; std::atomic<bool> hearing { false }; double ringRate = 44100; std::array<std::atomic<float>, kBars> peaks {};
private:
    class Panel : public juce::Component, private juce::Timer
    {
    public:
        Panel (Oops& e, FxProcessor& p) : engine (e), proc (p)
        {
            auto add = [&] (const char* name, const char* help, std::function<Part()> part) { auto* b = drags.add (new DragButton (name, help, [this, part, name = juce::String (name)] { const auto q = part(); chosen = q; const auto a = engine.cut (q, getControl (proc, "loud") > 0.5f, getControl (proc, "tidy") > 0.5f); if (a.getNumSamples() == 0) return juce::File(); return writeWavFile (a, engine.ringRate, dragFile ("Oops " + name + " " + juce::Time::getCurrentTime().formatted ("%H-%M-%S") + ".wav")); })); addAndMakeVisible (b); };
            add ("Last 4 bars", "The last 4 whole bars.", [&e] { return e.lastBars (4); }); add ("Last 8 bars", "The last 8 whole bars.", [&e] { return e.lastBars (8); }); add ("Last 16 bars", "The last 16 whole bars.", [&e] { return e.lastBars (16); }); add ("Since play", "Everything since you last pressed play.", [&e] { return e.sincePlay(); }); add ("My part", "The yellow part. Drag across the picture to choose it.", [this] { return chosen; });
            listen.setTooltip ("Plays the yellow part."); listen.onClick = [this] { if (engine.hearing) engine.hearing = false; else engine.hear (chosen); }; addAndMakeVisible (listen); startTimerHz (20);
        }
        void resized() override { auto r = getLocalBounds().withTrimmedRight (4); layRow (r.removeFromBottom (38), { drags[0], drags[1], drags[2], drags[3], drags[4], &listen }, 8); r.removeFromBottom (8); area = r; }
        void paint (juce::Graphics& g) override
        {
            const auto b = area.toFloat().reduced (1.5f); g.setColour (colours::soft); g.fillRoundedRectangle (b, 12); const auto c = engine.count.load(), size = size_(); const float w = in().getWidth(), col = w / (float) kBars; auto xOf = [&] (juce::int64 q) { return in().getRight() - w * (float) (c - q) / (float) size; };
            if (chosen.ok()) { const float x0 = std::max (in().getX(), xOf (chosen.from)), x1 = std::max (in().getX(), xOf (chosen.to)); g.setColour (colours::yellow); g.fillRect (x0, in().getY(), std::max (0.0f, x1 - x0), in().getHeight()); }
            g.setColour (colours::pink); const auto per = size / kBars, last = c / per; for (int k = 0; k < kBars; ++k) { const auto q = last - k; if (q < 0) break; const float h = std::max (1.0f, std::min (1.0f, engine.peaks[(size_t) (q % kBars)].load()) * in().getHeight() * 0.5f); g.fillRect (in().getRight() - col * (float) (k + 1), in().getCentreY() - h, std::max (1.0f, col - 0.3f), h * 2); }
            if (engine.hearing) { g.setColour (colours::ink); g.fillRect (xOf (engine.hearAt.load()) - 1.5f, in().getY(), 3.0f, in().getHeight()); }
            g.setColour (colours::ink); g.drawRoundedRectangle (b, 12, 2.5f); g.setFont (font (15, true)); const int s = (int) std::min (kKeep, (double) c / engine.ringRate); g.drawText (c == 0 ? juce::String ("Make a sound. I am listening.") : "I remember the last " + juce::String (s / 60) + ":" + juce::String (s % 60).paddedLeft ('0', 2), area.reduced (14, 6).removeFromTop (20), juce::Justification::left); g.drawText ("now", area.reduced (14, 6).removeFromTop (20), juce::Justification::right);
        }
        void mouseDown (const juce::MouseEvent& e) override { start = at (e.x); chosen = {}; repaint(); }
        void mouseDrag (const juce::MouseEvent& e) override { const auto q = at (e.x), low = engine.whole().from; chosen = { std::max (low, std::min (start, q)), std::max (low, std::max (start, q)) }; repaint(); }
    private:
        juce::int64 size_() const { return std::max ((juce::int64) kBars, (juce::int64) engine.ring[0].size()); }
        juce::Rectangle<float> in() const { return area.toFloat().reduced (12, 8).withTrimmedTop (18); }
        juce::int64 at (int x) const { const auto c = engine.count.load(); return juce::jlimit ((juce::int64) 0, c, c - (juce::int64) ((double) (in().getRight() - (float) x) / (double) in().getWidth() * (double) size_())); }
        void timerCallback() override { listen.setButtonText (engine.hearing ? "Stop" : "Hear it"); repaint(); }
        Oops& engine; FxProcessor& proc; juce::OwnedArray<DragButton> drags; juce::TextButton listen { "Hear it" }; juce::Rectangle<int> area; Part chosen; juce::int64 start = 0;
    };
    std::vector<std::atomic<float>> ring[2]; int quiet = 0; bool was = false;
};
} // namespace msg::fx
