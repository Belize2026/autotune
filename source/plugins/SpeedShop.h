#pragma once
#include "fx/DragOut.h"
#include "fx/Parts.h"
#include "fx/Spectrum.h"

namespace msg::fx
{
// Drop in a song and take home the slowed, sped up or nightcore version.
class SpeedShop : public Engine
{
public:
    enum { speed, keep, pitch, reverb, size, bass, shine, tape, dust, wide };
    static constexpr double kRate = 44100.0;

    static const Info& info()
    {
        static const Info i {
            "Speed Shop", "Drop in a whole song and make the slowed and reverb version, the sped up version or a nightcore version. Then save it as a file.",
            {
                { "speed", "Speed", "100 is normal. Slowed songs are about 80 to 88. Sped up songs are about 115 to 130.", 50, 150, 84, "%" },
                onOff ("keep", "Keep the pitch", "Off sounds like a tape: slower is also lower. On changes only the speed."),
                { "pitch", "Pitch", "Moves the notes without changing the speed.", -12, 12, 0, "st" },
                { "reverb", "Reverb", "How much space is around the song.", 0, 100, 45 },
                { "size", "Space size", "A small room or a huge empty hall.", 0, 100, 60 },
                { "bass", "Bass", "Turns the low end up or down.", -12, 12, 3, "dB", {}, 1 },
                { "shine", "Shine", "Darker on the left, brighter on the right.", -100, 100, -20, "", {}, 1 },
                { "tape", "Old tape", "The pitch floats a little.", 0, 100, 10, "", {}, 1 },
                { "dust", "Dust", "Vinyl crackle.", 0, 100, 0, "", {}, 1 },
                { "wide", "Wide", "Makes it wider.", 0, 100, 20, "", {}, 1 },
            },
            {
                { "Slowed And Reverb", "The classic.", {} },
                { "Sped Up", "Like the ones on TikTok.", { { "speed", 125 }, { "reverb", 10 }, { "bass", 1 }, { "shine", 10 }, { "tape", 0 } } },
                { "Nightcore", "Fast, high and shiny.", { { "speed", 132 }, { "reverb", 15 }, { "bass", 4 }, { "shine", 35 }, { "tape", 0 }, { "wide", 45 } } },
                { "Super Slowed", "Falling asleep under water.", { { "speed", 72 }, { "reverb", 70 }, { "size", 85 }, { "bass", 5 }, { "shine", -45 }, { "tape", 25 } } },
                { "Daycore Tape", "A slow old cassette.", { { "speed", 80 }, { "reverb", 25 }, { "tape", 60 }, { "dust", 45 }, { "shine", -40 } } },
                { "Faster, Same Voice", "Only the speed changes.", { { "speed", 115 }, { "keep", 1 }, { "reverb", 0 }, { "tape", 0 }, { "shine", 0 }, { "bass", 0 }, { "wide", 0 } } },
            }, { "Song", "Sound" }, true, 0, 290, 0 };
        return i;
    }

    struct Song { juce::AudioBuffer<float> audio; juce::String name; juce::File file; std::vector<float> picture; };
    using SongPtr = std::shared_ptr<const Song>;

    void prepare (double rate) override { box.prepare (rate, 4); shift.prepare (box); rm.prepare (rate); for (int c = 0; c < 2; ++c) { low[c].reset(); top[c].reset(); thin[c].reset(); } noise = {}; drift = 0.0f; gain = 0.0f; pop = 0.0f; keys = 0; where = 0.0; }
    void noteOn (int, float) override { if (keys++ == 0) { where = start.load(); } }
    void noteOff (int) override { keys = std::max (0, keys - 1); }
    void allNotesOff() override { keys = 0; }

    void process (float* l, float* r, int n, const float* v, const Transport&) override
    {
        std::fill (l, l + n, 0.0f); std::fill (r, r + n, 0.0f); const juce::SpinLock::ScopedTryLockType g (lock); if (! g.isLocked() || song == nullptr) return;
        const int len = song->audio.getNumSamples(); const float* in[2] = { song->audio.getReadPointer (0), song->audio.getReadPointer (1) }; if (go.exchange (false)) where = start.load(); const bool on = playing.load() || keys > 0; const double sp = v[speed] / 100.0, step = sp * kRate / sr;
        for (int i = 0; i < n; ++i)
        {
            drift = wrapF (drift + 0.7f / (float) sr); gain += ((on ? 1.0f : 0.0f) - gain) * 0.004f; if (! on && gain < 0.0005f) { gain = 0.0f; continue; }
            const double k = std::floor (where); const int a = (int) k; const float f = (float) (where - k); if (a + 2 < len && a >= 0) { float* io[2] = { l + i, r + i }; for (int c = 0; c < 2; ++c) { const float p0 = in[c][std::max (0, a - 1)], p1 = in[c][a], p2 = in[c][a + 1], p3 = in[c][a + 2]; *io[c] = (p1 + 0.5f * f * (p2 - p0 + f * (2 * p0 - 5 * p1 + 4 * p2 - p3 + f * (3 * (p1 - p2) + p3 - p0)))) * gain; } }
            else if (! looping) playing = false;
            const float w = v[tape] / 100.0f; where += step * (1.0 + (double) (w * 0.006f * (std::sin (kTau * drift) + 0.35f * std::sin (kTau * drift * 7.0f)))); if (where >= len && looping) where = 0.0;
        }
        const float ratio = std::exp2 (v[pitch] / 12.0f) * (v[keep] > 0.5f ? (float) (1.0 / sp) : 1.0f); if (std::abs (ratio - 1.0f) > 0.0005f) box.process (l, r, n, [&] (auto& a, auto& b) { shift.process (a, b, box, ratio, 1.0f, false); });
        const float w = v[reverb] / 100.0f, sz = v[size] / 100.0f, lowG = dbToGain (v[bass]), t = v[shine] / 100.0f, topG = std::pow (10.0f, t * 0.45f), d = v[dust] / 100.0f, wd = v[wide] / 100.0f; for (int c = 0; c < 2; ++c) { low[c].set (sr, 105.0f, 0.65f); top[c].set (sr, 4200.0f, 0.6f); thin[c].set (sr, 170.0f); }
        for (int i = 0; i < n; ++i)
        {
            float x[2] = { l[i], r[i] }; for (int c = 0; c < 2; ++c) { const float b = low[c].lowpass (x[c]); x[c] += b * (lowG - 1.0f); const float under = top[c].lowpass (x[c]); x[c] = under + (x[c] - under) * topG; }
            const float m = 0.5f * (x[0] + x[1]), s = 0.5f * (x[0] - x[1]) * (1.0f + wd); x[0] = m + s; x[1] = m - s; float ra, rb; rm.process (thin[0].highpass (x[0]) * w, thin[1].highpass (x[1]) * w, 1.0f + 6.0f * sz * sz + sz, 0.3f + 0.7f * sz, 0.45f, ra, rb); x[0] = x[0] * (1.0f - 0.25f * w) + ra * 1.2f; x[1] = x[1] * (1.0f - 0.25f * w) + rb * 1.2f;
            if (d > 0.003f && gain > 0.0f) { pop = noise.next01() > 1.0f - 9.0f / (float) sr ? noise.next() * 0.5f : pop * 0.75f; const float z = (pop * 0.35f + noise.next() * 0.0035f) * d * gain; x[0] += z; x[1] += z * 0.8f; }
            l[i] = softCeiling (x[0] * 0.8f); r[i] = softCeiling (x[1] * 0.8f);
        }
        shown.store (where, std::memory_order_relaxed);
    }

    bool open (const juce::File& f)
    {
        auto s = std::make_shared<Song>(); if (! readSound (f, s->audio, kRate, 900.0)) return false; s->name = f.getFileNameWithoutExtension(); s->file = f; const int n = s->audio.getNumSamples(); s->picture.resize (600); for (int k = 0; k < 600; ++k) s->picture[(size_t) k] = s->audio.getMagnitude ((int) ((juce::int64) n * k / 600), std::max (1, n / 600)); setSong (s); return true;
    }
    void setSong (SongPtr s) { { const juce::SpinLock::ScopedLockType g (lock); std::swap (song, s); } start = 0.0; go = true; }      // the old song is thrown away here, not on the sound thread
    SongPtr getSong() const { const juce::SpinLock::ScopedLockType g (lock); return song; }

    // The whole finished song.
    static bool render (SongPtr s, const std::vector<float>& v, const juce::File& out, std::atomic<float>& progress, const std::atomic<bool>& stop)
    {
        if (s == nullptr) return false;
        SpeedShop e; e.sr = kRate; e.prepare (kRate); e.song = s; e.looping = false; e.playing = true; out.deleteFile(); std::unique_ptr<juce::OutputStream> os = out.createOutputStream(); if (os == nullptr) return false;
        auto w = juce::WavAudioFormat().createWriterFor (os, juce::AudioFormatWriterOptions().withSampleRate (kRate).withNumChannels (2).withBitsPerSample (24)); if (w == nullptr) return false;
        const auto total = (juce::int64) (s->audio.getNumSamples() / (v[speed] / 100.0f) + kRate * (0.3 + 5.0 * v[reverb] / 100.0)); juce::AudioBuffer<float> b (2, 4096); Transport t;
        for (juce::int64 at = 0; at < total; at += 4096) { if (stop) return false; for (int q = 0; q < 4096; q += kChunk) e.process (b.getWritePointer (0, q), b.getWritePointer (1, q), kChunk, v.data(), t); if (! w->writeFromAudioSampleBuffer (b, 0, (int) std::min<juce::int64> (4096, total - at))) return false; progress = (float) ((double) at / (double) total); }
        progress = 1.0f; return true;
    }
    void save (juce::ValueTree& t) override { if (auto s = getSong()) t.setProperty ("file", s->file.getFullPathName(), nullptr); }
    void load (const juce::ValueTree& t) override { const auto p = t["file"].toString(); if (juce::File::isAbsolutePath (p) && juce::File (p).existsAsFile()) open (juce::File (p)); }
    std::unique_ptr<juce::Component> createExtra (FxProcessor& p) override { return std::make_unique<Panel> (*this, p); }
    std::atomic<bool> playing { false }, go { false }, looping { true }; std::atomic<double> start { 0.0 }, shown { 0.0 };

private:
    class Panel : public juce::Component, public juce::FileDragAndDropTarget, private juce::Timer
    {
    public:
        Panel (SpeedShop& e, FxProcessor& p) : engine (e), proc (p), drag ("Drag my version", "The finished song. Click Make my version first.", [this] { return ready ? made : juce::File(); })
        {
            open.onClick = [this] { chooser = std::make_unique<juce::FileChooser> ("Pick a song", juce::File::getSpecialLocation (juce::File::userMusicDirectory), soundFiles()); chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (const juce::FileChooser& c) { if (c.getResult() != juce::File()) take (c.getResult()); }); };
            play.onClick = [this] { if (engine.playing) engine.playing = false; else { engine.start = engine.shown.load(); engine.playing = true; } }; make.onClick = [this] { cook(); }; make.setTooltip ("Turns the whole song into a file with the settings you hear."); for (auto* b : std::initializer_list<juce::Component*> { &open, &play, &make, &drag }) addAndMakeVisible (b); startTimerHz (25);
        }
        ~Panel() override { stop = true; pool.removeAllJobs (true, 30000); }
        void resized() override { auto r = getLocalBounds().withTrimmedRight (4); layRow (r.removeFromBottom (36), { &open, &play, &make, &drag }, 10); r.removeFromBottom (8); area = r; }
        bool isInterestedInFileDrag (const juce::StringArray& f) override { return f.size() == 1 && isSoundFile (f[0]); }
        void fileDragEnter (const juce::StringArray&, int, int) override { over = true; repaint(); }
        void fileDragExit (const juce::StringArray&) override { over = false; repaint(); }
        void filesDropped (const juce::StringArray& f, int, int) override { over = false; take (juce::File (f[0])); }
        void mouseDown (const juce::MouseEvent& e) override { if (auto s = engine.getSong(); s != nullptr && area.contains (e.getPosition())) { engine.start = juce::jlimit (0.0, 0.999, (double) (e.x - area.getX() - 10) / (area.getWidth() - 20)) * s->audio.getNumSamples(); engine.shown = engine.start.load(); engine.go = true; } }
        void paint (juce::Graphics& g) override
        {
            g.setColour (over ? colours::tealLt : colours::soft); g.fillRoundedRectangle (area.toFloat(), 12.0f); const auto s = engine.getSong(); auto r = area.toFloat().reduced (10.0f, 8.0f); g.setColour (colours::ink); g.setFont (font (s == nullptr ? 20.0f : 15.0f, true)); juce::String words = busy ? (cooking ? "Making your version: " + juce::String (juce::roundToInt (progress.load() * 100)) + "%" : juce::String ("Opening...")) : failed ? juce::String ("That did not work. Try a WAV or MP3.") : ready ? juce::String ("Your version is ready. Drag it out, or click the button to save it.") : s == nullptr ? juce::String ("Drop a song here") : s->name;
            if (s == nullptr) g.drawText (words, r, juce::Justification::centred);
            else
            {
                const double sp = getControl (proc, "speed") / 100.0; auto clock = [] (double q) { const int k = (int) q; return juce::String (k / 60) + ":" + juce::String (k % 60).paddedLeft ('0', 2); }; auto line = r.removeFromTop (20.0f); g.drawText (clock (s->audio.getNumSamples() / kRate) + " becomes " + clock (s->audio.getNumSamples() / kRate / sp), line, juce::Justification::right); g.drawFittedText (words, line.withTrimmedRight (170.0f).toNearestInt(), juce::Justification::left, 1);
                const float w = r.getWidth() / 600.0f, mid = r.getCentreY(), done = (float) (engine.shown.load() / std::max (1, s->audio.getNumSamples())); for (int k = 0; k < 600; ++k) { const float h = std::max (1.0f, std::min (1.0f, s->picture[(size_t) k]) * r.getHeight() * 0.47f); g.setColour ((float) k / 600.0f < done ? colours::pink : colours::ink); g.fillRect (r.getX() + w * (float) k, mid - h, w * 0.8f, h * 2.0f); }
            }
            g.setColour (colours::ink); g.drawRoundedRectangle (area.toFloat().reduced (1.0f), 12.0f, over ? 4.0f : 2.5f);
        }
    private:
        void take (const juce::File& f) { if (busy) return; busy = true; cooking = failed = ready = false; pool.addJob ([this, f] { failed = ! engine.open (f); busy = false; }); }
        void cook()
        {
            auto s = engine.getSong(); if (busy || s == nullptr) return; const auto v = valuesOf (proc); busy = true; cooking = true; failed = ready = false; progress = 0.0f; const int pr = juce::roundToInt (v[speed]); made = dragFile (s->name + (pr < 98 ? " (slowed).wav" : pr > 102 ? " (sped up).wav" : " (Speed Shop).wav"));
            pool.addJob ([this, s, v] { const bool ok = render (s, v, made, progress, stop); ready = ok; failed = ! ok; cooking = false; busy = false; });
        }
        void timerCallback() override { play.setButtonText (engine.playing ? "Stop" : "Play"); repaint (area); }
        SpeedShop& engine; FxProcessor& proc; juce::TextButton open { "Open a song" }, play { "Play" }, make { "Make my version" }; DragButton drag; std::unique_ptr<juce::FileChooser> chooser; juce::Rectangle<int> area; juce::File made; std::atomic<bool> busy { false }, cooking { false }, failed { false }, ready { false }, stop { false }; std::atomic<float> progress { 0.0f }; bool over = false; juce::ThreadPool pool { 1 };
    };
    mutable juce::SpinLock lock; SongPtr song; SpectrumBox box; SongShifter shift; Room rm; Filter low[2], top[2], thin[2]; Noise noise; double where = 0.0; float drift = 0.0f, gain = 0.0f, pop = 0.0f; int keys = 0;
};
} // namespace msg::fx
