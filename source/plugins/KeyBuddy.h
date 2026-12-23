#pragma once
#include "fx/Parts.h"
#include "lab/SongFacts.h"
#include "msg/HeardKey.h"
#include "msg/Theme.h"

namespace msg::fx
{
// Listens to your beat and tells you everything you need to sing on it.
class KeyBuddy : public Engine
{
public:
    enum { hum, what, key, octave, yours };
    static constexpr double kHear = 20.0;      // seconds it remembers

    static const Info& info()
    {
        static const Info i {
            "Key Buddy", "Put this on a beat and press play. It tells you the key, the speed, which notes are safe to sing and what to choose in your autotune.",
            {
                { "hum", "Hum", "Plays the key quietly, so you can find your first note. Turn it to 0 before you export.", 0, 100, 0, "%" },
                choice ("what", "Hums", "What it hums.", { "The key note", "The chord", "The scale, one by one" }, 0),
                choice ("key", "Key", "Use the key it hears, or choose one yourself.",
                        { "What it hears", "C major", "C# major", "D major", "D# major", "E major", "F major", "F# major", "G major", "G# major", "A major", "A# major", "B major",
                          "C minor", "C# minor", "D minor", "D# minor", "E minor", "F minor", "F# minor", "G minor", "G# minor", "A minor", "A# minor", "B minor" }, 0),
                choice ("octave", "Hum height", "For low or high voices.", { "Low", "Middle", "High" }, 1),
                { "yours", "Your beat", "How loud the beat is.", 0, 100, 100, "%" },
            },
            {
                { "Tell Me The Key", "Listens and changes nothing.", {} },
                { "Hum The Note", "Hums the key note over your beat.", { { "hum", 40 } } },
                { "Practise The Scale", "Plays every safe note in time.", { { "hum", 50 }, { "what", 2 }, { "yours", 50 } } },
                { "Drone In A Minor", "A steady chord to write to.", { { "hum", 50 }, { "what", 1 }, { "key", 22 } } },
            }, { "Controls" }, false, 0, 300, 0, false };
        return i;
    }

    void prepare (double rate) override { const auto n = (size_t) (rate * kHear); if (ring.size() != n) { std::vector<std::atomic<float>> f (n); ring.swap (f); at = 0; filled = 0; ringRate = rate; } for (auto& p : phase) p = 0.0f; for (auto& g : gain) g = 0.0f; soft.reset(); }

    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        if (again.exchange (false)) { filled = 0; known = false; } int home = -1; bool minor_ = true; const int k = (int) v[key]; if (k > 0) { home = (k - 1) % 12; minor_ = k > 12; } else if (known) { home = heardKey; minor_ = heardMinor; } bpm.store (t.bpm, std::memory_order_relaxed);
        const int kind = (int) v[what], base = 36 + 12 * (int) v[octave] + std::max (0, home); float want[3] {}, hz[3] {}; const float g = home < 0 ? 0.0f : v[hum] / 100.0f * 0.3f, me = v[yours] / 100.0f; soft.set (sr, 1800.0f);
        if (kind == 0) { hz[0] = noteToHz ((float) base); want[0] = g; } else if (kind == 1) for (int q = 0; q < 3; ++q) { hz[q] = noteToHz ((float) (base + scaleStep (minor_, q * 2))); want[q] = g * 0.6f; } else { static const int walk[] = { 0, 1, 2, 3, 4, 5, 6, 7, 7, 6, 5, 4, 3, 2, 1, 0 }; const double b = t.ppq; hz[0] = noteToHz ((float) (base + scaleStep (minor_, walk[(int) (((juce::int64) std::floor (b) % 16 + 16) % 16)]))); want[0] = wrap1 (b) < 0.85 ? g : 0.0f; }
        for (int i = 0; i < n; ++i)
        {
            const float x = 0.5f * (l[i] + r[i]); if (! ring.empty() && (std::abs (x) > 1.0e-5f || quiet < (int) (sr * 0.5))) { quiet = std::abs (x) > 1.0e-5f ? 0 : quiet + 1; ring[at].store (x, std::memory_order_relaxed); at = (at + 1) % ring.size(); filled.store (std::min ((juce::int64) ring.size(), filled.load (std::memory_order_relaxed) + 1), std::memory_order_relaxed); start.store ((juce::int64) at, std::memory_order_relaxed); }
            float s = 0.0f; for (int q = 0; q < 3; ++q) { if (want[q] > 0.0f && gain[q] < 0.002f) pitch[q] = hz[q]; if (want[q] > 0.0f) pitch[q] += (hz[q] - pitch[q]) * 0.01f; gain[q] += (want[q] - gain[q]) * 0.0015f; phase[q] = wrapF (phase[q] + pitch[q] / (float) sr); s += (std::sin (kTau * phase[q]) + 0.35f * std::sin (kTau * 2.0f * phase[q]) + 0.15f * std::sin (kTau * 3.0f * phase[q])) * gain[q]; }
            s = soft.lowpass (s); l[i] = l[i] * me + s; r[i] = r[i] * me + s;
        }
    }

    struct Answer { bool ok = false; int key = 0; bool minor = true; double bpm = 0.0; float cents = 0.0f; };
    double heardSeconds() const { return (double) filled.load() / std::max (1.0, ringRate); }
    // Works out the answer from what it remembers. Takes a moment, so call it off the sound thread.
    Answer think()
    {
        const auto n = (int) filled.load(); Answer a; if (n < (int) (ringRate * 4.0) || ring.empty()) return a; juce::AudioBuffer<float> b (2, n); const auto size = (juce::int64) ring.size(), from = (start.load() - n + size) % size; for (int i = 0; i < n; ++i) b.setSample (0, i, ring[(size_t) ((from + i) % size)].load (std::memory_order_relaxed)); b.copyFrom (1, 0, b, 0, 0, n); if (b.getMagnitude (0, n) < 0.002f) return a;
        if (std::abs (ringRate - 44100.0) > 0.5) { juce::MemoryAudioSource src (b, true); juce::ResamplingAudioSource res (&src, false, 2); res.setResamplingRatio (ringRate / 44100.0); res.prepareToPlay (4096, 44100.0); juce::AudioBuffer<float> c (2, (int) (n * 44100.0 / ringRate)); c.clear(); for (int s = 0; s < c.getNumSamples(); s += 4096) { juce::AudioSourceChannelInfo q (&c, s, std::min (4096, c.getNumSamples() - s)); res.getNextAudioBlock (q); } b = std::move (c); }
        const auto f = lab::findFacts (b); a.ok = true; a.key = f.key; a.minor = f.minor; a.bpm = f.bpm; a.cents = tuning (b); heardKey = f.key; heardMinor = f.minor; known = true; return a;
    }
    // How far the whole song sits from normal piano tuning.
    static float tuning (const juce::AudioBuffer<float>& b)
    {
        const int order = 14, size = 1 << order; juce::dsp::FFT fft (order); std::vector<float> w ((size_t) size * 2); std::complex<double> sum; for (int s = 0; s + size <= b.getNumSamples(); s += size)
        {
            for (int i = 0; i < size; ++i) w[(size_t) i] = b.getSample (0, s + i) * (0.5f - 0.5f * std::cos (kTau * (float) i / (float) size));
            std::fill (w.begin() + size, w.end(), 0.0f); fft.performFrequencyOnlyForwardTransform (w.data(), true); float top = 0.0f; for (int k = 40; k < 700; ++k) top = std::max (top, w[(size_t) k]); if (top < 1.0f) continue;
            for (int k = 40; k < 700; ++k) { const float m = w[(size_t) k]; if (m < top * 0.08f || m < w[(size_t) k - 1] || m < w[(size_t) k + 1]) continue; const float p = std::log (w[(size_t) k - 1] + 1e-9f), q = std::log (m), r = std::log (w[(size_t) k + 1] + 1e-9f), hz = ((float) k + 0.5f * (p - r) / (p - 2 * q + r - 1e-9f)) * 44100.0f / (float) size, note = 69.0f + 12.0f * std::log2 (hz / 440.0f); sum += std::polar ((double) m, 2.0 * juce::MathConstants<double>::pi * (double) note); }
        }
        return std::abs (sum) < 1.0 ? 0.0f : (float) (std::arg (sum) / (2.0 * juce::MathConstants<double>::pi) * 100.0);
    }
    void save (juce::ValueTree& t) override { if (known) { t.setProperty ("heard", heardKey.load(), nullptr); t.setProperty ("minor", heardMinor.load(), nullptr); } }
    void load (const juce::ValueTree& t) override { if (t.hasProperty ("heard")) { heardKey = juce::jlimit (0, 11, (int) t["heard"]); heardMinor = (bool) t["minor"]; known = true; } }
    std::unique_ptr<juce::Component> createExtra (FxProcessor& p) override { return std::make_unique<Panel> (*this, p); }
    std::atomic<bool> again { false }, known { false }, heardMinor { true }; std::atomic<int> heardKey { 0 }; std::atomic<double> bpm { 120.0 };
private:
    class Panel : public juce::Component, private juce::Timer
    {
    public:
        Panel (KeyBuddy& e, FxProcessor& p) : engine (e), proc (p) { redo.setTooltip ("Forgets everything and listens again."); redo.onClick = [this] { engine.again = true; answer = {}; repaint(); }; addAndMakeVisible (redo); startTimerHz (4); }
        ~Panel() override { pool.removeAllJobs (true, 20000); }
        void resized() override { redo.setBounds (getWidth() - 164, 12, 146, 34); }
        void paint (juce::Graphics& g) override
        {
            drawCard (g, getLocalBounds().toFloat()); const int pick = juce::roundToInt (getControl (proc, "key")); const bool chosen = pick > 0, ok = chosen || engine.known; const int home = chosen ? (pick - 1) % 12 : engine.heardKey.load(); const bool mi = chosen ? pick > 12 : engine.heardMinor.load(); g.setColour (colours::ink);
            if (! ok) { g.setFont (font (20.0f, true)); g.drawText ("Press play. I am listening.", 18, 14, 400, 30, juce::Justification::left); auto b = juce::Rectangle<float> (18, 60, (float) getWidth() - 40, 22); g.setColour (colours::soft); g.fillRoundedRectangle (b, 8); g.setColour (colours::pink); g.fillRoundedRectangle (b.withWidth (b.getWidth() * (float) std::min (1.0, engine.heardSeconds() / kNeed)), 8); g.setColour (colours::ink); g.drawRoundedRectangle (b, 8, 2); g.setFont (font (15.0f)); g.drawFittedText ("I need about 8 seconds. Parts with chords or a melody work best.", 18, 92, getWidth() - 40, 30, juce::Justification::left, 2); return; }
            g.setFont (font (36.0f, true)); g.drawText (lab::keyName (home, mi), 18, 10, 260, 44, juce::Justification::left); g.setFont (font (14.0f)); const int rel = (home + (mi ? 3 : 9)) % 12; juce::String facts; if (answer.ok && ! chosen) facts << juce::String (answer.bpm, 1) << " BPM. "; facts << "Same notes as " << lab::keyName (rel, ! mi) << "."; if (answer.ok && ! chosen) facts << (std::abs (answer.cents) < 8.0f ? " Normal tuning." : " The song is " + juce::String (juce::roundToInt (std::abs (answer.cents))) + " cents " + (answer.cents > 0 ? "sharp." : "flat.")); g.drawFittedText (facts, 18, 54, getWidth() - 40, 22, juce::Justification::left, 1);
            // Two octaves of keys. Pink ones are safe.
            const auto r = juce::Rectangle<float> (18, 84, (float) getWidth() - 40, 88); static const int whites[] = { 0, 2, 4, 5, 7, 9, 11 }; const float w = r.getWidth() / 14.0f; auto safe = [&] (int n) { for (int d = 0; d < 7; ++d) if ((home + scaleStep (mi, d)) % 12 == n % 12) return d; return -1; };
            for (int k = 0; k < 14; ++k) { const int n = whites[k % 7] + 12 * (k / 7); const int d = safe (n); const auto b = juce::Rectangle<float> (r.getX() + w * (float) k, r.getY(), w, r.getHeight()); g.setColour (d == 0 ? colours::yellow : d > 0 ? colours::pink : colours::paper); g.fillRect (b); g.setColour (colours::ink); g.drawRect (b, 1.5f); g.setFont (font (12.0f, true)); g.drawText (lab::keyName (n, false).upToFirstOccurrenceOf (" ", false, false), b.withTrimmedTop (66), juce::Justification::centred); }
            for (int k = 0; k < 14; ++k) { const int s = k % 7; if (s == 2 || s == 6) continue; const int n = whites[s] + 1 + 12 * (k / 7), d = safe (n); const auto b = juce::Rectangle<float> (r.getX() + w * (float) (k + 1) - w * 0.3f, r.getY(), w * 0.6f, 54); g.setColour (d == 0 ? colours::yellow : d > 0 ? colours::pink : colours::ink); g.fillRect (b); g.setColour (colours::ink); g.drawRect (b, 1.5f); }
            g.setFont (font (15.0f, true)); g.drawText ("Yellow is home. Pink notes are safe. " + juce::String ("In your autotune choose " + lab::keyName (home, mi) + "."), 18, 178, getWidth() - 40, 22, juce::Justification::left); static const char* ends[2][7] = { { "", "m", "m", "", "", "m", "dim" }, { "m", "dim", "", "m", "m", "", "" } }; g.setFont (font (14.0f)); g.drawText ("Chords that fit:", 18, 204, 120, 20, juce::Justification::left); const float cw = r.getWidth() / 7.0f;
            for (int d = 0; d < 7; ++d) { const auto b = juce::Rectangle<float> (r.getX() + cw * (float) d, 228, cw, 34).reduced (3, 0); g.setColour (d == 0 ? colours::yellow : colours::tealLt); g.fillRoundedRectangle (b, 8); g.setColour (colours::ink); g.drawRoundedRectangle (b, 8, 2); g.setFont (font (15.0f, true)); g.drawText (lab::keyName ((home + scaleStep (mi, d)) % 12, false).upToFirstOccurrenceOf (" ", false, false) + ends[mi][d], b, juce::Justification::centred); }
        }
    private:
        void timerCallback() override
        {
            const double s = engine.heardSeconds(); if (! busy && s >= kNeed && ++wait > (engine.known && s < kHear - 0.1 ? 24 : engine.known ? 48 : 0)) { wait = 0; busy = true; const juce::Component::SafePointer<Panel> me (this); pool.addJob ([this, me] { const auto a = engine.think(); juce::MessageManager::callAsync ([safe_ = me, a] { if (safe_ != nullptr) { if (a.ok) { safe_->answer = a; heardkey::write (a.key, a.minor); } safe_->busy = false; safe_->repaint(); } }); }); }
            repaint();
        }
        static constexpr double kNeed = 8.0; KeyBuddy& engine; FxProcessor& proc; juce::TextButton redo { "Listen again" }; Answer answer; bool busy = false; int wait = 0; juce::ThreadPool pool { 1 };
    };
    std::vector<std::atomic<float>> ring; size_t at = 0; std::atomic<juce::int64> filled { 0 }, start { 0 }; double ringRate = 44100.0; int quiet = 0; Filter soft; float phase[3] {}, gain[3] {}, pitch[3] {};
};
} // namespace msg::fx
