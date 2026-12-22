#pragma once
#include "fx/More.h"
#include "plugins/DrumLab.h"

namespace msg::fx
{
// Listens for one drum in a loop and plays a better one on top.
class DrumSwap : public Engine
{
public:
    enum { fresh, which, own, kit, sense, old, tune, length, follow, punch, room };

    static const Info& info()
    {
        static const Info i {
            "Drum Swap", "Changes the kick, snare or hat in a finished loop for a better one. Drop in your own drum or use one of mine.",
            {
                { "new", "New drum", "How loud the new drum is.", 0, 100, 85, "%" },
                choice ("which", "Listen for", "Which drum it swaps.", { "Kick", "Snare or clap", "Hat", "Every hit" }, 0),
                choice ("own", "Play", "My drum is the sound in the picture above. Drop your own there.", { "Drum from a kit", "My drum" }, 0),
                choice ("kit", "Kit", "The kit the new drum comes from.", { "Hyper", "Trap", "Rave", "Hardcore", "Toy", "Garage" }, 0),
                { "sense", "Listen harder", "Turn up if it misses hits. Turn down if it adds extra ones.", 0, 100, 55, "", {}, 1 },
                { "old", "Old drum", "Turns the old drum down when the new one plays.", 0, 100, 30, "%", {}, 1 },
                { "tune", "Tune", "Moves the new drum up or down.", -12, 12, 0, "st", {}, 1 },
                { "length", "Length", "Cuts the new drum short.", 5, 100, 100, "%", {}, 1 },
                { "follow", "Follow the player", "Quiet hits stay quiet.", 0, 100, 50, "", {}, 1 },
                { "punch", "Punch", "Makes the new drum hit harder.", 0, 100, 40, "", {}, 1 },
                { "room", "Room", "Puts the new drum in a space.", 0, 100, 5, "", {}, 1 },
            },
            {
                { "Better Kick", "A tight new kick.", {} },
                { "Better Snare", "A bright new snare.", { { "which", 1 } } },
                { "Rave Kick Swap", "Turns any loop into a rave.", { { "kit", 3 }, { "old", 5 }, { "punch", 80 } } },
                { "Toy Snare", "Small and silly.", { { "which", 1 }, { "kit", 4 }, { "tune", 4 }, { "old", 20 } } },
                { "Layer On Top", "Keeps the old drum too.", { { "old", 100 }, { "new", 60 } } },
                { "Crisp Hats", "Only the hats.", { { "which", 2 }, { "kit", 1 }, { "new", 65 } } },
            }, { "Swap", "Shape" }, false, 0, 230, 0 };
        return i;
    }
    DrumSwap() : crate ("Drum Swap", 6.0, first) {}
    void prepare (double rate) override { env.setup (rate, 0.8f, 22.0f); env.reset(); past.prepare ((int) (rate * 0.02)); top = 0; rest = 0; look = (int) (rate * 0.010); for (auto& e : energy) e = 0; for (int c = 0; c < 2; ++c) { dry[c].prepare (look + 8); for (auto& f : a[c]) f.reset(); } for (auto& f : band) f.reset(); rm.prepare (rate); wait = -1; peak = 0; duck = 0; for (auto& h : hits) h.on = false; at = 0; hits_ = 0; }
    int latency() const override { return (int) (sr * 0.010); }

    void process (float* l, float* r, int n, const float* v, const Transport&) override
    {
        const auto* mine = crate.use(); const int w = (int) v[which], kitNow = (int) v[kit]; const Sound* s = v[own] > 0.5f ? mine : w == 3 ? nullptr : built (kitNow, w).get(); if (w == 3 && v[own] < 0.5f) s = built (kitNow, 0).get();
        if (s != sound) { sound = s; for (auto& h : hits) h.on = false; }
        // Each drum lives in its own part of the sound.
        band[0].set (sr, 130.0f, 0.7f); band[1].set (sr, 1600.0f, 0.5f); band[2].set (sr, 6500.0f, 0.7f); const float need = 0.13f + 0.42f * (1.0f - v[sense] / 100.0f), forget = fallFor (sr, 2.5); const int ago = (int) (sr * 0.012);
        const float gone = fallFor (sr, w == 0 ? 0.11 : w == 2 ? 0.035 : 0.09), quiet = 1.0f - v[old] / 100.0f, keep = v[length] / 100.0f, rate = std::exp2 (v[tune] / 12.0f) * (float) (Crate::kRate / sr), g = v[fresh] / 100.0f, fl = v[follow] / 100.0f, pn = v[punch] / 100.0f, wet = v[room] / 100.0f;
        for (int c = 0; c < 2; ++c) { a[c][0].set (sr, w == 0 ? 170.0f : w == 1 ? 1000.0f : 6000.0f, w == 1 ? 0.35f : 0.7f); }
        for (int i = 0; i < n; ++i)
        {
            const float x = 0.5f * (l[i] + r[i]); const float parts[3] = { band[0].lowpass (x), band[1].bandpass (x), band[2].highpass (x) }, y = w == 3 ? parts[0] + 2.0f * parts[1] + 4.0f * parts[2] : parts[w], now = env.process (std::abs (y)), before = past.at (ago); past.push (now); top = std::max (top * forget, now); if (rest > 0) --rest;
            if (wait >= 0) { peak = std::max (peak, std::abs (y)); for (int q = 0; q < 3; ++q) energy[q] += parts[q] * parts[q]; const float all = energy[0] + energy[1] + energy[2] + 1.0e-9f; if (--wait < 0 && (w == 3 || (w == 0 ? energy[0] > 0.35f * all : w == 1 ? energy[1] > 0.32f * all && energy[1] > 0.45f * energy[0] : energy[2] > 0.5f * all))) { duck = 1.0f; auto* h = &hits[(size_t) at]; at = (at + 1) % (int) hits.size(); for (auto& o : hits) o.cut = true; *h = {}; h->on = true; h->pos = 1; h->vel = lerp (1.0f, juce::jlimit (0.12f, 1.0f, peak * (w == 3 ? 0.8f : 1.7f)), fl); ++hits_; } }
            else if (rest <= 0 && now > 0.008f && now - before > need * top && now > before * 1.3f) { wait = std::max (1, look - (int) (sr * 0.0018)); rest = (int) (sr * (w == 2 ? 0.055 : 0.09)); peak = 0; for (auto& q : energy) q = 0; }
            dry[0].push (l[i]); dry[1].push (r[i]); float o[2] = { dry[0].at (look), dry[1].at (look) }, m[2] {}; duck *= gone; const float down = quiet * std::min (1.0f, duck * 1.5f); for (int c = 0; c < 2; ++c) { auto& f = a[c][0]; const float part = w == 0 ? f.lowpass (o[c]) : w == 1 ? f.bandpass (o[c]) : w == 2 ? f.highpass (o[c]) : o[c]; o[c] -= part * down * (w == 1 ? 0.85f : 1.0f); if (w == 0 || w == 1) o[c] *= 1.0f - 0.5f * down; }
            if (s != nullptr) for (auto& h : hits) if (h.on) { const float len = (float) s->length() * keep, left = len - (float) h.pos; if (h.cut) h.gone *= 0.995f; if (left < 2 || h.gone < 0.001f) { h.on = false; continue; } const float e = h.vel * h.gone * std::min (1.0f, left / 300.0f) * (1.0f + pn * 1.2f * std::exp (-(float) h.pos * 0.0006f)); m[0] += s->read (0, h.pos) * e; m[1] += s->read (1, h.pos) * e; h.pos += rate; }
            float ra, rb; rm.process (m[0] * wet, m[1] * wet, 0.9f, 0.4f, 0.7f, ra, rb); l[i] = softCeiling (o[0] + (m[0] + ra * 1.5f) * g * 0.95f); r[i] = softCeiling (o[1] + (m[1] + rb * 1.5f) * g * 0.95f);
        }
        found.store (hits_, std::memory_order_relaxed);
    }
    void save (juce::ValueTree& t) override { crate.save (t); }
    void load (const juce::ValueTree& t) override { crate.load (t); }
    std::unique_ptr<juce::Component> createExtra (FxProcessor& p) override { return std::make_unique<Panel> (*this, p); }
    // One drum from the Drum Lab kits. They are made once.
    static const SoundPtr& built (int kit_, int drum)
    {
        static const auto all = [] { std::array<std::array<SoundPtr, 3>, 6> o; DrumLab d; static const int notes[] = { 36, 38, 42 }; static const char* names[] = { "Kick", "Snare", "Hat" }; for (int k = 0; k < 6; ++k) for (int q = 0; q < 3; ++q) { auto v = defaultsOf (DrumLab::info(), { { "kit", (float) k }, { "play", 2 }, { "room", 0 } }); auto s = madeWith (d, v, { { notes[q], 0.0, 0.1 } }, 0.9, names[q]); s->tuned = false; o[(size_t) k][(size_t) q] = s; } return o; }();
        return all[(size_t) juce::jlimit (0, 5, kit_)][(size_t) juce::jlimit (0, 2, drum)];
    }
    static SoundPtr first() { return built (2, 0); }
    Crate crate; std::atomic<int> found { 0 };
private:
    struct Hit { bool on = false, cut = false; double pos = 0; float vel = 1, gone = 1; };
    class Panel : public juce::Component, private juce::Timer
    {
    public:
        Panel (DrumSwap& e, FxProcessor& p) : engine (e), view (e.crate, p) { view.hint = "Drop your own drum here"; view.onNew = [&p] { setControl (p, "own", 1); }; addAndMakeVisible (view); startTimerHz (25); }
        void resized() override { auto r = getLocalBounds().withTrimmedRight (4); light = r.removeFromRight (170).withTrimmedLeft (12); view.setBounds (r); }
        void paint (juce::Graphics& g) override { drawCard (g, light.toFloat(), colours::soft.interpolatedWith (colours::pink, glow)); g.setColour (colours::ink); g.setFont (font (40, true)); g.drawText (juce::String (seen), light.withTrimmedBottom (40), juce::Justification::centred); g.setFont (font (15, true)); g.drawText ("hits found", light.withTrimmedTop (light.getHeight() / 2 + 14).withHeight (24), juce::Justification::centred); }
    private:
        void timerCallback() override { const int f = engine.found.load(); if (f != seen) { seen = f; glow = 1; } glow *= 0.8f; if (++ticks % 25 == 0) engine.crate.tidyUp(); view.repaint(); repaint (light); }
        DrumSwap& engine; SoundView view; juce::Rectangle<int> light; int seen = 0, ticks = 0; float glow = 0;
    };
    Envelope env; Delay past; Filter band[3], a[2][1]; Delay dry[2]; Room rm; std::array<Hit, 4> hits; const Sound* sound = nullptr; int look = 200, wait = -1, at = 0, hits_ = 0; float peak = 0, duck = 0, top = 0, energy[3] {}; int rest = 0;
};
} // namespace msg::fx
