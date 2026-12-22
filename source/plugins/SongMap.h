#pragma once
#include "fx/Rack.h"

namespace msg::fx
{
// A plan for the whole song. It shows where you are, and makes the big moments big.
class SongMap : public Engine
{
public:
    enum { drama, gap, rise, noise_, boom, soft, tail };
    static constexpr int kMost = 16;
    enum Kind { intro, verse, build, drop, rest, outro };

    static const Info& info()
    {
        static const Info i {
            "Song Map", "Turns a loop into a song. Pick a plan, put this last on your master, and it shows what comes next and makes every drop hit.",
            {
                { "drama", "Drama", "How big the changes are. At 0 it is only a map.", 0, 100, 60, "%" },
                choice ("gap", "Hole before a drop", "Silence just before the drop. It makes the drop feel huge.", { "None", "Half a beat", "1 beat", "2 beats" }, 2),
                { "rise", "Thin builds", "Takes the bass away slowly during a build.", 0, 100, 60 },
                { "noise", "Rising wind", "Noise that grows during a build.", 0, 100, 35, "", {}, 1 },
                { "boom", "Boom", "A crash and a low hit when the drop starts.", 0, 100, 45 },
                { "soft", "Muffled intro", "The song starts behind a door and comes closer.", 0, 100, 40 },
                { "tail", "Fade the end", "Fades out during the outro.", 0, 100, 70, "", {}, 1 },
            },
            {
                { "Hyperpop, 2 minutes", "Short, loud, two drops.", {} },
                { "Ravecore", "Long builds.", { { "rise", 85 }, { "noise", 60 }, { "boom", 65 } } },
                { "Scenecore", "Verse, chorus, breakdown.", { { "gap", 1 }, { "noise", 15 } } },
                { "Rap", "Hook first.", { { "gap", 2 }, { "rise", 25 }, { "noise", 0 }, { "boom", 25 } } },
                { "Pop Song", "The classic plan.", { { "gap", 1 }, { "rise", 40 }, { "noise", 20 } } },
                { "One Minute Song", "For TikTok. The drop comes fast.", { { "gap", 2 }, { "soft", 0 } } },
                { "Only The Map", "Changes no sound.", { { "drama", 0 } } },
            }, { "Map", "Effects" }, false, 0, 268, 0, false };
        return i;
    }
    struct Bit { std::atomic<int> kind { verse }, bars { 8 }; };
    std::array<Bit, kMost> bits; std::atomic<int> count { 0 }; std::atomic<double> beat { 0 }, bpm { 120 }; std::atomic<bool> going { false };
    static const char* name (int k) { static const char* n[] = { "Intro", "Verse", "Build", "Drop", "Break", "Outro" }; return n[juce::jlimit (0, 5, k)]; }
    static const char* tip (int k) { static const char* n[] = { "Show your best sound first. Keep it short.", "Leave space for the voice. Use fewer sounds.", "Add something every 2 bars. Take the kick away at the end.", "Everything plays. This is what people came for.", "Take almost everything out. Let people breathe.", "Take sounds away one by one." }; return n[juce::jlimit (0, 5, k)]; }
    SongMap() { plan (0); }
    void plan (int k)
    {
        static const std::vector<std::pair<int, int>> plans[] = { { { intro, 4 }, { verse, 8 }, { build, 4 }, { drop, 16 }, { verse, 8 }, { build, 4 }, { drop, 16 }, { outro, 4 } }, { { intro, 8 }, { build, 8 }, { drop, 16 }, { rest, 8 }, { build, 16 }, { drop, 32 }, { outro, 8 } }, { { intro, 4 }, { verse, 16 }, { drop, 8 }, { verse, 16 }, { drop, 8 }, { rest, 8 }, { build, 4 }, { drop, 16 }, { outro, 4 } }, { { intro, 2 }, { drop, 8 }, { verse, 16 }, { drop, 8 }, { verse, 16 }, { drop, 8 }, { outro, 4 } }, { { intro, 4 }, { verse, 8 }, { build, 4 }, { drop, 8 }, { verse, 8 }, { build, 4 }, { drop, 8 }, { rest, 8 }, { drop, 16 }, { outro, 4 } }, { { intro, 2 }, { build, 4 }, { drop, 16 }, { rest, 4 }, { drop, 8 }, { outro, 2 } } };
        const auto& p = plans[juce::jlimit (0, 5, k)]; for (size_t q = 0; q < p.size(); ++q) { bits[q].kind = p[q].first; bits[q].bars = p[q].second; } count = (int) p.size();
    }
    void presetChosen (int k) override { if (k < 6) plan (k); }
    struct Place { int bit = -1, bar = 0, bars = 1, next = -1; double in = 0, left = 0; };
    Place find (double b) const { Place p; double at = 0; const int n = count.load (std::memory_order_relaxed); for (int k = 0; k < n; ++k) { const int bars = bits[(size_t) k].bars.load (std::memory_order_relaxed); const double len = bars * 4.0; if (b >= at - 1.0e-7 && b < at + len - 1.0e-7) { p.bit = k; p.in = std::max (0.0, b - at); p.left = len - p.in; p.bars = bars; p.bar = (int) (p.in / 4.0 + 1.0e-7); p.next = k + 1 < n ? bits[(size_t) (k + 1)].kind.load (std::memory_order_relaxed) : -1; return p; } at += len; } return p; }
    int kindOf (int k) const { return k < 0 ? -1 : bits[(size_t) k].kind.load (std::memory_order_relaxed); }
    int allBars() const { int s = 0; for (int k = 0; k < count.load(); ++k) s += bits[(size_t) k].bars.load(); return s; }

    void prepare (double rate) override { thin.prepare (rate); muffle.prepare (rate); rm.prepare (rate); wind = {}; for (auto& f : flt) f.reset(); hole = 1; fade = 1; hit = 99; hitP = 0; last = -2; air = 0; }
    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        beat.store (t.ppq, std::memory_order_relaxed); bpm.store (t.bpm, std::memory_order_relaxed); going.store (t.playing, std::memory_order_relaxed); const float d = v[drama] / 100.0f; static const double gaps[] = { 0, 0.5, 1, 2 }; const double g = gaps[(int) v[gap]]; const auto p = t.playing ? find (t.ppq) : Place(); const int kind = kindOf (p.bit); const float part = p.bit < 0 ? 0.0f : (float) (p.in / (p.bars * 4.0));
        thin.process (l, r, n, AnyEffect::thin, kind == build ? d * v[rise] / 100.0f * 0.85f * part : 0.0f, t); muffle.process (l, r, n, AnyEffect::muffle, kind == intro ? d * v[soft] / 100.0f * (1.0f - part) : 0.0f, t);
        if (p.bit != last) { if (kind == drop && last >= -1 && p.in < 0.5) { hit = 0; hitP = 0; } last = t.playing ? p.bit : -2; if (! t.playing) hit = 99; }
        const float windTo = kind == build ? d * v[noise_] / 100.0f * part * part * 0.22f : 0.0f, end = kind == outro ? 1.0f - d * v[tail] / 100.0f * std::pow (part, 1.5f) : 1.0f, bo = d * v[boom] / 100.0f, dt = 1.0f / (float) sr; for (int c = 0; c < 2; ++c) { flt[c].set (sr, 500.0f + 7500.0f * part, 1.6f); flt[c + 2].set (sr, 3500.0f, 0.6f); }
        for (int i = 0; i < n; ++i)
        {
            const double left = p.left - t.beatsPerSample * i; const bool shut = p.bit >= 0 && p.next == drop && kind != drop && left <= g && left * 60.0 / t.bpm > 0.0015; hole += ((shut ? 1.0f - std::min (1.0f, d * 2.5f) : 1.0f) - hole) * (shut ? 0.004f : 0.03f); fade += (end - fade) * 0.001f; air += (windTo - air) * 0.001f;
            float a = l[i] * hole * fade, b = r[i] * hole * fade; if (air > 1.0e-5f) { a += flt[0].bandpass (wind.next()) * air * hole; b += flt[1].bandpass (wind.next()) * air * hole; }
            if (hit < 4.0f) { const float e = std::exp (-hit * 2.2f), hz = 38.0f + 90.0f * std::exp (-hit * 16.0f); hitP = wrapF (hitP + hz * dt); const float low = std::sin (kTau * hitP) * std::exp (-hit * 3.0f) * bo * 0.5f, up = std::min (1.0f, hit * 500.0f); a += low * up + flt[2].highpass (wind.next()) * e * bo * 0.16f * up; b += low * up + flt[3].highpass (wind.next()) * e * bo * 0.16f * up; hit += dt; a = softCeiling (a); b = softCeiling (b); } l[i] = a; r[i] = b;
        }
    }
    void save (juce::ValueTree& t) override { juce::String o; for (int k = 0; k < count.load(); ++k) o << bits[(size_t) k].kind.load() << "," << bits[(size_t) k].bars.load() << ";"; t.setProperty ("map", o, nullptr); }
    void load (const juce::ValueTree& t) override { if (! t.hasProperty ("map")) return; const auto a = juce::StringArray::fromTokens (t["map"].toString(), ";", ""); int n = 0; for (auto& q : a) if (q.containsChar (',') && n < kMost) { bits[(size_t) n].kind = juce::jlimit (0, 5, q.upToFirstOccurrenceOf (",", false, false).getIntValue()); bits[(size_t) n].bars = juce::jlimit (1, 64, q.fromFirstOccurrenceOf (",", false, false).getIntValue()); ++n; } if (n > 0) count = n; }
    std::unique_ptr<juce::Component> createExtra (FxProcessor&) override { return std::make_unique<Panel> (*this); }
private:
    class Panel : public juce::Component, private juce::Timer
    {
    public:
        explicit Panel (SongMap& e) : engine (e)
        {
            auto set = [this] (juce::TextButton& b, const char* help, std::function<void()> f) { b.setTooltip (help); b.onClick = [this, f] { f(); picked = juce::jlimit (0, engine.count.load() - 1, picked); repaint(); }; addAndMakeVisible (b); };
            set (type, "Changes what the yellow part is.", [this] { auto& k = engine.bits[(size_t) picked].kind; k = (k + 1) % 6; }); set (more, "Makes the yellow part longer.", [this] { auto& b = engine.bits[(size_t) picked].bars; b = std::min (64, b + (b >= 4 ? 4 : 2)); }); set (less, "Makes the yellow part shorter.", [this] { auto& b = engine.bits[(size_t) picked].bars; b = std::max (2, b - (b > 4 ? 4 : 2)); });
            set (plus, "Adds a new part after the yellow one.", [this] { const int n = engine.count; if (n >= kMost) return; for (int k = n; k > picked + 1; --k) { engine.bits[(size_t) k].kind = engine.bits[(size_t) (k - 1)].kind.load(); engine.bits[(size_t) k].bars = engine.bits[(size_t) (k - 1)].bars.load(); } engine.bits[(size_t) (picked + 1)].kind = verse; engine.bits[(size_t) (picked + 1)].bars = 8; engine.count = n + 1; ++picked; });
            set (away, "Takes the yellow part away.", [this] { const int n = engine.count; if (n <= 1) return; for (int k = picked; k + 1 < n; ++k) { engine.bits[(size_t) k].kind = engine.bits[(size_t) (k + 1)].kind.load(); engine.bits[(size_t) k].bars = engine.bits[(size_t) (k + 1)].bars.load(); } engine.count = n - 1; }); startTimerHz (20);
        }
        void resized() override { auto r = getLocalBounds().withTrimmedRight (4); layRow (r.removeFromBottom (34), { &type, &less, &more, &plus, &away }, 8); r.removeFromBottom (8); area = r; }
        void paint (juce::Graphics& g) override
        {
            const auto p = engine.going ? engine.find (engine.beat.load()) : Place(); auto top = area.withHeight (area.getHeight() - 92); g.setColour (colours::ink); g.setFont (font (25, true)); const int n = engine.count, bars = engine.allBars(), s = (int) (bars * 240.0 / engine.bpm.load());
            if (p.bit >= 0) { const int left = (int) std::ceil (p.left / 4.0 - 1.0e-6); g.drawText (juce::String (name (engine.kindOf (p.bit))) + ", bar " + juce::String (p.bar + 1) + " of " + juce::String (p.bars), top.removeFromTop (34), juce::Justification::left); g.setFont (font (18, true)); g.setColour (left <= 1 ? colours::pink : colours::ink); g.drawText (p.next < 0 ? juce::String ("The end in ") + juce::String (left) + (left == 1 ? " bar" : " bars") : juce::String (name (p.next)) + " in " + juce::String (left) + (left == 1 ? " bar" : " bars"), top.removeFromTop (26), juce::Justification::left); g.setColour (colours::ink); g.setFont (font (14.5f)); g.drawText (tip (engine.kindOf (p.bit)), top.removeFromTop (22), juce::Justification::left); }
            else { g.drawText (juce::String (n) + " parts, " + juce::String (bars) + " bars, " + juce::String (s / 60) + ":" + juce::String (s % 60).paddedLeft ('0', 2), top.removeFromTop (34), juce::Justification::left); g.setFont (font (18, true)); g.drawText (juce::String (name (engine.kindOf (picked))) + ", " + juce::String (engine.bits[(size_t) picked].bars.load()) + " bars", top.removeFromTop (26), juce::Justification::left); g.setFont (font (14.5f)); g.drawText (tip (engine.kindOf (picked)), top.removeFromTop (22), juce::Justification::left); }
            const juce::Colour cs[] = { colours::soft, colours::tealLt, colours::teal, colours::pink, colours::paper, colours::soft }; for (int k = 0; k < n; ++k) { const auto b = box (k); g.setColour (k == picked ? colours::yellow : cs[engine.kindOf (k)]); g.fillRoundedRectangle (b, 9); g.setColour (colours::ink); g.drawRoundedRectangle (b, 9, k == picked ? 3.5f : 2.0f); g.setFont (font (14, true)); g.drawFittedText (name (engine.kindOf (k)), b.reduced (3, 6).removeFromTop (28).toNearestInt(), juce::Justification::centred, 1, 0.6f); g.setFont (font (18, true)); g.drawText (juce::String (engine.bits[(size_t) k].bars.load()), b.reduced (2, 6).removeFromBottom (30), juce::Justification::centred); }
            if (p.bit >= 0) { const auto b = box (p.bit); g.setColour (colours::ink); g.fillRect (b.getX() + b.getWidth() * (float) (p.in / (p.bars * 4.0)) - 2, b.getY() - 5, 4.0f, b.getHeight() + 10); }
        }
        void mouseDown (const juce::MouseEvent& e) override { for (int k = 0; k < engine.count; ++k) if (box (k).contains (e.position)) picked = k; repaint(); }
    private:
        // Long parts are wider, but short ones stay big enough to read.
        juce::Rectangle<float> box (int k) const { float all = 0, at = 0, me = 0; const int n = engine.count; for (int q = 0; q < n; ++q) { const float w = 5.0f + (float) engine.bits[(size_t) q].bars.load(); if (q < k) at += w; if (q == k) me = w; all += w; } const float u = ((float) area.getWidth() - 4) / all; return { (float) area.getX() + 2 + at * u + 2, (float) area.getBottom() - 86, me * u - 4, 80 }; }
        void timerCallback() override { picked = juce::jlimit (0, engine.count.load() - 1, picked); repaint(); }
        SongMap& engine; juce::TextButton type { "Change" }, less { "Shorter" }, more { "Longer" }, plus { "Add" }, away { "Remove" }; juce::Rectangle<int> area; int picked = 0;
    };
    AnyEffect thin, muffle; Room rm; Noise wind; Filter flt[4]; float hole = 1, fade = 1, hit = 99, hitP = 0, air = 0; int last = -2;
};
} // namespace msg::fx
