#pragma once
#include "fx/Rack.h"

namespace msg::fx
{
// Your song is open in several tabs, and every tab sounds different. It keeps jumping between them, always on the beat.
class TooManyTabs : public Engine
{
public:
    enum { strong, open_, speed, order, lost, ping };
    static constexpr int kTabs = 8;
    static const Info& info()
    {
        static const Info i {
            "Too Many Tabs", "Your song is open in many tabs and each one sounds different. It jumps between them on the beat. Click a tab to change it.",
            {
                { "strong", "How different", "How strong the effect in each tab is.", 0, 100, 65, "%" },
                { "open", "Tabs open", "How many tabs it jumps between.", 1, kTabs, 5 },
                choice ("speed", "New tab every", "How long it stays before it jumps.", { "1/2 beat", "1 beat", "2 beats", "1 bar" }, 1),
                choice ("order", "Order", "Back to the first is good for a song that people can still follow.", { "One by one", "Random", "Back to the first" }, 1),
                { "lost", "Distracted", "Sometimes it jumps again too soon.", 0, 100, 25 },
                { "ping", "Pings", "A tiny message sound when it jumps.", 0, 100, 0 },
            },
            {
                { "Five Tabs Open", "Jumps on every beat.", {} },
                { "Which One Is Playing", "All of them, very fast.", { { "open", 8 }, { "speed", 0 }, { "lost", 70 }, { "strong", 80 } } },
                { "Always Come Back", "Every second beat is your clean song.", { { "order", 2 }, { "lost", 0 } } },
                { "Message For You", "With pings.", { { "ping", 70 }, { "open", 4 }, { "speed", 2 } } },
                { "One New Tab A Bar", "Slow and tidy.", { { "speed", 3 }, { "order", 0 }, { "lost", 0 }, { "strong", 55 } } },
            }, { "Controls" }, false, 1, 200 };
        return i;
    }
    TooManyTabs() { static const int first[] = { AnyEffect::nothing, AnyEffect::muffle, AnyEffect::crush, AnyEffect::thin, AnyEffect::stutter, AnyEffect::robot, AnyEffect::chorus, AnyEffect::shake }; for (int k = 0; k < kTabs; ++k) kinds[(size_t) k] = first[k]; }
    void prepare (double rate) override { fx.prepare (rate); now = 0; lastStep = -1; pingAt = 1; pingHz = 1000; phase = 0; }
    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        static const double lens[] = { 0.5, 1, 2, 4 }; const double len = lens[(size_t) v[speed]]; const int many = juce::jlimit (1, kTabs, juce::roundToInt (v[open_])); auto k = floorTo (t.ppq / len * 2.0); const auto whole = (juce::uint32) ((k >> 1) & 0xffffff); const bool late = (k & 1) != 0, hop = late && dice (whole, 21) < v[lost] / 100.0f * 0.8f; const auto id = (juce::int64) whole * 2 + (hop ? 1 : 0);
        if (id != lastStep)
        {
            const int was = now, kind = (int) v[order]; if (kind == 0) now = (int) (((juce::int64) whole + (hop ? 1 : 0)) % many); else if (kind == 2) now = ((whole & 1) != 0) != hop && many > 1 ? 1 + (int) (dice (whole, hop ? 5u : 4u) * (float) (many - 1) * 0.999f) : 0; else { now = (int) (dice (whole, hop ? 5u : 4u) * (float) many * 0.999f); if (lastStep >= 0 && now == was) now = (now + 1) % many; }
            if (lastStep >= 0 && now != was) { pingAt = 0; pingHz = 1318.5f * std::exp2 ((float) (now % 5) * 2.0f / 12.0f); } lastStep = id; shown.store (now, std::memory_order_relaxed);
        }
        fx.process (l, r, n, kinds[(size_t) now].load (std::memory_order_relaxed), v[strong] / 100.0f, t); const float p = v[ping] / 100.0f * 0.22f, dt = 1.0f / (float) sr;
        for (int i = 0; i < n; ++i) { float z = 0; if (pingAt < 0.5f) { phase = wrapF (phase + pingHz * (pingAt < 0.07f ? 1.0f : 1.335f) * dt); z = p * std::sin (kTau * phase) * std::exp (-(pingAt < 0.07f ? pingAt : pingAt - 0.07f) * 16.0f) * std::min (1.0f, pingAt * 600.0f); pingAt += dt; } l[i] = softCeiling (l[i] + z); r[i] = softCeiling (r[i] + z); }
    }
    void save (juce::ValueTree& t) override { juce::String s; for (auto& k : kinds) s << k.load() << ","; t.setProperty ("tabs", s, nullptr); }
    void load (const juce::ValueTree& t) override { const auto s = juce::StringArray::fromTokens (t["tabs"].toString(), ",", ""); if (s.size() >= kTabs) for (int k = 0; k < kTabs; ++k) kinds[(size_t) k] = juce::jlimit (0, 10, s[k].getIntValue()); }
    void surprise (juce::Random& r) override { for (int k = 1; k < kTabs; ++k) kinds[(size_t) k] = 1 + r.nextInt (10); }
    std::unique_ptr<juce::Component> createExtra (FxProcessor& p) override { return std::make_unique<Browser> (*this, p); }
    std::array<std::atomic<int>, kTabs> kinds {}; std::atomic<int> shown { 0 };
private:
    class Browser : public juce::Component, private juce::Timer
    {
    public:
        Browser (TooManyTabs& e, FxProcessor& p) : engine (e), proc (p) { startTimerHz (30); }
        void paint (juce::Graphics& g) override
        {
            const auto b = getLocalBounds().toFloat().withTrimmedRight (4).reduced (1.5f); const int now = engine.shown.load(), many = juce::roundToInt (getControl (proc, "open")); const auto page = b.withTrimmedTop (56); const auto names = AnyEffect::names();
            for (int pass = 0; pass < 2; ++pass) for (int k = 0; k < kTabs; ++k) { const bool on = k == now && k < many; if (on != (pass == 1)) continue; auto q = tab (k); juce::Path s; s.addRoundedRectangle (q.getX(), q.getY(), q.getWidth(), q.getHeight() + (on ? 4.0f : 0.0f), 10, 10, true, true, false, false); g.setColour (on ? colours::yellow : k < many ? colours::tealLt : colours::soft); g.fillPath (s); g.setColour (k < many ? colours::ink : colours::mute.withAlpha (0.4f)); g.strokePath (s, juce::PathStrokeType (2.5f)); g.setFont (font (13.5f, true)); g.drawFittedText (k == 0 && engine.kinds[0] == 0 ? "My song" : names[(size_t) engine.kinds[(size_t) k].load()], q.toNearestInt().reduced (5, 2), juce::Justification::centred, 2, 0.8f); }
            g.setColour (colours::yellow); g.fillRoundedRectangle (page, 10); g.setColour (colours::ink); g.drawRoundedRectangle (page, 10, 2.5f); g.setColour (colours::yellow); const auto q = tab (now); g.fillRect (q.getX() + 2, page.getY() - 3, q.getWidth() - 4, 6.0f);
            auto in = page.reduced (18, 12); g.setColour (colours::ink); g.setFont (font (30, true)); g.drawText (now == 0 && engine.kinds[0] == 0 ? "My song" : names[(size_t) engine.kinds[(size_t) now].load()], in.removeFromTop (46), juce::Justification::left); g.setFont (font (15)); g.drawText ("Click a tab to pick what it does.", in, juce::Justification::topLeft);
        }
        void mouseDown (const juce::MouseEvent& e) override
        {
            for (int k = 0; k < kTabs; ++k) if (tab (k).contains (e.position))
            {
                juce::PopupMenu m; const auto names = AnyEffect::names(); for (int q = 0; q < (int) names.size(); ++q) m.addItem (q + 1, names[(size_t) q], true, engine.kinds[(size_t) k] == q);
                m.setLookAndFeel (&getLookAndFeel()); m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(), [safe = juce::Component::SafePointer<Browser> (this), k] (int q) { if (safe != nullptr && q > 0) { safe->engine.kinds[(size_t) k] = q - 1; safe->proc.updateHostDisplay (juce::AudioProcessor::ChangeDetails().withNonParameterStateChanged (true)); } });
            }
        }
    private:
        juce::Rectangle<float> tab (int k) const { const float w = ((float) getWidth() - 18.0f) / (float) kTabs; return { 8.0f + w * (float) k, 6.0f, w - 5.0f, 52.0f }; }
        void timerCallback() override { repaint(); }
        TooManyTabs& engine; FxProcessor& proc;
    };
    AnyEffect fx; int now = 0; juce::int64 lastStep = -1; float pingAt = 1, pingHz = 1000, phase = 0;
};
} // namespace msg::fx
