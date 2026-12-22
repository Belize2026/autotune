#pragma once
#include "fx/DragOut.h"
#include "fx/Parts.h"

namespace msg::fx
{
// Records a loop in time, plays it back and lets you add layers.
class LoopPedal : public Engine
{
public:
    enum { level, mode, bars, speed, reverse, fade, tone, live };

    static const Info& info()
    {
        static const Info i {
            "Loop Pedal", "Records a few bars in time with your song, then loops them. Sing on top of yourself again and again. No timing skills needed.",
            {
                { "level", "Loop", "How loud your loop is.", 0, 100, 85, "%" },
                choice ("mode", "Pedal", "Record waits for the start of the loop, records it once, then plays.", { "Off", "Record", "Play", "Add layers" }, 0),
                choice ("bars", "Loop length", "How long the loop is.", { "1 beat", "2 beats", "1 bar", "2 bars", "4 bars", "8 bars" }, 3),
                choice ("speed", "Loop speed", "Half speed is lower and dreamy. Double is high and tiny.", { "Half", "Normal", "Double" }, 1),
                onOff ("reverse", "Backwards", "Plays the loop in reverse."),
                { "fade", "Old layers fade", "When you add layers, the old ones slowly go away.", 0, 100, 0 },
                { "tone", "Loop tone", "Left is darker, right is thinner. Leaves space for you.", -100, 100, 0 },
                { "live", "Your sound", "How loud you are right now.", 0, 100, 100, "%" },
            },
            {
                { "Ready", "Press Record when you are ready.", {} },
                { "Record Now", "Starts recording at the next loop.", { { "mode", 1 } } },
                { "Dream Layers", "Half speed under your voice, slowly fading.", { { "mode", 3 }, { "speed", 0 }, { "fade", 35 }, { "tone", -30 }, { "level", 70 } } },
                { "Tiny Choir", "Short loop, double speed.", { { "mode", 3 }, { "bars", 2 }, { "speed", 2 }, { "fade", 25 }, { "level", 60 } } },
                { "Backwards World", "Two bars in reverse.", { { "mode", 1 }, { "reverse", 1 } } },
            }, { "Controls" }, false, 0, 200, 0, false };
        return i;
    }
    static double beatsOf (int b) { static const double k[] = { 1, 2, 4, 8, 16, 32 }; return k[juce::jlimit (0, 5, b)]; }

    // The loop is kept at 48 kHz at most, so eight slow bars always fit.
    void prepare (double rate) override
    {
        const juce::SpinLock::ScopedLockType g (lock); every = std::max (1, (int) std::round (rate / 48000.0)); const double keep = rate / every; const auto size = (size_t) (keep * 40.0);
        if (tape[0].size() != size || std::abs (keep - tapeRate) > 0.5)
        {
            const double q = tapeRate > 0.0 ? tapeRate / keep : 1.0; const int old = length, n = std::min ((int) size, (int) (old / q));
            for (auto& side : tape) { Tape fresh (size); for (int i = 0; i < n && old > 1; ++i) { const double at = i * q; const int a = std::min (old - 1, (int) at); fresh[(size_t) i] = lerp (side[(size_t) a].load(), side[(size_t) std::min (a + 1, old - 1)].load(), (float) (at - a)); } side.swap (fresh); }
            if (old > 0) length = n;
            tapeRate = keep;
        }
        for (int c = 0; c < 2; ++c) { lp[c].reset(); hp[c].reset(); half[c] = 0.0f; } state = Idle; gain = 0.0f; lastMode = -1; before = -1.0; count = 0;
    }

    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        const juce::SpinLock::ScopedTryLockType g (lock); if (! g.isLocked() || tape[0].size() < 100) return;
        const int m = (int) v[mode]; if (m != lastMode) { if (m == 1) state = Waiting; else if (state != Idle) state = Idle; lastMode = m; }
        if (clearNow.exchange (false)) { wipeTape(); if (m == 1) state = Waiting; }
        const float up = v[level] / 100.0f, me = v[live] / 100.0f, keepOld = 1.0f - 0.7f * v[fade] / 100.0f, tn = v[tone] / 100.0f; const double sp = v[speed] < 0.5f ? 0.5 : v[speed] > 1.5f ? 2.0 : 1.0; const bool back = v[reverse] > 0.5f;
        for (int c = 0; c < 2; ++c) { lp[c].set (sr, 20000.0f * std::pow (0.025f, std::max (0.0f, -tn))); hp[c].set (sr, 20.0f * std::pow (60.0f, std::max (0.0f, tn))); }
        for (int i = 0; i < n; ++i)
        {
            const double beat = t.ppq + t.beatsPerSample * i + 1.0e-9; const bool fresh = state != Idle || length == 0; const double beats = fresh ? beatsOf ((int) v[bars]) : loopBeats.load(), pos = wrap1 (beat / beats); const bool start = before >= 0.0 && pos < before - 0.5; before = pos;
            if (state == Rec && start) state = Idle;
            else if (state == Waiting && (start || pos < 0.004)) { wipeTape(); state = Rec; }
            const bool recording = state == Rec, adding = m == 3 && state == Idle;
            if ((recording || adding) && length == 0) { loopBeats = beats; length = juce::jlimit (64, (int) tape[0].size(), (int) std::round (beats / t.beatsPerSample / every)); }
            const int len = length, at = std::min (std::max (0, len - 1), (int) (pos * len)); const bool audible = has && m != 0 && ! recording && len > 0; float out[2] = { 0, 0 };
            if (audible)
            {
                double q = wrap1 (beat / loopBeats * sp); if (back) q = 1.0 - q; const double f = q * len; const int a = (int) f % len, b = (a + 1) % len; const float w = (float) (f - std::floor (f));
                for (int c = 0; c < 2; ++c) out[c] = lerp (tape[c][(size_t) a].load (std::memory_order_relaxed), tape[c][(size_t) b].load (std::memory_order_relaxed), w);
            }
            float* io[2] = { l + i, r + i }; for (int c = 0; c < 2; ++c) half[c] += *io[c] / (float) every;
            if (++count >= every)
            {
                count = 0; const float seam = std::min (1.0f, (float) std::min (at, len - 1 - at) / (0.003f * (float) tapeRate));
                if (recording || adding)
                {
                    float big = 0.0f; for (int c = 0; c < 2; ++c) { auto& cell = tape[c][(size_t) at]; const float in = half[c] * seam, y = recording ? in : softCeiling (cell.load (std::memory_order_relaxed) * keepOld + in); cell.store (y, std::memory_order_relaxed); big = std::max (big, std::abs (y)); if (std::abs (in) > 1.0e-4f) dirty = true; }
                    has = true; auto& p = picture[(size_t) ((juce::int64) at * kBars / len)]; if (at % std::max (1, len / kBars) == 0) p.store (0.0f, std::memory_order_relaxed); p.store (std::max (big, p.load (std::memory_order_relaxed)), std::memory_order_relaxed);
                }
                half[0] = half[1] = 0.0f;
            }
            gain += ((audible ? up : 0.0f) - gain) * 0.004f;
            for (int c = 0; c < 2; ++c) { float y = out[c]; if (tn < -0.01f) y = lp[c].lowpass (y); if (tn > 0.01f) y = hp[c].highpass (y); y = *io[c] * me + y * gain; *io[c] = std::abs (y) < 0.98f ? y : (y > 0 ? 1.0f : -1.0f) * (0.98f + 0.5f * std::tanh ((std::abs (y) - 0.98f) * 2.0f)); }
            shownPos.store ((float) pos, std::memory_order_relaxed);
        }
        shownState.store (state == Rec ? 1 : state == Waiting ? 2 : m == 3 ? 3 : has && m != 0 ? 4 : 0, std::memory_order_relaxed);
    }

    juce::AudioBuffer<float> copy() const
    {
        const int n = has ? std::min ((int) tape[0].size(), length.load()) : 0; juce::AudioBuffer<float> b (2, n); for (int c = 0; c < 2; ++c) for (int i = 0; i < n; ++i) b.setSample (c, i, tape[c][(size_t) i].load (std::memory_order_relaxed)); return b;
    }
    static juce::File folder() { return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("AutismIdol").getChildFile ("Loop Pedal"); }
    // Your loop is saved next to your project settings, so it is still there tomorrow.
    void save (juce::ValueTree& t) override
    {
        if (has && dirty.exchange (false)) { const auto b = copy(); id = juce::Uuid().toString(); folder().createDirectory(); if (writeWavFile (b, tapeRate, folder().getChildFile (id + ".wav")) == juce::File()) id = {}; }
        if (has) { t.setProperty ("loop", id, nullptr); t.setProperty ("beats", loopBeats.load(), nullptr); }
    }
    void load (const juce::ValueTree& t) override
    {
        const auto want = t["loop"].toString(); if (want.isEmpty() || ! want.containsOnly ("0123456789abcdef-")) return; juce::AudioBuffer<float> b; const double rate = tapeRate > 0.0 ? tapeRate : 48000.0; if (! readSound (folder().getChildFile (want + ".wav"), b, rate, 40.0)) return;
        Tape fresh[2] { Tape ((size_t) (rate * 40.0)), Tape ((size_t) (rate * 40.0)) }; const int n = std::min ((int) fresh[0].size(), b.getNumSamples()); for (int c = 0; c < 2; ++c) for (int i = 0; i < n; ++i) fresh[c][(size_t) i] = b.getSample (c, i);
        for (int k = 0; k < kBars; ++k) picture[(size_t) k] = b.getMagnitude ((int) ((juce::int64) n * k / kBars), std::max (1, n / kBars - 1));
        const juce::SpinLock::ScopedLockType g (lock); tapeRate = rate; for (int c = 0; c < 2; ++c) tape[c].swap (fresh[c]); length = n; loopBeats = juce::jlimit (1.0, 32.0, (double) t.getProperty ("beats", 8.0)); has = true; dirty = false; id = want;
    }
    std::unique_ptr<juce::Component> createExtra (FxProcessor& p) override { return std::make_unique<Panel> (*this, p); }
    std::atomic<float> shownPos { 0.0f }; std::atomic<int> shownState { 0 }; std::atomic<bool> clearNow { false }, has { false }; static constexpr int kBars = 160; std::array<std::atomic<float>, kBars> picture {}; std::atomic<int> length { 0 };

private:
    enum State { Idle, Waiting, Rec }; using Tape = std::vector<std::atomic<float>>;
    void wipeTape() { for (int c = 0; c < 2; ++c) for (int i = 0; i < length; ++i) tape[c][(size_t) i].store (0.0f, std::memory_order_relaxed); for (auto& p : picture) p.store (0.0f, std::memory_order_relaxed); has = false; length = 0; }
    class Panel : public juce::Component, private juce::Timer
    {
    public:
        Panel (LoopPedal& e, FxProcessor& p) : engine (e), proc (p), drag ("Drag audio", "Your loop as a sound file.", [this] { const auto b = engine.copy(); return b.getNumSamples() > 100 ? writeWavFile (b, engine.tapeRate, dragFile ("Loop Pedal.wav")) : juce::File(); })
        {
            const char* names[] = { "Record", "Play", "Add layers", "Stop" }; const float goes[] = { 1, 2, 3, 0 }; for (int k = 0; k < 4; ++k) { pedal[k].setButtonText (names[k]); const float to = goes[k]; pedal[k].onClick = [this, to] { if (to > 0.5f && to < 1.5f && juce::roundToInt (getControl (proc, "mode")) == 1) setControl (proc, "mode", 0); setControl (proc, "mode", to); }; addAndMakeVisible (pedal[k]); }
            wipe.setTooltip ("Throws the loop away."); wipe.onClick = [this] { engine.clearNow = true; }; addAndMakeVisible (wipe); addAndMakeVisible (drag); startTimerHz (25);
        }
        void resized() override { auto r = getLocalBounds().withTrimmedRight (4); layRow (r.removeFromBottom (36), { &pedal[0], &pedal[1], &pedal[2], &pedal[3], &wipe, &drag }, 8); r.removeFromBottom (8); area = r; }
        void paint (juce::Graphics& g) override
        {
            g.setColour (colours::soft); g.fillRoundedRectangle (area.toFloat(), 12.0f); const auto r = area.toFloat().reduced (8.0f, 6.0f).withTrimmedTop (20.0f); const int st = engine.shownState.load(); g.setColour (st == 1 ? colours::pink : colours::ink); const float mid = r.getCentreY(), w = r.getWidth() / (float) kBars;
            for (int k = 0; k < kBars; ++k) { const float h = std::max (1.0f, std::min (1.0f, engine.picture[(size_t) k].load()) * r.getHeight() * 0.48f); g.fillRect (r.getX() + w * (float) k, mid - h, w * 0.7f, h * 2.0f); }
            g.setColour (st == 1 ? colours::pink : colours::teal); g.fillRect (r.getX() + r.getWidth() * engine.shownPos.load() - 1.5f, r.getY(), 3.0f, r.getHeight()); static const char* words[] = { "Press Record. It waits for the start of the loop.", "Recording", "Get ready", "Adding layers", "Playing" };
            g.setColour (colours::ink); g.setFont (font (15.0f, true)); g.drawText (words[st], area.reduced (14, 6), juce::Justification::topLeft); g.drawRoundedRectangle (area.toFloat().reduced (1.0f), 12.0f, 2.5f);
        }
    private:
        void timerCallback() override { repaint (area); }
        LoopPedal& engine; FxProcessor& proc; juce::TextButton pedal[4], wipe { "Clear" }; DragButton drag; juce::Rectangle<int> area;
    };
    juce::SpinLock lock; Tape tape[2]; double tapeRate = 0.0, before = -1.0; std::atomic<double> loopBeats { 8.0 }; int every = 1, count = 0, lastMode = -1; State state = Idle; std::atomic<bool> dirty { false }; juce::String id; Filter lp[2], hp[2]; float gain = 0.0f, half[2] {};
};
} // namespace msg::fx
