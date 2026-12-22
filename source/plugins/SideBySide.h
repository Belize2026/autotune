#pragma once
#include "fx/More.h"
#include "msg/AutoEQ.h"

namespace msg::fx
{
// Your song next to the songs you love, at the same loudness.
class SideBySide : public Engine
{
public:
    enum { trim, hear, part, place, equal, mono };
    static constexpr int kSongs = 3, kBands = 5;

    static const Info& info()
    {
        static const Info i {
            "Side By Side", "Put this last on your master and drop in songs you love. Switch between them and yours at the same loudness, and see what is different.",
            {
                { "trim", "Their volume", "A little louder or quieter, if you want.", -12, 12, 0, "dB" },
                choice ("hear", "I hear", "Switch while your song plays. When you export it is always your song.", { "My song", "Song A", "Song B", "Song C" }, 0),
                choice ("part", "Only the", "Compare one part at a time.", { "Whole song", "Bass", "Middle", "Top" }, 0),
                { "place", "They start at", "Where their songs start. Pick the chorus. You can also click on the picture.", 0, 100, 30, "%" },
                onOff ("equal", "Same loudness", "Fair play. Louder always sounds better, so this makes them equal.", true),
                onOff ("mono", "Phone check", "Hear both in mono, like a phone.", false),
            },
            {
                { "My Song", "Drop a song on the picture to start.", {} },
                { "Compare The Bass", "Only the low end.", { { "part", 1 } } },
                { "Compare The Voice", "Only the middle.", { { "part", 2 } } },
                { "Compare The Shine", "Only the top.", { { "part", 3 } } },
                { "Compare On A Phone", "Both in mono.", { { "mono", 1 } } },
            }, { "Controls" }, false, 0, 290, 0, false };
        return i;
    }
    struct Facts { float loud = -70; std::array<float, kBands> bands {}; float width = 0; };
    // How loud, how wide, and how much of each part.
    struct Ear
    {
        void prepare (double rate) { static const float at[4] = { 100, 400, 2000, 7000 }; for (int k = 0; k < 4; ++k) cut[k].set (rate, at[k]); reset(); }
        void reset() { for (auto& c : cut) c.reset(); sum.fill (0); side = mid = 0; n = 0; }
        void push (float l, float r) { float x = 0.5f * (l + r); const float s = 0.5f * (l - r); mid += x * x; side += s * s; for (int k = 0; k < 4; ++k) { float lo, hi; cut[k].process (x, lo, hi); sum[(size_t) k] += lo * lo; x = hi; } sum[4] += x * x; ++n; }
        Facts facts() const { Facts f; const double all = std::max (1.0e-12, sum[0] + sum[1] + sum[2] + sum[3] + sum[4]); for (size_t k = 0; k < kBands; ++k) f.bands[k] = (float) (10.0 * std::log10 (std::max (1.0e-9, sum[k] / all))); f.width = (float) std::sqrt (side / std::max (1.0e-12, mid + side)); return f; }
        Split cut[4]; std::array<double, kBands> sum {}; double mid = 0, side = 0; juce::int64 n = 0;
    };
    static Facts study (const juce::AudioBuffer<float>& b, double rate) { Ear e; e.prepare (rate); msg::LoudnessMeter m; m.prepare (rate); for (int i = 0; i < b.getNumSamples(); ++i) { const float l = b.getSample (0, i), r = b.getSample (1, i); e.push (l, r); m.process (l, r); } auto f = e.facts(); f.loud = m.integrated.load(); return f; }

    SideBySide() { for (int k = 0; k < kSongs; ++k) crates.add (new Crate ("Side By Side", 180.0, [] { return SoundPtr(); })); }
    bool loadSong (int k, const juce::File& f) { if (! crates[k]->loadFile (f)) return false; learn (k); return true; }
    void learn (int k) { const auto s = crates[k]->get(); theirs[k] = s != nullptr ? study (s->audio, Crate::kRate) : Facts(); theirLoud[k] = theirs[k].loud; }
    void prepare (double rate) override { meter.prepare (rate); ear.prepare (rate); for (auto& c : bandCut) for (auto& s : c) s.reset(); heard = 0; pos = -1; fade = 1; playing = 0; was = false; now = 0; partNow = 0; myLoud = -70; }

    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        const Sound* songs[kSongs]; for (int k = 0; k < kSongs; ++k) songs[k] = crates.getUnchecked (k)->use(); if (exporting) { now = 0; fade = 0; return; } if (again.exchange (false)) { meter.reset(); ear.reset(); }
        int want = (int) v[hear]; if (want > 0 && songs[want - 1] == nullptr) want = 0; const float go = 1.0f / (float) (sr * 0.012), mine = meter.integrated.load (std::memory_order_relaxed), step = (float) (Crate::kRate / sr); if (t.playing && ! was) pos = -1; was = t.playing; for (auto& c : bandCut) { c[0].set (sr, 150); c[1].set (sr, 3500); }
        const int wantPart = (int) v[part]; const bool phone = v[mono] > 0.5f; if (std::abs (seen - v[place]) > 1.0e-4f) { seen = v[place]; pos = -1; }
        for (int i = 0; i < n; ++i)
        {
            float a = l[i], b = r[i]; if (std::abs (a) + std::abs (b) > 1.0e-4f) { meter.process (a, b); ear.push (a, b); if (ear.n > (juce::int64) (sr * 20)) { for (auto& s : ear.sum) s *= 0.5; ear.mid *= 0.5; ear.side *= 0.5; ear.n /= 2; } }
            if (want != now || wantPart != partNow) { fade -= go; if (fade <= 0) { fade = 0; now = want; partNow = wantPart; for (auto& c : bandCut) for (auto& s : c) s.reset(); } } else fade = std::min (1.0f, fade + go);
            if (now > 0) { const auto* s = songs[now - 1]; a = b = 0; if (s != nullptr && t.playing) { const int len = s->length(); if (pos < 0 || pos >= len - 4) pos = std::min ((double) len * v[place] / 100.0, (double) len - 8); const float d = std::min (1.0f, (float) (pos - len * v[place] / 100.0 + 1) / 300.0f), g = dbToGain (v[trim] + (v[equal] > 0.5f && mine > -60 && theirLoud[now - 1].load (std::memory_order_relaxed) > -60 ? juce::jlimit (-30.0f, 12.0f, mine - theirLoud[now - 1].load (std::memory_order_relaxed)) : 0.0f)); level += (g - level) * 0.002f; a = s->read (0, pos) * level * std::abs (d); b = s->read (1, pos) * level * std::abs (d); pos += step; } }
            if (partNow > 0) { float* io[2] = { &a, &b }; for (int c = 0; c < 2; ++c) { float lo, rest, mid, hi; bandCut[c][0].process (*io[c], lo, rest); bandCut[c][1].process (rest, mid, hi); *io[c] = partNow == 1 ? lo : partNow == 2 ? mid : hi; } } if (phone) a = b = 0.5f * (a + b);
            const float f = now == want && partNow == wantPart && fade >= 1 ? 1.0f : fade; l[i] = now > 0 ? softCeiling (a * f) : a * f; r[i] = now > 0 ? softCeiling (b * f) : b * f;
        }
        head.store (now > 0 && songs[now - 1] != nullptr ? (float) (pos / songs[now - 1]->length()) : -1.0f, std::memory_order_relaxed); if (++tick >= 40) { tick = 0; const auto f = ear.facts(); for (size_t k = 0; k < kBands; ++k) myBands[k].store (f.bands[k], std::memory_order_relaxed); myWidth.store (f.width, std::memory_order_relaxed); myLoud.store (mine, std::memory_order_relaxed); myTime.store (ear.n / sr, std::memory_order_relaxed); }
    }
    // How much more or less of each part you have, when both songs are equally loud in the middle of the five.
    std::array<float, kBands> gaps (int k) const { std::array<float, kBands> d {}, s; for (size_t q = 0; q < kBands; ++q) d[q] = myBands[q].load() - theirs[k].bands[q]; s = d; std::sort (s.begin(), s.end()); for (auto& x : d) x -= s[kBands / 2]; return d; }
    // What to do about it, in plain words.
    juce::String advice (int k) const
    {
        const auto s = crates[k]->get(); if (s == nullptr) return "Drop a song you love on the picture."; if (myTime.load() < 3.0) return "Play your song for a few seconds."; static const char* names[] = { "deep bass", "warmth", "middle", "bite", "sparkle" }; const auto all = gaps (k); int worst = 0; float most = 0; for (int q = 0; q < kBands; ++q) { const float d = all[(size_t) q]; if (std::abs (d) > std::abs (most)) { most = d; worst = q; } }
        juce::String o; if (std::abs (most) < 2.5f) o = "Very close! Your song has the same balance."; else o << "You have " << (most > 0 ? "more " : "less ") << names[worst] << ". Try " << (most > 0 ? "-" : "+") << juce::String (std::min (6.0f, std::abs (most) * 0.6f), 1) << " dB there."; const float w = myWidth.load() - theirs[k].width; if (w < -0.12f) o << " Theirs is wider."; else if (w > 0.15f) o << " Yours is wider."; const float dl = myLoud.load() - theirs[k].loud; if (dl < -3) o << " Theirs is " << juce::String (juce::roundToInt (-dl)) << " dB louder."; return o;
    }
    void save (juce::ValueTree& t) override { for (int k = 0; k < kSongs; ++k) { juce::ValueTree c ("song" + juce::String (k)); if (crates[k]->get() != nullptr) crates[k]->save (c); t.appendChild (c, nullptr); } }
    void load (const juce::ValueTree& t) override { for (int k = 0; k < kSongs; ++k) { const auto c = t.getChildWithName ("song" + juce::String (k)); if (c.isValid() && c.hasProperty ("sound")) { const auto id = crates[k]->get(); crates[k]->load (c); if (crates[k]->get() != id) learn (k); } else if (t.getNumChildren() > 0 && crates[k]->get() != nullptr) { crates[k]->put (nullptr); learn (k); } } }
    std::unique_ptr<juce::Component> createExtra (FxProcessor& p) override { return std::make_unique<Panel> (*this, p); }
    juce::OwnedArray<Crate> crates; Facts theirs[kSongs]; std::atomic<float> theirLoud[kSongs] { -70, -70, -70 }, myLoud { -70 }, myWidth { 0 }, head { -1 }; std::array<std::atomic<float>, kBands> myBands {}; std::atomic<double> myTime { 0 }; std::atomic<bool> again { false };
private:
    class Panel : public juce::Component, private juce::Timer
    {
    public:
        Panel (SideBySide& e, FxProcessor& p) : engine (e), proc (p)
        {
            static const char* names[] = { "My song", "Song A", "Song B", "Song C" }; for (int k = 0; k < 4; ++k) { auto* b = tabs.add (new juce::TextButton (names[k])); b->setTooltip ("Click to switch."); b->onClick = [this, k] { setControl (proc, "hear", (float) k); if (k > 0) look (k - 1); }; addAndMakeVisible (b); }
            for (int k = 0; k < kSongs; ++k) { auto* v = views.add (new SoundView (*e.crates[k], p, "place")); v->hint = "Drop a song here"; v->onNew = [this, k] { engine.learn (k); setControl (proc, "hear", (float) (k + 1)); }; addChildComponent (v); } redo.setTooltip ("Forgets your song and listens again."); redo.onClick = [&e] { e.again = true; }; addAndMakeVisible (redo); look (0); timerCallback(); startTimerHz (15);
        }
        void resized() override { auto r = getLocalBounds().withTrimmedRight (4); layRow (r.removeFromTop (38), { tabs[0], tabs[1], tabs[2], tabs[3] }, 8); r.removeFromTop (8); for (auto* v : views) v->setBounds (r.withHeight (104)); r.removeFromTop (112); info_ = r; redo.setBounds (r.getRight() - 118, r.getBottom() - 32, 108, 26); }
        void paint (juce::Graphics& g) override
        {
            const auto b = info_.toFloat().reduced (1.5f); g.setColour (colours::paper); g.fillRoundedRectangle (b, 12); g.setColour (colours::ink); g.drawRoundedRectangle (b, 12, 2.5f); g.setFont (font (15, true)); g.drawFittedText (engine.advice (shown), info_.reduced (14, 6).removeFromTop (24), juce::Justification::left, 1, 0.75f);
            if (engine.crates[shown]->get() == nullptr || engine.myTime.load() < 3) return;
            const auto all = engine.gaps (shown); static const char* names[] = { "Deep bass", "Warmth", "Middle", "Bite", "Sparkle" }; const float w = ((float) info_.getWidth() - 150.0f) / kBands, y = (float) info_.getY() + 58;
            for (int k = 0; k < kBands; ++k) { const float d = juce::jlimit (-12.0f, 12.0f, all[(size_t) k]), x = (float) info_.getX() + 14 + w * (float) k; auto lane = juce::Rectangle<float> (x, y - 9, w - 12, 18); g.setColour (colours::soft); g.fillRoundedRectangle (lane, 8); g.setColour (std::abs (d) < 2.5f ? colours::teal : colours::pink); const float h = lane.getWidth() * 0.5f * d / 12.0f; g.fillRoundedRectangle (juce::Rectangle<float>::leftTopRightBottom (lane.getCentreX() + std::min (0.0f, h) - 2, lane.getY(), lane.getCentreX() + std::max (0.0f, h) + 2, lane.getBottom()), 4); g.setColour (colours::ink); g.fillRect (lane.getCentreX() - 1, lane.getY() - 2, 2.0f, 22.0f); g.setFont (font (12.5f, true)); g.drawText (names[k], lane.translated (0, 18), juce::Justification::centred); }
        }
    private:
        void look (int k) { shown = k; for (int q = 0; q < kSongs; ++q) views[q]->setVisible (q == k); repaint(); }
        void timerCallback() override { const int h = (int) getControl (proc, "hear"); for (int k = 0; k < 4; ++k) tabs[k]->setToggleState (k == h, juce::dontSendNotification); if (h > 0 && h - 1 != shown) look (h - 1); views[shown]->heads = { engine.head.load() }; repaint(); }
        SideBySide& engine; FxProcessor& proc; juce::OwnedArray<juce::TextButton> tabs; juce::OwnedArray<SoundView> views; juce::TextButton redo { "Listen again" }; juce::Rectangle<int> info_; int shown = 0;
    };
    msg::LoudnessMeter meter; Ear ear; Split bandCut[2][2]; double pos = -1; float fade = 0, heard = 0, playing = 0, level = 0.5f, seen = -1; int now = 0, partNow = 0, tick = 0; bool was = false;
};
} // namespace msg::fx
