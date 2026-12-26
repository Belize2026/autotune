#pragma once
#include "fx/Parts.h"
#include "msg/Theme.h"

namespace msg::fx
{
// Coins, jumps, lasers and explosions from a game console that never existed.
class GameSounds : public Engine
{
public:
    enum { pitch, sound, length, slide, buzz, wobble, bits, noiseAmt, repeat, bright, echo };
    static constexpr int kVoices = 8;

    static const Info& info()
    {
        static const Info i {
            "Game Sounds", "Makes coins, jumps, lasers and explosions. Click New sound until you love one, then drag it into your song.",
            {
                { "pitch", "Pitch", "Higher or lower. Keys change it too.", -24, 24, 0, "st" },
                choice ("sound", "Sound", "The type of sound it makes.", { "Coin", "Jump", "Laser", "Explosion", "Power up", "Ouch", "Menu blip", "Teleport" }, 0),
                { "length", "Length", "Shorter or longer.", 0, 100, 50 },
                { "slide", "Slide", "Bends the pitch down or up.", -100, 100, 0 },
                { "buzz", "Buzz", "From round and soft to thin and buzzy.", 0, 100, 50 },
                { "wobble", "Wobble", "Shakes the pitch.", 0, 100, 0 },
                { "bits", "Fewer bits", "Older and older consoles.", 0, 100, 35 },
                { "noise", "Noise", "Adds static.", 0, 100, 0 },
                { "repeat", "Repeat", "Plays it again and again, faster and faster.", 0, 100, 0 },
                { "bright", "Bright", "Turn down to make it sound far away.", 0, 100, 90 },
                { "echo", "Echo", "A small echo in time with your song.", 0, 100, 0 },
            },
            {
                { "Got A Coin", "Bling.", {} },
                { "Jump", "Boing.", { { "sound", 1 } } },
                { "Pew Pew", "A tiny laser.", { { "sound", 2 }, { "output", 5.5f } } },
                { "Boss Dies", "A big crunchy explosion.", { { "sound", 3 }, { "length", 80 }, { "bits", 55 }, { "pitch", -5 }, { "output", -2 } } },
                { "Level Up", "You did it!", { { "sound", 4 }, { "echo", 25 }, { "output", -1.5f } } },
                { "Ouch", "You lost a heart.", { { "sound", 5 }, { "output", 5 } } },
                { "Menu", "Tiny click for busy beats.", { { "sound", 6 }, { "length", 25 }, { "output", 5 } } },
                { "Beam Me Up", "Long and strange.", { { "sound", 7 }, { "length", 75 }, { "wobble", 35 }, { "echo", 35 } } },
            }, { "Controls" }, true, 0, 118, 0 };
        return i;
    }

    // Everything that makes one sound different from the next.
    struct Recipe { int wave = 0; float hz = 60, slide = 0, curve = 0, jumpAt = 9, jump = 0, jump2 = 0, hold = 0.1f, fall = 0.2f, duty = 0.5f, dutyMove = 0, vib = 0, vibHz = 8, noise = 0, crackle = 9000, arp = 0; };
    static Recipe recipe (int type, juce::uint32 s)
    {
        juce::Random r ((juce::int64) s * 6151 + type * 97 + 11); r.nextInt(); auto f = [&] (float a, float b) { return a + (b - a) * r.nextFloat(); }; Recipe q;
        switch (type)
        {
            case 0: q = { r.nextInt (2), f (74, 90), 0, 0, f (0.05f, 0.09f), (float) (r.nextBool() ? 5 : r.nextBool() ? 7 : 4), 0, 0.09f, f (0.18f, 0.35f), f (0.3f, 0.5f) }; break;
            case 1: q = { r.nextInt (2), f (54, 66), f (14, 30), -f (0, 25), 9, 0, 0, f (0.08f, 0.16f), f (0.08f, 0.2f), f (0.25f, 0.5f) }; break;
            case 2: q = { r.nextInt (3), f (82, 100), -f (60, 170), f (0, 120), 9, 0, 0, f (0.04f, 0.12f), f (0.06f, 0.18f), f (0.15f, 0.5f), f (-0.5f, 0.5f) }; break;
            case 3: q = { 3, f (40, 62), -f (8, 30), 0, 9, 0, 0, f (0.08f, 0.2f), f (0.3f, 0.6f), 0.5f, 0, f (0, 3), f (6, 18), 1.0f, f (900, 5000) }; break;
            case 4: q = { r.nextInt (2), f (60, 72), f (0, 12), 0, f (0.07f, 0.1f), 4, 7, 0.25f, f (0.2f, 0.35f), f (0.25f, 0.5f), 0, f (0, 0.4f), f (6, 12), 0, 9000, 1 }; break;
            case 5: q = { r.nextInt (2) + 1, f (52, 70), -f (25, 70), 0, 9, 0, 0, f (0.03f, 0.08f), f (0.1f, 0.22f), f (0.2f, 0.5f), 0, 0, 8, f (0.1f, 0.6f), f (3000, 9000) }; break;
            case 6: q = { r.nextInt (2), f (72, 92), 0, 0, r.nextBool() ? 0.03f : 9.0f, 12, 0, 0.03f, f (0.03f, 0.07f), f (0.15f, 0.5f) }; break;
            default: q = { r.nextInt (3), f (50, 66), f (10, 40), f (-90, 90), 9, 0, 0, f (0.3f, 0.5f), f (0.2f, 0.4f), f (0.2f, 0.5f), f (-0.6f, 0.6f), f (3, 10), f (9, 32) }; break;
        }
        return q;
    }

    void prepare (double rate) override { for (auto& v : voices) v = {}; for (int c = 0; c < 2; ++c) { lp[c].reset(); echoes[c].prepare ((int) (rate * 1.2)); } noise = {}; count = stamp = 0; clock = 1.0f; held = 0.0f; }
    void noteOn (int note, float vel) override { if (count < 16) queue[count++] = { note, vel }; }
    void presetChosen (int k) override { seed = (juce::uint32) (k * 5 + 1); }
    void surprise (juce::Random& r) override { seed = (juce::uint32) r.nextInt (1000000); }

    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        if (try_.exchange (false)) noteOn (60, 0.9f);
        for (int k = 0; k < count; ++k) { auto* b = &voices[0]; for (auto& x : voices) { if (! x.on) { b = &x; break; } if (x.stamp < b->stamp) b = &x; } *b = {}; b->on = true; b->note = queue[k].first; b->vel = 0.4f + 0.6f * queue[k].second; b->stamp = ++stamp; }
        count = 0; const auto q = recipe ((int) v[sound], seed.load (std::memory_order_relaxed));
        std::fill (l, l + n, 0.0f); std::fill (r, r + n, 0.0f); const float dt = 1.0f / (float) sr, len = std::pow (6.0f, v[length] / 50.0f - 1.0f), hold = q.hold * len, fall = q.fall * len, duty = juce::jlimit (0.04f, 0.5f, q.duty * std::exp2 (1.0f - v[buzz] / 50.0f)), nzAmt = std::max (q.noise, v[noiseAmt] / 100.0f), total = hold + fall * 1.6f;
        for (auto& x : voices)
        {
            if (! x.on) continue;
            for (int i = 0; i < n; ++i)
            {
                const float a = x.age; float st = q.hz + (float) (x.note - 60) + v[pitch] + q.slide * a / std::max (0.3f, len) + q.curve * a * a + v[slide] * 0.6f * a / len; if (a > q.jumpAt * len) st += q.jump; if (q.jump2 > 0 && a > 2.0f * q.jumpAt * len) st += q.jump2 - q.jump; if (q.arp > 0 && a > 3.0f * q.jumpAt * len) st += 12.0f - q.jump2;
                st += std::sin (kTau * a * q.vibHz) * (q.vib + v[wobble] / 100.0f * 7.0f); if (st < 14.0f) { x.on = false; break; }
                const float inc = std::min (0.45f, noteToHz (std::min (st, 135.0f)) * dt); x.p = wrapF (x.p + inc); const float d = juce::jlimit (0.05f, 0.95f, duty + q.dutyMove * a);
                x.np += std::min (1.0f, q.crackle * std::exp2 (v[pitch] / 12.0f + (float) (x.note - 60) / 12.0f) * (q.wave == 3 ? std::exp (-a * 2.5f / len) : 1.0f) * dt); if (x.np >= 1.0f) { x.np -= 1.0f; x.nz = noise.next(); }
                float s = q.wave == 0 ? pulseWave (x.p, d, inc) : q.wave == 1 ? lerp (4.0f * std::abs (x.p - 0.5f) - 1.0f, pulseWave (x.p, d, inc), v[buzz] / 140.0f) : q.wave == 2 ? lerp (std::sin (kTau * x.p), sawWave (x.p, inc), 0.3f + 0.7f * v[buzz] / 100.0f) : pulseWave (x.p, d, inc) * 0.35f;
                s = q.wave == 3 ? s + x.nz * 1.1f : lerp (s, x.nz, nzAmt * 0.75f);
                const float env = a < hold ? 1.0f : std::exp (-(a - hold) / fall * 3.2f) * (1.0f - clamp01 ((a - hold - fall) / (fall * 0.6f)));
                l[i] += s * env * x.vel * clamp01 (a * 1500.0f) * 0.42f; x.age += dt;
                if (x.age > total * std::pow (1.0f - 0.7f * v[repeat] / 100.0f, 0.5f + 0.5f * (float) x.again)) { if (v[repeat] > 1.0f && x.again < 12) { ++x.again; x.age = 0.0f; x.vel *= 0.9f; } else if (x.age > total) { x.on = false; break; } }
            }
        }
        const float b = v[bits] / 100.0f, steps = std::exp2 (9.0f - 6.5f * b), keep = std::min (1.0f, 48000.0f * std::pow (0.12f, b) * dt), gap = (float) std::min (1.1 * sr, 0.5 / t.beatsPerSample), e = v[echo] / 100.0f;
        for (auto& f : lp) f.set (sr, 700.0f * std::pow (28.0f, v[bright] / 100.0f), 0.7f);
        for (int i = 0; i < n; ++i)
        {
            clock += keep; if (clock >= 1.0f) { clock = keep >= 1.0f ? 0.0f : clock - 1.0f; held = std::round (l[i] * steps) / steps; }
            const float x = lp[0].lowpass (held), a = echoes[0].read (gap), c = echoes[1].read (gap); echoes[0].push (x + c * 0.5f); echoes[1].push (a * 0.8f);
            l[i] = softCeiling (x + a * e * 0.7f); r[i] = softCeiling (x + c * e * 0.7f);
        }
    }

    void save (juce::ValueTree& t) override { t.setProperty ("seed", (int) seed.load(), nullptr); }
    void load (const juce::ValueTree& t) override { seed = (juce::uint32) (int) t.getProperty ("seed", 1); }
    std::unique_ptr<juce::Component> createExtra (FxProcessor& p) override { return std::make_unique<Panel> (*this, p); }
    juce::AudioBuffer<float> one (const std::vector<float>& v) { GameSounds c; c.seed = seed.load(); c.sr = 48000.0; c.prepare (48000.0); c.noteOn (60, 0.95f); juce::AudioBuffer<float> b (2, 48000 * 4); b.clear(); Transport t; t.bpm = 140.0; t.beatsPerSample = 140.0 / (60.0 * 48000.0); for (int s = 0; s + 32 <= b.getNumSamples(); s += 32) c.process (b.getWritePointer (0, s), b.getWritePointer (1, s), 32, v.data(), t); int end = b.getNumSamples() - 1; while (end > 2000 && std::abs (b.getSample (0, end)) < 0.0008f && std::abs (b.getSample (1, end)) < 0.0008f) --end; b.setSize (2, end + 64, true); return b; }
    std::atomic<juce::uint32> seed { 1 }; std::atomic<bool> try_ { false };

private:
    struct Voice { bool on = false; int note = 60, stamp = 0, again = 0; float vel = 1, age = 0, p = 0, np = 1, nz = 0; };
    class Panel : public juce::Component, private juce::Timer
    {
    public:
        Panel (GameSounds& e, FxProcessor& p) : engine (e), proc (p), wav ("Drag audio", "This sound as a WAV file.", [this] { return writeWavFile (engine.one (valuesOf (proc)), 48000.0, dragFile ("Game sound " + juce::String (GameSounds::info().params[sound].choices[(size_t) juce::roundToInt (getControl (proc, "sound"))]) + " " + juce::String ((int) engine.seed.load() % 10000) + ".wav")); })
        {
            auto set = [this] (juce::TextButton& b, const juce::String& h, std::function<void()> f) { b.setTooltip (h); b.onClick = std::move (f); addAndMakeVisible (b); };
            set (back, "Go back to the last one.", [this] { if (old.empty()) return; engine.seed = old.back(); old.pop_back(); engine.try_ = true; });
            set (fresh, "Makes a new sound of the same type.", [this] { old.push_back (engine.seed.load()); engine.seed = (juce::uint32) juce::Random::getSystemRandom().nextInt (1000000); engine.try_ = true; });
            set (again, "Hear it.", [this] { engine.try_ = true; }); addAndMakeVisible (wav); timerCallback(); startTimerHz (10);
        }
        void resized() override { auto r = getLocalBounds().withTrimmedRight (4); layRow (r.removeFromBottom (40), { &back, &again, &fresh, &wav }, 10); r.removeFromBottom (8); area = r; }
        void paint (juce::Graphics& g) override
        {
            g.setColour (colours::tealLt); g.fillRoundedRectangle (area.toFloat(), 12.0f); const auto r = area.toFloat().reduced (8.0f, 5.0f); const int n = shape.getNumSamples();
            if (n > 0) { g.setColour (colours::ink); for (float q = 0; q < r.getWidth(); q += 6.0f) { const int from = (int) ((float) n * q / r.getWidth()), m = std::max (1, std::min (n - from, (int) ((float) n * 6.0f / r.getWidth()))); const float h = std::max (2.0f, std::round (shape.getMagnitude (0, from, m) * r.getHeight() / 8.0f) * 4.0f); g.fillRect (r.getX() + q, r.getCentreY() - h, 5.0f, h * 2.0f); } }
            g.setColour (colours::ink); g.drawRoundedRectangle (area.toFloat().reduced (1.0f), 12.0f, 2.5f);
        }
    private:
        void timerCallback() override { auto v = valuesOf (proc); if (v == was && engine.seed == wasSeed) return; was = v; wasSeed = engine.seed; shape = engine.one (v); repaint(); }
        GameSounds& engine; FxProcessor& proc; juce::TextButton back { "Back" }, again { "Play" }, fresh { "New sound" }; DragButton wav; juce::Rectangle<int> area; juce::AudioBuffer<float> shape; std::vector<float> was; juce::uint32 wasSeed = 0; std::vector<juce::uint32> old;
    };
    std::array<Voice, kVoices> voices; Filter lp[2]; Delay echoes[2]; Noise noise; std::pair<int, float> queue[16]; int count = 0, stamp = 0; float clock = 1.0f, held = 0.0f;
};
} // namespace msg::fx
