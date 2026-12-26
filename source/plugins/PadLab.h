#pragma once
#include "fx/Parts.h"
#include "msg/Theme.h"
#include "plugins/DrumLab.h"
#include "plugins/RubberToys.h"
#include "plugins/GameSounds.h"
#include "plugins/FakeSinger.h"

namespace msg::fx
{
// Sixteen pads. Drop any sound on any pad and play.
class PadLab : public Engine
{
public:
    enum { punch, playMode, pitch, tone, fadeIn, fadeOut, crunch, duck, wide, mess, room, echo };
    static constexpr int kPads = 16, kVoices = 24, kFirst = 36;
    static constexpr double kRate = 44100.0, kLongest = 30.0;

    static const Info& info()
    {
        static const Info i {
            "Pad Lab", "Sixteen pads. Drop your own sounds on them and play with your mouse or keys from C1 up. It starts with a kit, so you can play right away.",
            {
                { "punch", "Punch", "Makes every hit jump out.", 0, 100, 25, "%" },
                choice ("mode", "Play", "Whole sound plays to the end. While I hold stops when you let go.", { "Whole sound", "While I hold", "Loop while I hold" }, 0, 1),
                { "pitch", "All pads pitch", "Moves every pad up or down.", -24, 24, 0, "st", {}, 1 },
                { "tone", "Filter", "Left is muffled, right is thin. The middle is off.", -100, 100, 0, "", {}, 1 },
                { "fadein", "Fade in", "How softly each sound starts.", 0, 500, 0, "ms", {}, 1 },
                { "fadeout", "Fade out", "How long it rings after you let go, or when a new hit cuts it.", 2, 1000, 12, "ms", {}, 1 },
                { "crunch", "Old sampler", "Makes it gritty, like a 1990s sampler.", 0, 100, 10, "", {}, 1 },
                { "duck", "Kick ducks", "The first pad pushes all the others down for a moment.", 0, 100, 0, "", {}, 1 },
                { "wide", "Wide", "Spreads the pads left and right.", 0, 100, 25, "", {}, 1 },
                { "mess", "Human", "Every hit is a tiny bit different.", 0, 100, 15, "", {}, 1 },
                { "room", "Room", "Puts the pads in a space.", 0, 100, 10, "", {}, 1 },
                { "echo", "Echo", "A bouncing echo in time with your song.", 0, 100, 0, "", {}, 1 },
            },
            {
                { "Clean Pads", "Your sounds, a little punchier.", { { "output", -2.5f } } },
                { "Dusty Crate", "Slower, darker and gritty.", { { "pitch", -3 }, { "crunch", 70 }, { "tone", -25 }, { "room", 25 }, { "output", -2.5f } } },
                { "Hyper Kit", "Loud, high and tight.", { { "pitch", 3 }, { "punch", 80 }, { "crunch", 30 }, { "duck", 60 }, { "output", -4 } } },
                { "Vocal Chop Pads", "Stops when you let go.", { { "mode", 1 }, { "echo", 30 }, { "room", 25 }, { "fadeout", 60 }, { "punch", 0 } } },
                { "Stutter Loops", "Hold a pad and it loops.", { { "mode", 2 }, { "fadeout", 5 }, { "duck", 40 }, { "output", -3 } } },
                { "Far Away", "Everything in a hall.", { { "room", 85 }, { "tone", -35 }, { "wide", 80 }, { "output", -5.5f } } },
            }, { "Pads", "Sound" }, true, 0, 420, 0 };
        return i;
    }

    struct Sound { juce::AudioBuffer<float> audio; juce::String name, id; };
    using SoundPtr = std::shared_ptr<Sound>;
    struct Pad { std::atomic<float> vol { 0.8f }, tune { 0.0f }, from { 0.0f }, to { 1.0f }; std::atomic<bool> back { false }, alone { false }; };
    std::array<Pad, kPads> pads;

    PadLab() { const auto& kit = starter(); for (int k = 0; k < kPads; ++k) sounds[(size_t) k] = kit[(size_t) k]; pads[3].alone = true; pads[2].alone = true; }

    void prepare (double rate) override
    {
        for (auto& x : voices) x.on = false;
        for (int c = 0; c < 2; ++c) { lo[c].reset(); hi[c].reset(); echoes[c].prepare ((int) (rate * 1.6)); held[c] = 0.0f; }
        rm.prepare (rate); noise = {}; hold = 1.0f; ducked = 0.0f; stamp = count = 0; for (auto& p : lit) p = 0.0f;
        fast.setup (rate, 0.3f, 30.0f); slow.setup (rate, 18.0f, 60.0f); fast.reset(); slow.reset();
    }
    void noteOn (int note, float vel) override { if (count < 32) queue[count++] = { ((note - kFirst) % kPads + kPads) % kPads, note, vel }; }
    void noteOff (int note) override { for (int k = 0; k < count; ++k) if (queue[k].key == note && queue[k].vel > 0) queue[k].shortTap = true; for (auto& x : voices) if (x.on && x.key == note) x.down = false; }
    void allNotesOff() override { for (auto& x : voices) x.down = false; }

    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        for (int k = 0; k < kPads; ++k) { const int h = hitNow[(size_t) k].exchange (0); if (h == 1 && count < 32) queue[count++] = { k, 1000 + k, 0.95f }; if (h == 2) for (auto& x : voices) if (x.key == 1000 + k) x.down = false; }
        if (count > 0)
        {
            // Never wait for the screen. If it is busy with a new sound, try again in the next moment.
            const juce::SpinLock::ScopedTryLockType g (lock);
            if (g.isLocked()) { for (int k = 0; k < count; ++k) start (queue[k], v); count = 0; }
        }
        std::fill (l, l + n, 0.0f); std::fill (r, r + n, 0.0f);
        const int mode = (int) v[playMode]; const float in = v[fadeIn] < 0.5f ? 1.0f : 1.0f / (float) (sr * v[fadeIn] * 0.001), out = fallFor (sr, v[fadeOut] * 0.00025);
        for (auto& x : voices)
        {
            if (! x.on) continue;
            const auto& p = pads[(size_t) x.pad]; const auto& a = x.sound->audio; const int len = a.getNumSamples(); const double first = p.from * len, last = std::max (first + 64.0, (double) p.to * len), rate = kRate / sr * std::exp2 ((v[pitch] + p.tune + x.off) / 12.0f); const bool back = p.back;
            const float g = p.vol * p.vol * 1.5f * x.vel, side = x.pan * v[wide] / 100.0f, gl = g * std::min (1.0f, 1.0f - side), gr = g * std::min (1.0f, 1.0f + side), push = x.pad == 0 ? 1.0f : 1.0f - v[duck] / 100.0f * ducked;
            const float *al = a.getReadPointer (0), *ar = a.getReadPointer (1);
            for (int i = 0; i < n; ++i)
            {
                const double at = back ? last - 1.0 - x.pos : first + x.pos, left = last - first - x.pos;
                if (left <= 1.0) { if (mode == 2 && x.down) { x.pos = 0.0; continue; } x.on = false; break; }
                x.env = std::min (1.0f, x.env + in); if ((mode > 0 && ! x.down) || x.cut) { x.gone *= out; if (x.gone < 0.0005f) { x.on = false; break; } }
                const float e = x.env * x.gone * std::min (1.0f, (float) (left / 48.0)) * push; const int k = (int) at; const float f = (float) (at - k);
                auto rd = [&] (const float* z) { auto q = [&] (int m) { return m >= 0 && m < len ? z[m] : 0.0f; }; const float y0 = q (k - 1), y1 = q (k), y2 = q (k + 1), y3 = q (k + 2), c1 = 0.5f * (y2 - y0), c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3, c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2); return ((c3 * f + c2) * f + c1) * f + y1; };
                l[i] += rd (al) * gl * e; r[i] += rd (ar) * gr * e; x.pos += rate;
            }
        }
        const float cr = v[crunch] / 100.0f, steps = std::exp2 (15.0f - 9.0f * cr), keep = cr > 0.02f ? std::min (1.0f, 44100.0f * std::pow (0.16f, cr) / (float) sr) : 1.0f, f = v[tone] / 100.0f, hit = v[punch] / 100.0f, w = v[room] / 100.0f, e = v[echo] / 100.0f, gap = (float) std::min (1.5 * sr, 0.75 / t.beatsPerSample);
        for (int c = 0; c < 2; ++c) { lo[c].set (sr, 20000.0f * std::pow (0.015f, std::max (0.0f, -f)), 0.9f); hi[c].set (sr, 20.0f * std::pow (90.0f, std::max (0.0f, f)), 0.9f); }
        const float duckFall = fallFor (sr, 0.09);
        for (int i = 0; i < n; ++i)
        {
            ducked *= duckFall; hold += keep; if (hold >= 1.0f) { hold = keep >= 1.0f ? 0.0f : hold - 1.0f; held[0] = l[i]; held[1] = r[i]; if (cr > 0.02f) for (auto& h : held) h = std::round (h * steps) / steps; }
            float a = hi[0].highpass (lo[0].lowpass (held[0])), b = hi[1].highpass (lo[1].lowpass (held[1]));
            const float big = std::max (std::abs (a), std::abs (b)), up = 1.0f + hit * 1.3f * clamp01 ((fast.process (big) - slow.process (big)) * 5.0f); a *= up; b *= up;
            const float e0 = echoes[0].read (gap), e1 = echoes[1].read (gap); echoes[0].push (0.5f * (a + b) + e1 * 0.45f); echoes[1].push (e0 * 0.8f); a += e0 * e * 0.6f; b += e1 * e * 0.6f;
            float ra, rb; rm.process (a * w, b * w, 0.6f + 1.8f * w, 0.5f, 0.6f, ra, rb); l[i] = softCeiling (a + ra * 1.3f); r[i] = softCeiling (b + rb * 1.3f);
        }
        for (auto& p : lit) p.store (p.load (std::memory_order_relaxed) * 0.995f, std::memory_order_relaxed);
    }

    //==============================================================================
    // Everything below runs on the screen's thread.
    static juce::File folder() { return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("AutismIdol").getChildFile ("Pad Lab"); }
    SoundPtr soundOn (int pad) const { const juce::SpinLock::ScopedLockType g (lock); return sounds[(size_t) pad]; }
    void put (int pad, SoundPtr s) { { const juce::SpinLock::ScopedLockType g (lock); std::swap (sounds[(size_t) pad], s); } if (s != nullptr) old.push_back (s); tidyUp(); }
    // Old sounds are thrown away here, so the sound thread never has to do it.
    void tidyUp() { old.erase (std::remove_if (old.begin(), old.end(), [] (auto& s) { return s.use_count() == 1; }), old.end()); }

    bool loadFile (int pad, const juce::File& f)
    {
        auto s = std::make_shared<Sound>(); if (! readSound (f, s->audio, kRate, kLongest)) return false;
        s->name = f.getFileNameWithoutExtension(); trim (s->audio); keep (*s); put (pad, s); auto& p = pads[(size_t) pad]; p.from = 0.0f; p.to = 1.0f; p.tune = 0.0f; p.back = false; return true;
    }
    // Cuts one long sound into sixteen equal pieces, one for each pad.
    void cutUp (int pad)
    {
        const auto s = soundOn (pad); if (s == nullptr) return; const float a = pads[(size_t) pad].from, b = pads[(size_t) pad].to;
        for (int k = 0; k < kPads; ++k) { put (k, s); auto& p = pads[(size_t) k]; p.from = a + (b - a) * (float) k / kPads; p.to = a + (b - a) * (float) (k + 1) / kPads; p.tune = 0.0f; p.back = false; p.vol = 0.8f; p.alone = true; }
    }
    void startAgain() { const auto& kit = starter(); for (int k = 0; k < kPads; ++k) { put (k, kit[(size_t) k]); auto& p = pads[(size_t) k]; p.vol = 0.8f; p.tune = 0; p.from = 0; p.to = 1; p.back = false; p.alone = k == 2 || k == 3; } }

    void save (juce::ValueTree& t) override
    {
        for (int k = 0; k < kPads; ++k) { juce::ValueTree c ("PAD"); auto& p = pads[(size_t) k]; const auto s = soundOn (k); c.setProperty ("sound", s != nullptr ? s->id : juce::String(), nullptr); c.setProperty ("name", s != nullptr ? s->name : juce::String(), nullptr); c.setProperty ("vol", p.vol.load(), nullptr); c.setProperty ("tune", p.tune.load(), nullptr); c.setProperty ("from", p.from.load(), nullptr); c.setProperty ("to", p.to.load(), nullptr); c.setProperty ("back", p.back.load(), nullptr); c.setProperty ("alone", p.alone.load(), nullptr); t.appendChild (c, nullptr); }
    }
    void load (const juce::ValueTree& t) override
    {
        int k = 0; std::map<juce::String, SoundPtr> seen;
        for (auto c : t)
        {
            if (! c.hasType ("PAD") || k >= kPads) continue;
            auto& p = pads[(size_t) k]; p.vol = juce::jlimit (0.0f, 1.0f, (float) c["vol"]); p.tune = juce::jlimit (-24.0f, 24.0f, (float) c["tune"]); p.from = juce::jlimit (0.0f, 1.0f, (float) c["from"]); p.to = juce::jlimit (0.0f, 1.0f, (float) c["to"]); p.back = (bool) c["back"]; p.alone = (bool) c["alone"];
            const auto id = c["sound"].toString(); auto& s = seen[id];
            if (s == nullptr) { if (id.startsWith ("kit")) s = starter()[(size_t) juce::jlimit (0, kPads - 1, id.substring (3).getIntValue())]; else if (id.isNotEmpty() && id.containsOnly ("0123456789abcdef")) { auto q = std::make_shared<Sound>(); q->id = id; q->name = c["name"].toString(); if (readSound (folder().getChildFile (id + ".flac"), q->audio, kRate, kLongest)) s = q; } }
            if (s != nullptr) put (k, s); else if (id.isNotEmpty()) { auto q = std::make_shared<Sound>(); q->id = id; q->name = "Missing: " + c["name"].toString(); q->audio.setSize (2, 64); q->audio.clear(); put (k, q); }
            ++k;
        }
    }
    std::unique_ptr<juce::Component> createExtra (FxProcessor& p) override { return std::make_unique<Panel> (*this, p); }
    std::array<std::atomic<int>, kPads> hitNow {}; std::array<std::atomic<float>, kPads> lit {};

private:
    struct Hit { int pad = 0, key = 0; float vel = 0; bool shortTap = false; };
    struct Voice { bool on = false, down = true, cut = false; int pad = 0, key = 0, stamp = 0; double pos = 0; float vel = 1, env = 0, gone = 1, off = 0, pan = 0; SoundPtr sound; };

    void start (const Hit& h, const float* v)
    {
        const auto& s = sounds[(size_t) h.pad]; if (s == nullptr) return; const auto& p = pads[(size_t) h.pad];
        // "One at a time" pads stop each other, like an open and a closed hat.
        for (auto& x : voices) if (x.on && (x.pad == h.pad || (p.alone && pads[(size_t) x.pad].alone))) x.cut = true;
        auto* b = &voices[0]; for (auto& x : voices) { if (! x.on) { b = &x; break; } if (x.stamp < b->stamp) b = &x; }
        // The screen keeps every sound alive for as long as a voice might use it, so this never frees memory here.
        b->sound = s; const float m = v[mess] / 100.0f; b->on = true; b->down = ! h.shortTap; b->cut = false; b->pad = h.pad; b->key = h.key; b->stamp = ++stamp; b->pos = 0; b->env = 0; b->gone = 1; b->vel = (0.3f + 0.7f * h.vel) * (1.0f - 0.25f * m * noise.next01()); b->off = noise.next() * m * 0.6f; b->pan = h.pad == 0 ? 0.0f : ((h.pad * 5) % 7 - 3) / 3.0f; lit[(size_t) h.pad].store (1.0f, std::memory_order_relaxed);
        if (h.pad == 0) ducked = 1.0f;
    }
    static void trim (juce::AudioBuffer<float>& b)
    {
        const float peak = b.getMagnitude (0, b.getNumSamples()); if (peak < 1.0e-5f) return; int a = 0, z = b.getNumSamples() - 1; auto loud = [&] (int i) { return std::max (std::abs (b.getSample (0, i)), std::abs (b.getSample (1, i))) > peak * 0.003f; };
        while (a < z && ! loud (a)) ++a;
        while (z > a && ! loud (z)) --z;
        a = std::max (0, a - 40); z = std::min (b.getNumSamples() - 1, z + 200); juce::AudioBuffer<float> o (2, z - a + 1); for (int c = 0; c < 2; ++c) o.copyFrom (c, 0, b, c, a, z - a + 1); o.applyGain (0.89f / peak); b = std::move (o);
    }
    // A copy is kept with the plugin, so your project still works if you move the file.
    static void keep (Sound& s)
    {
        juce::uint64 h = 1469598103934665603ull; for (int c = 0; c < 2; ++c) { const auto* p = reinterpret_cast<const juce::uint8*> (s.audio.getReadPointer (c)); for (size_t i = 0; i < (size_t) s.audio.getNumSamples() * sizeof (float); ++i) h = (h ^ p[i]) * 1099511628211ull; }
        s.id = juce::String::toHexString ((juce::int64) h); const auto f = folder().getChildFile (s.id + ".flac"); if (f.existsAsFile()) return; folder().createDirectory();
        const juce::TemporaryFile temp (f);
        { std::unique_ptr<juce::OutputStream> os = temp.getFile().createOutputStream(); if (os == nullptr) return; if (auto w = juce::FlacAudioFormat().createWriterFor (os, juce::AudioFormatWriterOptions().withSampleRate (kRate).withNumChannels (2).withBitsPerSample (24))) w->writeFromAudioSampleBuffer (s.audio, 0, s.audio.getNumSamples()); }
        temp.overwriteTargetFileWithTemporary();
    }

    // The kit it starts with, made with the other plugins.
    static const std::array<SoundPtr, kPads>& starter()
    {
        static const auto kit = []
        {
            std::array<SoundPtr, kPads> k; auto defaults = [] (const Info& i) { std::vector<float> v; for (auto& p : i.params) v.push_back (p.defaultValue); return v; };
            auto take = [&] (int pad, Engine& e, const std::vector<float>& v, int note, double seconds, const char* name) { auto s = std::make_shared<Sound>(); s->name = name; s->id = "kit" + juce::String (pad); e.sr = kRate; e.prepare (kRate); e.noteOn (note, 1.0f); s->audio.setSize (2, (int) (seconds * kRate) / 32 * 32); s->audio.clear(); Transport t; t.beatsPerSample = 120.0 / 60.0 / kRate; const int n = s->audio.getNumSamples(); for (int i = 0; i < n; i += 32) { if (i > n / 2 && i <= n / 2 + 32) e.noteOff (note); e.process (s->audio.getWritePointer (0, i), s->audio.getWritePointer (1, i), 32, v.data(), t); } trim (s->audio); s->audio.applyGainRamp (s->audio.getNumSamples() * 3 / 4, s->audio.getNumSamples() - s->audio.getNumSamples() * 3 / 4, 1.0f, 0.0f); k[(size_t) pad] = s; };
            DrumLab d; auto dv = defaults (DrumLab::info()); dv[DrumLab::play] = 2.0f; dv[DrumLab::room] = 0.0f;
            take (0, d, dv, 36, 0.5, "Kick"); take (1, d, dv, 38, 0.4, "Snare"); take (2, d, dv, 42, 0.2, "Hat"); take (3, d, dv, 46, 0.6, "Open hat"); take (4, d, dv, 39, 0.4, "Clap"); take (5, d, dv, 41, 1.4, "808"); take (6, d, dv, 49, 1.4, "Crash");
            dv[DrumLab::kit] = 5.0f; take (7, d, dv, 37, 0.4, "Cowbell");
            RubberToys q; auto rv = defaults (RubberToys::info()); rv[RubberToys::mess] = 0.0f; take (8, q, rv, 67, 0.5, "Bubble"); rv[RubberToys::thing] = 2.0f; rv[RubberToys::metal] = 60.0f; take (9, q, rv, 55, 0.9, "Metal"); rv[RubberToys::thing] = 4.0f; take (10, q, rv, 52, 1.0, "Spring"); rv[RubberToys::thing] = 7.0f; rv[RubberToys::metal] = 0.0f; take (11, q, rv, 72, 0.3, "Cup");
            GameSounds g; auto gv = defaults (GameSounds::info()); take (12, g, gv, 60, 0.9, "Coin"); gv[GameSounds::sound] = 2.0f; take (13, g, gv, 60, 0.7, "Laser");
            FakeSinger f; auto fv = defaults (FakeSinger::info()); fv[FakeSinger::echo] = 0.0f; take (14, f, fv, 69, 0.6, "Hey"); fv[FakeSinger::words] = 1.0f; take (15, f, fv, 72, 0.9, "Ooh");
            return k;
        }();
        return kit;
    }

    class Panel : public juce::Component, public juce::FileDragAndDropTarget, private juce::Timer
    {
    public:
        Panel (PadLab& e, FxProcessor& p) : engine (e), proc (p)
        {
            auto knob = [this] (juce::Slider& s, double a, double b, double mid, const juce::String& help, const juce::String& unit, int places, std::function<void()> f) { s.setSliderStyle (juce::Slider::LinearBar); s.setRange (a, b, places == 0 ? 1.0 : 0.01); s.setDoubleClickReturnValue (true, mid); s.setTextValueSuffix (unit); s.setNumDecimalPlacesToDisplay (places); s.setTooltip (help); s.setColour (juce::Slider::trackColourId, colours::yellow); s.setColour (juce::Slider::textBoxTextColourId, colours::ink); s.setColour (juce::Slider::textBoxOutlineColourId, colours::ink); s.setColour (juce::Slider::backgroundColourId, colours::paper); s.onValueChange = std::move (f); addAndMakeVisible (s); };
            knob (vol, 0, 100, 80, "How loud this pad is.", " %", 0, [this] { pad().vol = (float) vol.getValue() / 100.0f; });
            knob (tune, -24, 24, 0, "Moves this pad up or down.", " st", 0, [this] { pad().tune = (float) tune.getValue(); });
            knob (from, 0, 99, 0, "Where this pad starts.", " %", 0, [this] { pad().from = std::min ((float) from.getValue() / 100.0f, pad().to - 0.005f); });
            knob (to, 1, 100, 100, "Where this pad stops.", " %", 0, [this] { pad().to = std::max ((float) to.getValue() / 100.0f, pad().from + 0.005f); });
            auto add = [this] (juce::TextButton& b, const juce::String& help, std::function<void()> f) { b.setTooltip (help); b.onClick = std::move (f); addAndMakeVisible (b); };
            add (open, "Pick a sound for this pad.", [this] { browse(); }); add (back, "Plays this pad in reverse.", [this] { pad().back = ! pad().back; show(); }); add (alone, "Pads with this on stop each other, like an open and a closed hat.", [this] { pad().alone = ! pad().alone; show(); });
            add (cut, "Cuts this sound into 16 pieces, one on each pad. Great with a long loop.", [this] { engine.cutUp (chosen); show(); }); add (fresh, "Puts the first kit back on all the pads.", [this] { engine.startAgain(); show(); });
            show(); startTimerHz (30);
        }
        void resized() override
        {
            auto r = getLocalBounds().withTrimmedRight (4); auto side = r.removeFromRight (264); side.removeFromLeft (12); grid = r;
            title = side.removeFromTop (26); wave = side.removeFromTop (72); side.removeFromTop (6);
            auto row = [&] (int h) { auto q = side.removeFromTop (h); side.removeFromTop (6); return q; };
            labels[0] = row (14); { auto q = row (26); layRow (q, { &vol, &tune }); } labels[1] = row (14); layRow (row (26), { &from, &to }); layRow (row (30), { &open, &back }); layRow (row (30), { &alone, &cut }); fresh.setBounds (row (26));
        }
        void paint (juce::Graphics& g) override
        {
            for (int k = 0; k < kPads; ++k)
            {
                const auto b = box (k); const auto s = engine.soundOn (k); const float on = engine.lit[(size_t) k].load(); const bool bad = s != nullptr && s->name.startsWith ("Missing");
                g.setColour (colours::ink); g.fillRoundedRectangle (b.translated (3.0f, 3.0f), 12.0f); g.setColour ((k == overPad ? colours::yellow : bad ? colours::mute.brighter (0.8f) : k == chosen ? colours::tealLt : colours::soft).interpolatedWith (colours::pink, clamp01 (on * 1.4f))); g.fillRoundedRectangle (b, 12.0f); g.setColour (colours::ink); g.drawRoundedRectangle (b, 12.0f, k == chosen ? 4.0f : 2.0f);
                g.setFont (font (15.0f, true)); g.drawFittedText (s != nullptr ? s->name : "Empty", b.reduced (8.0f, 4.0f).withTrimmedTop (12.0f).toNearestInt(), juce::Justification::centred, 2, 0.8f); g.setFont (font (12.0f, true)); g.setColour (colours::mute); g.drawText (noteName (kFirst + k), b.reduced (8.0f, 5.0f), juce::Justification::topLeft);
            }
            const auto s = engine.soundOn (chosen); g.setColour (colours::ink); g.setFont (font (17.0f, true)); g.drawFittedText (say.isNotEmpty() ? say : s != nullptr ? s->name : "Empty", title, juce::Justification::centredLeft, 1, 0.7f);
            g.setColour (colours::soft); g.fillRoundedRectangle (wave.toFloat(), 8.0f);
            if (s != nullptr && s->audio.getNumSamples() > 0) { const auto w = wave.toFloat().reduced (5.0f, 3.0f); const int n = s->audio.getNumSamples(); auto& p = engine.pads[(size_t) chosen]; g.setColour (colours::yellow); g.fillRect (w.getX() + w.getWidth() * p.from, w.getY(), w.getWidth() * std::max (0.0f, p.to - p.from), w.getHeight()); g.setColour (colours::ink); for (float x = 0; x < w.getWidth(); x += 2.0f) { const int a = (int) ((float) n * x / w.getWidth()), m = std::max (1, std::min (n - a, (int) ((float) n * 2.0f / w.getWidth()))); const float h = std::max (0.7f, s->audio.getMagnitude (0, a, m) * w.getHeight() * 0.5f); g.fillRect (w.getX() + x, w.getCentreY() - h, 1.5f, h * 2.0f); } }
            g.setColour (colours::ink); g.drawRoundedRectangle (wave.toFloat().reduced (1.0f), 8.0f, 2.0f); g.setFont (font (12.5f, true)); static const char* names[2][2] = { { "Volume", "Pitch" }, { "Start", "End" } }; for (int q = 0; q < 2; ++q) for (int c = 0; c < 2; ++c) g.drawText (names[q][c], labels[q].getX() + c * (labels[q].getWidth() / 2 + 4), labels[q].getY(), 100, 14, juce::Justification::left);
        }
        void mouseDown (const juce::MouseEvent& e) override { const int k = at (e.x, e.y); if (k < 0) return; if (k != chosen) { chosen = k; show(); } playing = k; engine.hitNow[(size_t) k] = 1; }
        void mouseUp (const juce::MouseEvent&) override { if (playing >= 0) { int first = 1; if (! engine.hitNow[(size_t) playing].compare_exchange_strong (first, 1)) engine.hitNow[(size_t) playing] = 2; else later = playing; } playing = -1; }
        void mouseDoubleClick (const juce::MouseEvent& e) override { if (at (e.x, e.y) >= 0) browse(); }
        bool isInterestedInFileDrag (const juce::StringArray& f) override { return f.size() > 0 && isSoundFile (f[0]); }
        void fileDragMove (const juce::StringArray&, int x, int y) override { overPad = at (x, y); repaint(); }
        void fileDragExit (const juce::StringArray&) override { overPad = -1; repaint(); }
        void filesDropped (const juce::StringArray& f, int x, int y) override { int k = std::max (0, at (x, y)); overPad = -1; for (auto& s : f) { if (k >= kPads) break; take (k++, juce::File (s)); } show(); }
    private:
        Pad& pad() { return engine.pads[(size_t) chosen]; }
        void take (int k, const juce::File& f) { say = engine.loadFile (k, f) ? juce::String() : "I can not read " + f.getFileName(); chosen = k; }
        void show() { vol.setValue (pad().vol * 100.0f, juce::dontSendNotification); tune.setValue (pad().tune, juce::dontSendNotification); from.setValue (pad().from * 100.0f, juce::dontSendNotification); to.setValue (pad().to * 100.0f, juce::dontSendNotification); back.setToggleState (pad().back, juce::dontSendNotification); alone.setToggleState (pad().alone, juce::dontSendNotification); repaint(); }
        juce::Rectangle<float> box (int k) const { const float w = (float) grid.getWidth() / 4.0f, h = (float) grid.getHeight() / 4.0f; return juce::Rectangle<float> (w * (float) (k % 4), h * (float) (3 - k / 4), w, h).reduced (5.0f, 4.0f); }
        int at (int x, int y) const { for (int k = 0; k < kPads; ++k) if (box (k).contains ((float) x, (float) y)) return k; return -1; }
        void browse() { chooser = std::make_unique<juce::FileChooser> ("Pick a sound", juce::File::getSpecialLocation (juce::File::userMusicDirectory), soundFiles()); chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [safe = juce::Component::SafePointer<Panel> (this), k = chosen] (const juce::FileChooser& c) { if (safe != nullptr && c.getResult().existsAsFile()) { safe->take (k, c.getResult()); safe->show(); } }); }
        void timerCallback() override { if (later >= 0 && engine.hitNow[(size_t) later] == 0) { engine.hitNow[(size_t) later] = 2; later = -1; } if (++ticks % 30 == 0) { engine.tidyUp(); if (std::abs (vol.getValue() - pad().vol * 100.0f) > 0.6 || std::abs (from.getValue() - pad().from * 100.0f) > 1.0) show(); } repaint(); }
        PadLab& engine; FxProcessor& proc; juce::Slider vol, tune, from, to; juce::TextButton open { "Open a sound" }, back { "Backwards" }, alone { "One at a time" }, cut { "Cut into 16" }, fresh { "First kit" }; std::unique_ptr<juce::FileChooser> chooser; juce::Rectangle<int> grid, title, wave, labels[2]; int chosen = 0, overPad = -1, playing = -1, later = -1, ticks = 0; juce::String say;
    };

    mutable juce::SpinLock lock; std::array<SoundPtr, kPads> sounds; std::vector<SoundPtr> old;
    std::array<Voice, kVoices> voices; Filter lo[2], hi[2]; Delay echoes[2]; Room rm; Noise noise; Envelope fast, slow; Hit queue[32]; int count = 0, stamp = 0; float held[2] {}, hold = 1.0f, ducked = 0.0f;
};
} // namespace msg::fx
