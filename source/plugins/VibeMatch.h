#pragma once
#include "fx/Parts.h"
#include "fx/Spectrum.h"
#include "master/MasterParams.h"
#include "msg/Theme.h"

namespace msg::fx
{
// Listens to a song you love and gives yours the same balance.
class VibeMatch : public Engine
{
public:
    enum { amount, target, loud, wide, detail, most, listen };
    static constexpr int kBands = 24;
    static float hzOf (int k) { return 32.0f * std::exp2 (0.4f * (float) k); }

    struct Vibe
    {
        std::array<double, kBands> mid {}, side {}; double power = 0.0; int count = 0;
        void clear() { *this = {}; }
        // Loud moments count, silence does not.
        void hear (const SpectrumBox::Bins& a, const SpectrumBox::Bins& b, double rate, double memory)
        {
            const int m = (int) a.size(); const float per = (float) rate / (float) ((m - 1) * 2); std::array<double, kBands> x {}, y {}; double sum = 0.0;
            for (int q = 1; q < m; ++q) { const float hz = per * (float) q; const int k = (int) std::floor (std::log2 (hz / 32.0f) / 0.4f + 0.5f); const double p = std::norm (a[(size_t) q] + b[(size_t) q]) * 0.25, s = std::norm (a[(size_t) q] - b[(size_t) q]) * 0.25; if (hz > 120.0f && hz < 9000.0f) sum += p + s; if (k < 0 || k >= kBands) continue; x[(size_t) k] += p; y[(size_t) k] += s; }
            const double full = (double) (m - 1) * (double) (m - 1); sum /= full; if (sum < 1.0e-6) return; ++count; const double mix_ = std::max (memory, 1.0 / (double) count);
            for (size_t k = 0; k < kBands; ++k) { mid[k] += (x[k] / full - mid[k]) * mix_; side[k] += (y[k] / full - side[k]) * mix_; } power += (sum - power) * mix_;
        }
        float db (int k) const { return (float) (10.0 * std::log10 (mid[(size_t) k] + side[(size_t) k] + 1.0e-10)); }
        float width (int k) const { return (float) std::sqrt ((side[(size_t) k] + 1.0e-10) / (mid[(size_t) k] + 1.0e-10)); }
        float level() const { return (float) (10.0 * std::log10 (power + 1.0e-10)); }
        // The level it will have after these changes.
        float levelAfter (const std::array<float, kBands>& change) const { double a = 1.0e-10, b = 1.0e-10; for (size_t k = 5; k < 21; ++k) { const double p = mid[k] + side[k]; a += p; b += p * std::pow (10.0, change[k] * 0.1); } return level() + (float) (10.0 * std::log10 (b / a)); }
    };

    static const Info& info()
    {
        static std::vector<const char*> names = [] { std::vector<const char*> n { "My dropped song" }; for (auto& g : msg::master::kGenres) n.push_back (g.name); return n; }();
        static const Info i {
            "Vibe Match", "Drop in a song you love. Your song gets the same balance of bass, middle and top, the same width and the same loudness.",
            {
                { "amount", "Match", "How far your song moves towards the other one. About half usually sounds best.", 0, 100, 60, "%" },
                choice ("target", "Match to", "The song you dropped, or the usual balance of a style.", names, 2),
                { "loud", "Loudness", "How much of its loudness you copy.", 0, 100, 0 },
                { "wide", "Width", "How much of its width you copy. Works with a dropped song.", 0, 100, 40 },
                { "detail", "Detail", "Low makes gentle, wide changes. High follows every bump.", 0, 100, 35 },
                { "most", "Biggest change", "It never changes any part more than this.", 1, 15, 6, "dB" },
                choice ("listen", "Listening", "Keep listening while your song plays. Hold it once the loudest part has played.", { "Keep listening", "Hold it here" }, 0),
            },
            {
                { "Hyperpop Balance", "Bright and loud, with no song needed.", {} },
                { "Copy My Song", "Drop a song in the box first.", { { "target", 0 }, { "loud", 50 } } },
                { "Scenecore Balance", "Shiny and big.", { { "target", 3 } } },
                { "Ravecore Balance", "Heavy low end and hard top.", { { "target", 4 } } },
                { "Gentle Nudge", "Small changes only.", { { "amount", 35 }, { "most", 3 }, { "detail", 15 } } },
                { "Full Clone", "As close as it can get.", { { "target", 0 }, { "amount", 100 }, { "loud", 100 }, { "wide", 100 }, { "detail", 80 }, { "most", 12 } } },
            }, { "Controls" }, false, 0, 210, 0, false };
        return i;
    }

    void prepare (double rate) override
    {
        box.prepare (rate, 4); lim.prepare (rate, -0.3f); if (! holding) mine.clear();
        for (auto& g : gain) g = 0.0f;
        for (auto& s : spread) s = 1.0f;
        lift = 0.0f; plan();
    }
    int latency() const override { return box.latency() + lim.latencySamples(); }

    void process (float* l, float* r, int n, const float* v, const Transport&) override
    {
        const juce::SpinLock::ScopedTryLockType guard (lock); holding = v[listen] > 0.5f; if (again.exchange (false)) mine.clear(); if (guard.isLocked()) copyIn();
        const float a = v[amount] / 100.0f, cap = v[most]; const int kind = (int) v[target]; const bool song = kind == 0, known = ! song || theirsNow.count > 0;
        box.process (l, r, n, [&] (SpectrumBox::Bins& x, SpectrumBox::Bins& y)
        {
            if (! holding) mine.hear (x, y, sr, 0.004);
            const bool ready = mine.count > 40 && known; std::array<float, kBands> want {}; float mean = 0.0f, weight = 0.0f;
            if (ready)
            {
                for (int k = 0; k < kBands; ++k) { const float goal = song ? theirsNow.db (k) : genre (kind - 1, hzOf (k)); want[(size_t) k] = goal - mine.db (k); if (k >= 5 && k <= 19) { mean += want[(size_t) k]; weight += 1.0f; } }
                mean /= weight; for (int k = 0; k < kBands; ++k) { auto& w = want[(size_t) k]; w -= mean; if (mine.db (k) < -85.0f) w = std::min (w, 0.0f); }
                for (int pass = 0; pass < (int) std::round (6.0f * (1.0f - v[detail] / 100.0f)); ++pass) { auto old = want; for (int k = 0; k < kBands; ++k) want[(size_t) k] = 0.25f * old[(size_t) std::max (0, k - 1)] + 0.5f * old[(size_t) k] + 0.25f * old[(size_t) std::min (kBands - 1, k + 1)]; }
            }
            for (int k = 0; k < kBands; ++k)
            {
                gain[(size_t) k] += (juce::jlimit (-cap, cap, want[(size_t) k] * a) - gain[(size_t) k]) * 0.03f; shown[(size_t) k].store (gain[(size_t) k], std::memory_order_relaxed);
                const float w = ready && song && hzOf (k) > 140.0f ? std::pow (juce::jlimit (0.4f, 2.5f, theirsNow.width (k) / (mine.width (k) + 0.02f)), a * v[wide] / 100.0f) : 1.0f; spread[(size_t) k] += (w - spread[(size_t) k]) * 0.03f;
            }
            const float louder = ready ? juce::jlimit (-12.0f, 12.0f, (song ? theirsNow.level() : -14.0f) - mine.levelAfter (gain)) * a * v[loud] / 100.0f : 0.0f; lift += (louder - lift) * 0.02f; shownLift.store (lift, std::memory_order_relaxed); heard.store (mine.count, std::memory_order_relaxed);
            for (int k = 0; k < kBands; ++k) seen[(size_t) k].store (mine.db (k) - mine.level(), std::memory_order_relaxed);
            for (size_t q = 1; q < x.size(); ++q) { const auto& p = spot[q]; const float g = std::pow (10.0f, 0.05f * (lerp (gain[(size_t) p.first], gain[(size_t) std::min (kBands - 1, p.first + 1)], p.second) + lift)), w = lerp (spread[(size_t) p.first], spread[(size_t) std::min (kBands - 1, p.first + 1)], p.second); const auto m = 0.5f * (x[q] + y[q]) * g, s = 0.5f * (x[q] - y[q]) * g * w; x[q] = m + s; y[q] = m - s; }
        });
        lim.setCeiling (a < 0.005f ? 40.0f : -0.3f);      // at 0 your song is left alone
        for (int i = 0; i < n; ++i) lim.process (l[i], r[i]);
    }

    static float genre (int g, float hz)
    {
        const auto& t = msg::master::kGenres[(size_t) juce::jlimit (0, (int) msg::master::kGenres.size() - 1, g)].target; const float p = juce::jlimit (0.0f, 8.999f, std::log2 (hz / 31.25f)); const int k = (int) p; return lerp (t[(size_t) k], t[(size_t) k + 1], p - (float) k);
    }
    // Learns a song. Slow, so call it off the sound thread.
    bool learn (const juce::File& f, const std::atomic<bool>& stop)
    {
        juce::AudioBuffer<float> b; if (! readSound (f, b, 48000.0, 420.0)) return false; Vibe w; SpectrumBox x; x.prepare (48000.0, 2); float l[512], r[512];
        for (int s = 0; s + 512 <= b.getNumSamples(); s += 512) { if (stop) return false; std::copy_n (b.getReadPointer (0, s), 512, l); std::copy_n (b.getReadPointer (1, s), 512, r); x.process (l, r, 512, [&] (SpectrumBox::Bins& p, SpectrumBox::Bins& q) { w.hear (p, q, 48000.0, 0.0); }); }
        if (w.count < 4) return false;
        const juce::SpinLock::ScopedLockType g (lock); theirs = w; name = f.getFileNameWithoutExtension(); fresh = true; return true;
    }
    juce::String songName() const { const juce::SpinLock::ScopedLockType g (lock); return name; }
    Vibe songVibe() const { const juce::SpinLock::ScopedLockType g (lock); return theirs; }

    // Only the balance of the song is saved, never the song.
    static void write (juce::ValueTree& t, const Vibe& w, const juce::String& id)
    {
        if (w.count == 0) return;
        juce::StringArray a; for (size_t k = 0; k < kBands; ++k) { a.add (juce::String (w.mid[k], 12)); a.add (juce::String (w.side[k], 12)); }
        t.setProperty (id, a.joinIntoString (" "), nullptr); t.setProperty (id + "power", w.power, nullptr);
    }
    static Vibe read (const juce::ValueTree& t, const juce::String& id)
    {
        const auto a = juce::StringArray::fromTokens (t[id].toString(), " ", ""); Vibe w; if (a.size() != kBands * 2) return w;
        for (int k = 0; k < kBands; ++k) { w.mid[(size_t) k] = juce::jlimit (0.0, 10.0, a[k * 2].getDoubleValue()); w.side[(size_t) k] = juce::jlimit (0.0, 10.0, a[k * 2 + 1].getDoubleValue()); }
        w.power = juce::jlimit (0.0, 10.0, (double) t[id + "power"]); w.count = 100; return w;
    }
    void save (juce::ValueTree& t) override { write (t, songVibe(), "vibe"); t.setProperty ("song", songName(), nullptr); Vibe m; { const juce::SpinLock::ScopedLockType g (lock); if (wasHolding || freshMine) m = kept; } write (t, m, "mine"); }
    void load (const juce::ValueTree& t) override { const auto w = read (t, "vibe"), m = read (t, "mine"); const juce::SpinLock::ScopedLockType g (lock); theirs = w; name = w.count > 0 ? t["song"].toString() : juce::String(); fresh = true; if (m.count > 0) { kept = m; freshMine = true; } }
    std::unique_ptr<juce::Component> createExtra (FxProcessor& p) override { return std::make_unique<Panel> (*this, p); }
    std::array<std::atomic<float>, kBands> shown {}, seen {}; std::atomic<float> shownLift { 0.0f }; std::atomic<int> heard { 0 }; std::atomic<bool> again { false };

private:
    void copyIn() { if (fresh) { theirsNow = theirs; fresh = false; } if (freshMine) { mine = kept; freshMine = false; } else if (holding && ! wasHolding) { kept = mine; wasHolding = true; } if (! holding) wasHolding = false; }
    void plan() { spot.resize ((size_t) box.size / 2 + 1); for (size_t q = 1; q < spot.size(); ++q) { const float p = juce::jlimit (0.0f, (float) kBands - 1.001f, std::log2 ((float) sr * (float) q / (float) box.size / 32.0f) / 0.4f); spot[q] = { (int) p, p - std::floor (p) }; } }
    class Panel : public juce::Component, public juce::FileDragAndDropTarget, private juce::Timer
    {
    public:
        Panel (VibeMatch& e, FxProcessor& p) : engine (e), proc (p)
        {
            open.onClick = [this] { chooser = std::make_unique<juce::FileChooser> ("Pick a song you love", juce::File::getSpecialLocation (juce::File::userMusicDirectory), soundFiles()); chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (const juce::FileChooser& c) { if (c.getResult() != juce::File()) take (c.getResult()); }); };
            again.setTooltip ("Forgets what it heard of your song and starts again."); again.onClick = [this] { engine.again = true; }; addAndMakeVisible (open); addAndMakeVisible (again); startTimerHz (20);
        }
        ~Panel() override { stop = true; pool.removeAllJobs (true, 20000); }
        void resized() override { auto r = getLocalBounds().withTrimmedRight (4); layRow (r.removeFromBottom (36), { &open, &again }, 10); r.removeFromBottom (8); area = r; }
        bool isInterestedInFileDrag (const juce::StringArray& f) override { return f.size() == 1 && isSoundFile (f[0]); }
        void fileDragEnter (const juce::StringArray&, int, int) override { over = true; repaint(); }
        void fileDragExit (const juce::StringArray&) override { over = false; repaint(); }
        void filesDropped (const juce::StringArray& f, int, int) override { over = false; take (juce::File (f[0])); }
        void paint (juce::Graphics& g) override
        {
            g.setColour (over ? colours::tealLt : colours::soft); g.fillRoundedRectangle (area.toFloat(), 12.0f); const int kind = juce::roundToInt (getControl (proc, "target")); const auto name = engine.songName(); auto r = area.reduced (14, 8); g.setColour (colours::ink); g.setFont (font (15.0f, true));
            g.drawFittedText (busy ? "Listening to that song..." : failed ? "I could not read that file. Try a WAV or MP3." : kind == 0 ? (name.isEmpty() ? "Drop a song you love here" : "Matching: " + name) : "Matching: " + juce::String (proc.info.params[1].choices[(size_t) kind]) + " balance" + (name.isEmpty() ? "" : ". Your song is ready too."), r.removeFromTop (22), juce::Justification::left, 1);
            const auto w = engine.songVibe(); const bool have = kind > 0 || w.count > 0; const auto b = r.toFloat().withTrimmedTop (4.0f).withTrimmedBottom (16.0f); auto x = [&] (int k) { return b.getX() + b.getWidth() * (float) k / (kBands - 1.0f); }; auto y = [&] (float db) { return b.getBottom() - b.getHeight() * juce::jlimit (0.0f, 1.0f, (db + 42.0f) / 46.0f); };
            const bool ready = engine.heard.load() > 40; juce::Path a, c; for (int k = 0; k < kBands; ++k) { const float mine_ = engine.seen[(size_t) k].load(), theirs_ = kind > 0 ? genre (kind - 1, hzOf (k)) - 11.0f : w.db (k) - w.level(); if (k == 0) { a.startNewSubPath (x (k), y (mine_)); c.startNewSubPath (x (k), y (theirs_)); } else { a.lineTo (x (k), y (mine_)); c.lineTo (x (k), y (theirs_)); } }
            if (have) { g.setColour (colours::ink); g.strokePath (c, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved)); } if (ready) { g.setColour (colours::pink); g.strokePath (a, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved)); } g.setColour (colours::ink); g.setFont (font (12.0f, true)); g.drawText (ready ? "Pink: your song. Black: the goal." : "Black: the goal. Press play so I can hear your song.", area.reduced (14, 3), juce::Justification::bottomRight); g.drawText ("Bass", area.reduced (14, 3), juce::Justification::bottomLeft); g.drawRoundedRectangle (area.toFloat().reduced (1.0f), 12.0f, over ? 4.0f : 2.5f);
        }
    private:
        void take (const juce::File& f) { if (busy) return; busy = true; failed = false; pool.addJob ([this, f] { const bool ok = engine.learn (f, stop); failed = ! ok; good = ok; busy = false; }); }
        void timerCallback() override { if (good.exchange (false)) setControl (proc, "target", 0); repaint (area); }
        VibeMatch& engine; FxProcessor& proc; juce::TextButton open { "Open a song" }, again { "Listen to mine again" }; std::unique_ptr<juce::FileChooser> chooser; juce::Rectangle<int> area; std::atomic<bool> busy { false }, failed { false }, good { false }, stop { false }; bool over = false; juce::ThreadPool pool { 1 };
    };
    mutable juce::SpinLock lock; Vibe mine, theirs, theirsNow; juce::String name; bool fresh = false, holding = false, freshMine = false, wasHolding = false; Vibe kept; SpectrumBox box; LookaheadLimiter lim; std::vector<std::pair<int, float>> spot; std::array<float, kBands> gain {}, spread {}; float lift = 0.0f;
};
} // namespace msg::fx
