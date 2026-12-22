#pragma once
#include "fx/Parts.h"
#include "msg/Theme.h"

namespace msg::fx
{
// Fresh drum breaks in the old funk style, cut up in time with your song. All made here, so nothing to clear.
class BreakMachine : public Engine
{
public:
    enum { chaos, which, play, speed, stutter, backwards, rise, pitch, follow, tight, crunch, filter, kick, room };
    static constexpr int kSlices = 32, kBreaks = 8;
    static constexpr double kRate = 44100.0, kBpm = 165.0;

    static const Info& info()
    {
        static const Info i {
            "Break Machine", "Old school drum breaks, cut to pieces in time with your song. For breakcore, jungle and hyperpop. They are made here, so there is nothing to clear.",
            {
                { "chaos", "Chaos", "How often it jumps to a different piece of the break.", 0, 100, 30, "%" },
                choice ("break", "Break", "The drum loop it cuts up.", { "Classic", "Funky", "Rolling", "Ride", "Two step", "Busy", "Half time", "Stomp" }, 0),
                choice ("play", "Play", "When it plays. With Only my notes, each key plays one piece from C1 up.", { "With my DAW", "All the time", "Only my notes" }, 0),
                choice ("speed", "Speed", "Fits it to your song.", { "Half", "Normal", "Double" }, 1),
                { "stutter", "Stutter", "Fast machine gun repeats.", 0, 100, 20 },
                { "backwards", "Backwards", "Plays some pieces in reverse.", 0, 100, 10 },
                { "rise", "Rising rolls", "Repeats climb up in pitch.", 0, 100, 30 },
                { "pitch", "Pitch", "Higher or lower drums.", -12, 12, 0, "st", {}, 1 },
                onOff ("follow", "Old sampler speed", "A faster song also makes the drums higher, like old jungle records.", false, 1),
                { "tight", "Tight", "Cuts each piece shorter.", 0, 100, 10, "", {}, 1 },
                { "crunch", "Crunch", "Old sampler grit.", 0, 100, 30, "", {}, 1 },
                { "filter", "Filter", "Left is muffled, right is thin. The middle is off.", -100, 100, 0, "", {}, 1 },
                { "kick", "Deep kick", "Adds a deep modern kick under the old one.", 0, 100, 25, "", {}, 1 },
                { "room", "Room", "The space around the kit.", 0, 100, 15, "", {}, 1 },
            },
            {
                { "Classic Break", "Mostly normal, with a few cuts.", {} },
                { "Breakcore", "Completely out of control.", { { "chaos", 85 }, { "stutter", 80 }, { "backwards", 35 }, { "rise", 70 }, { "crunch", 60 }, { "break", 5 } } },
                { "Jungle 1994", "Rolling and high.", { { "break", 2 }, { "follow", 1 }, { "chaos", 40 }, { "stutter", 25 }, { "pitch", 2 }, { "kick", 45 }, { "crunch", 45 } } },
                { "Cute Break", "Small, clean and high.", { { "break", 4 }, { "pitch", 7 }, { "chaos", 20 }, { "crunch", 0 }, { "filter", 25 }, { "kick", 0 } } },
                { "Slow And Heavy", "Half time for sad parts.", { { "speed", 0 }, { "break", 6 }, { "chaos", 10 }, { "pitch", -3 }, { "crunch", 55 }, { "room", 40 }, { "kick", 60 } } },
                { "Leave It Alone", "The break with no cuts at all.", { { "chaos", 0 }, { "stutter", 0 }, { "backwards", 0 }, { "crunch", 10 } } },
                { "Through The Wall", "Next door has good taste.", { { "filter", -70 }, { "room", 50 }, { "chaos", 25 } } },
            }, { "Break", "Sound" }, true, 0, 190, 0 };
        return i;
    }

    using Loop = std::array<std::vector<float>, 2>;
    // Two bars of each break, played once by a made-up drummer and kept.
    static const std::array<Loop, kBreaks>& loops() { static const auto all = [] { std::array<Loop, kBreaks> a; for (int k = 0; k < kBreaks; ++k) a[(size_t) k] = record (k); return a; }(); return all; }

    BreakMachine() { loops(); }
    void prepare (double rate) override
    {
        os.prepare(); rm.prepare (rate); for (int c = 0; c < 2; ++c) { lo[c].reset(); hi[c].reset(); held[c] = 0.0f; } step = -1; cur = {}; kickEnv = kickPhase = 0.0f; kickAge = 1.0f; hold = 1.0f; count = 0; shown = -1;
    }
    int latency() const override { return os.latency(); }
    void noteOn (int note, float vel) override { if (count < 16) queue[count++] = { note, vel }; }
    void presetChosen (int k) override { seed = (juce::uint32) (k * 101 + 7); }
    void surprise (juce::Random& r) override { seed = (juce::uint32) r.nextInt (1000000); }

    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        bpm.store (t.bpm, std::memory_order_relaxed);
        breakNow = (int) v[which];
        const auto& loop = loops()[(size_t) v[which]]; const double total = (double) loop[0].size(), part = total / kSlices;
        const int mode = (int) v[play]; const bool run = mode == 1 || (mode == 0 && t.playing); if (! run) { step = -1; }
        static const double speeds[] = { 0.5, 1.0, 2.0 }; const double rateNow = speeds[(int) v[speed]];
        const double natural = kRate / sr, songSpeed = t.bpm * rateNow / kBpm, base = natural * std::exp2 (v[pitch] / 12.0) * (v[follow] > 0.5f ? songSpeed : 1.0);
        const double samplesPerStep = 0.25 / (t.beatsPerSample * rateNow);
        for (int k = 0; k < count; ++k) go (((queue[k].first - 36) % kSlices + kSlices) % kSlices, queue[k].second, part, 1, false, false, samplesPerStep * 4.0, 0.0f);
        count = 0;
        for (int i = 0; i < n; ++i)
        {
            if (run)
            {
                const auto now = (juce::int64) std::floor ((t.ppq + t.beatsPerSample * i) * 4.0 * rateNow + 1.0e-7);
                if (now != step) { step = now; next (now, v, part, samplesPerStep); }
            }
            float s[2] {};
            if (cur.on)
            {
                const double at = cur.back ? cur.start + part * cur.span - cur.pos : cur.start + cur.pos;
                const float fade = std::min (1.0f, (float) std::min (cur.age, cur.life - cur.age) / (float) (sr * 0.0015));
                for (int c = 0; c < 2; ++c) s[c] = read (loop[(size_t) c], at) * std::max (0.0f, fade) * cur.vel;
                cur.pos += base * cur.speed; cur.age += 1.0;
                if (cur.age >= cur.life || cur.pos >= part * cur.span) { if (cur.left > 0) { --cur.left; cur.pos = 0.0; cur.age = 0.0; cur.speed *= cur.climb; cur.vel *= 0.94f; } else cur.on = false; }
            }
            kickAge += 1.0f / (float) sr; kickPhase = wrapF (kickPhase + (46.0f + 130.0f * std::exp (-kickAge * 32.0f)) / (float) sr); kickEnv *= fallFor (sr, 0.11);
            const float k = std::sin (kTau * kickPhase) * kickEnv * clamp01 (kickAge * 1200.0f) * v[kick] / 100.0f * 0.9f;
            l[i] = s[0] * 0.95f + k; r[i] = s[1] * 0.95f + k;
        }
        const float cr = v[crunch] / 100.0f, drive = 1.0f + cr * cr * 9.0f, trim = 1.0f / std::pow (drive, 0.55f), f = v[filter] / 100.0f, w = v[room] / 100.0f, stepHold = cr > 0.02f ? std::min (1.0f, 40000.0f * std::pow (0.22f, cr) / (float) sr) : 1.0f;
        os.process (l, r, n, [=] (float s, int) { return std::tanh (s * drive) * trim; });
        for (int c = 0; c < 2; ++c) { lo[c].set (sr, 20000.0f * std::pow (0.02f, std::max (0.0f, -f)), 0.8f); hi[c].set (sr, 20.0f * std::pow (60.0f, std::max (0.0f, f)), 0.8f); }
        for (int i = 0; i < n; ++i)
        {
            hold += stepHold; if (hold >= 1.0f) { hold = stepHold >= 1.0f ? 0.0f : hold - 1.0f; held[0] = l[i]; held[1] = r[i]; }
            const float a = hi[0].highpass (lo[0].lowpass (held[0])), b = hi[1].highpass (lo[1].lowpass (held[1])); float ra, rb; rm.process (a * w, b * w, 1.0f, 0.4f, 0.6f, ra, rb);
            l[i] = softCeiling (a + ra * 1.4f); r[i] = softCeiling (b + rb * 1.4f);
        }
    }

    void save (juce::ValueTree& t) override { t.setProperty ("seed", (int) seed.load(), nullptr); }
    void load (const juce::ValueTree& t) override { seed = (juce::uint32) (int) t.getProperty ("seed", 7); }
    std::unique_ptr<juce::Component> createExtra (FxProcessor& p) override { return std::make_unique<Panel> (*this, p); }
    std::atomic<juce::uint32> seed { 7 }; std::atomic<int> shown { -1 }; std::atomic<double> bpm { 165.0 };

private:
    struct Piece { bool on = false, back = false; double start = 0, pos = 0, age = 0, life = 0, span = 1, speed = 1, climb = 1; int left = 0; float vel = 1; };

    static float read (const std::vector<float>& x, double at)
    {
        const auto n = (int) x.size(); const int i = (int) std::floor (at); const float f = (float) (at - i);
        auto p = [&] (int k) { return x[(size_t) (((k % n) + n) % n)]; };
        const float y0 = p (i - 1), y1 = p (i), y2 = p (i + 1), y3 = p (i + 2), c1 = 0.5f * (y2 - y0), c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3, c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * f + c2) * f + c1) * f + y1;
    }
    void go (int slice, float vel, double part, int repeats, bool back, bool longer, double life, float climb)
    {
        cur = {}; cur.on = true; cur.back = back; cur.start = part * slice; cur.span = longer ? 2.0 : 1.0; cur.vel = 0.3f + 0.7f * vel; cur.left = repeats - 1; cur.life = life / repeats; cur.climb = std::exp2 (climb / 12.0);
        shown.store (slice, std::memory_order_relaxed);
        if (pattern (breakNow, 0, slice % 32) > 1) { kickEnv = 1.0f; kickAge = 0.0f; kickPhase = 0.0f; }
    }
    void next (juce::int64 now, const float* v, double part, double life)
    {
        const int s = (int) (((now % kSlices) + kSlices) % kSlices);
        juce::uint32 d = ((juce::uint32) (now & 63) + 1u) * 2654435761u ^ (seed.load() * 40503u + 977u); auto dice = [&] { d ^= d << 13; d ^= d >> 17; d ^= d << 5; return (float) (d % 10007u) / 10007.0f; };
        int slice = s; const float strong = s % 4 == 0 ? 0.35f : 1.0f;
        // Jumps land on a piece from the same place in the beat most of the time, so it still grooves.
        if (dice() < v[chaos] / 100.0f * strong) slice = dice() < 0.6f ? (s % 4 + 4 * (int) (dice() * 7.99f)) % kSlices : (int) (dice() * 31.99f);
        const bool back = dice() < v[backwards] / 100.0f * strong; int reps = 1; if (dice() < v[stutter] / 100.0f * 0.45f * (s % 16 > 11 ? 1.8f : 1.0f)) { static const int many[] = { 2, 3, 4, 2, 6, 4 }; reps = many[(int) (dice() * 5.99f)]; }
        const float up = dice() < 0.75f ? 1.0f : -1.0f;
        go (slice, 1.0f, part, reps, back, true, life * (1.0 - 0.85 * v[tight] / 100.0), reps > 1 ? up * v[rise] / 100.0f * 3.5f : 0.0f);
    }

    // 0 kick, 1 snare, 2 hat, 3 open hat or ride. 1 soft (ghost), 2 normal, 3 loud.
    static int pattern (int b, int d, int s)
    {
        static const char* p[kBreaks][4] = {
            { "30200000003200003020000000302000", "00003001010030100000300101000030", "20202020202020202020202020002020", "00000000000000000000000000200000" },
            { "30030020002000303003002000200000", "00103010010031000010301001003013", "22212221222122212221222122212221", "00000000000000200000000000000020" },
            { "30300000003000003030000000300020", "00003001000030010000300100013011", "21212121212121212121212121212121", "00000000000000000000000000000000" },
            { "30000020003000003000002000300200", "00003000010030010000300001003001", "00000000000000000000000000000000", "30202020302020203020202030202020" },
            { "30000000003000003000000000300000", "00003000000030000000300001003001", "20202020202020202020202020202020", "00000000000000200000000000000000" },
            { "30020030020030023002003002003002", "10103101101131101010310110113133", "21222122212221222122212221222122", "00000020000000000000002000000000" },
            { "30000000000020003000000200002000", "00000000300000010000000030000101", "20002000200020002000200020002020", "00000000000000000000000000000000" },
            { "30003000300030003000300030003020", "00002000000020000000200000002022", "00200020002000200020002000200020", "00000000000000000000000000000000" },
        };
        return p[b][d][s] - '0';
    }

    static Loop record (int b)
    {
        const double stepLen = kRate * 15.0 / kBpm; const int n = (int) std::round (stepLen * kSlices);
        Loop out; for (auto& c : out) c.assign ((size_t) n, 0.0f);
        std::vector<float> dry ((size_t) n * 2, 0.0f), metal ((size_t) n * 2, 0.0f); juce::Random rng (b * 31 + 3); static const float loud[] = { 0.0f, 0.22f, 0.7f, 1.0f };
        const float tune = 1.0f + 0.03f * (float) ((b * 3) % 5 - 2);
        for (int d = 0; d < 4; ++d) for (int s = 0; s < kSlices; ++s)
        {
            const int lev = pattern (b, d, s); if (lev == 0) continue;
            const float g = loud[lev] * (0.9f + 0.2f * rng.nextFloat()); const int at = std::max (0, (int) (stepLen * s + (s == 0 ? 0.0 : (rng.nextFloat() - 0.4) * 0.004 * kRate + (s & 1 ? 0.004 * kRate : 0.0))));
            float p1 = 0, p2 = 0, p3 = 0, lp = 0; Filter f; std::array<float, 6> m {};
            f.set (kRate, d == 1 ? 3300.0f : 7000.0f, d == 1 ? 0.6f : 0.8f);
            const int len = (int) (kRate * (d == 0 ? 0.32 : d == 1 ? 0.34 : d == 2 ? 0.09 : 0.5));
            for (int i = 0; i < len; ++i)
            {
                const float t = (float) i / (float) kRate, nz = rng.nextFloat() * 2.0f - 1.0f; float x = 0.0f;
                if (d == 0)      // a kick with a felt beater and a bit of shell
                {
                    p1 = wrapF (p1 + (58.0f + 65.0f * std::exp (-t * 45.0f)) * tune / (float) kRate); p2 = wrapF (p2 + 142.0f * tune / (float) kRate); lp += (nz - lp) * 0.18f;
                    x = std::sin (kTau * p1) * std::exp (-t * 14.0f) * 1.0f + std::sin (kTau * p2) * std::exp (-t * 34.0f) * 0.25f + lp * std::exp (-t * 160.0f) * 0.9f;
                }
                else if (d == 1) // a snare: two drum notes, wires that start a moment later
                {
                    p1 = wrapF (p1 + (196.0f + 30.0f * std::exp (-t * 90.0f)) * tune / (float) kRate); p2 = wrapF (p2 + 331.0f * tune / (float) kRate); p3 = wrapF (p3 + 512.0f * tune / (float) kRate); f.process (nz);
                    const float wires = (f.band * 1.1f + f.high * 0.35f) * (std::exp (-t * 17.0f) * 0.75f + std::exp (-t * 60.0f) * 0.5f) * std::min (1.0f, t * 900.0f);
                    x = (std::sin (kTau * p1) * std::exp (-t * 24.0f) * 0.55f + std::sin (kTau * p2) * std::exp (-t * 32.0f) * 0.35f + std::sin (kTau * p3) * std::exp (-t * 50.0f) * 0.15f) * (0.5f + 0.5f * g) + wires * 0.62f + nz * std::exp (-t * 700.0f) * 0.4f;
                }
                else             // thin metal: many tones that do not agree
                {
                    static const float hz[6] = { 3170, 4211, 5123, 6411, 7703, 9341 }; float y = 0; for (size_t k = 0; k < 6; ++k) { m[k] = wrapF (m[k] + hz[k] * (d == 3 ? 0.83f : 1.0f) / (float) kRate); y += m[k] < 0.5f ? 1.0f : -1.0f; }
                    f.process (nz * 0.8f + y * 0.16f); const float die = d == 2 ? std::exp (-t * 65.0f) : std::exp (-t * 9.0f) * 0.7f + std::exp (-t * 60.0f) * 0.5f; x = f.high * die * 0.38f; if (d == 3) x += std::sin (kTau * m[0] * 1.0f) * std::exp (-t * 12.0f) * 0.03f;
                }
                const int where = at + i; if (where < n * 2) (d >= 2 ? metal : dry)[(size_t) where] += x * g;
            }
        }
        // One room, one tape machine, played round twice so the end rings into the start.
        Room air; air.prepare (kRate); Filter roll[2], thick[2]; for (int c = 0; c < 2; ++c) { roll[c].set (kRate, 11500.0f, 0.6f); thick[c].set (kRate, 220.0f, 0.7f); }
        float squash = 0.0f;
        for (int turn = 0; turn < 2; ++turn) for (int i = 0; i < n; ++i)
        {
            const auto k = (size_t) i; const float x = dry[k] + dry[k + (size_t) n], y = metal[k] + metal[k + (size_t) n]; float a, q; air.process (x + y * 0.7f, x + y * 0.7f, 0.42f, 0.0f, 0.5f, a, q);
            const float s[2] = { x + y * 0.85f + a * 0.75f, x + y * 1.1f + q * 0.75f }; const float big = std::max (std::abs (s[0]), std::abs (s[1])); squash += (big - squash) * (big > squash ? 0.02f : 0.0004f);
            const float g = 1.0f / (0.45f + squash * 0.9f); for (int c = 0; c < 2; ++c) { const float o = std::tanh (roll[c].lowpass (thick[c].bell (s[c], 1.2f)) * g * 0.95f); if (turn == 1) out[(size_t) c][k] = o; }
        }
        return out;
    }

    class Panel : public juce::Component, private juce::Timer
    {
    public:
        Panel (BreakMachine& e, FxProcessor& p) : engine (e), proc (p), wav ("Drag audio", "The cut up break, 4 bars.", [this] { BreakMachine copy; copy.seed = engine.seed.load(); auto v = valuesOf (proc); v[play] = 1.0f; return writeWavFile (renderEngine (copy, v, engine.bpm.load(), 16.0), 48000.0, dragFile ("Break Machine " + juce::String (juce::roundToInt (engine.bpm.load())) + " bpm.wav")); })
        {
            fresh.setTooltip ("Cuts it in a new way. Your knobs stay the same."); fresh.onClick = [this] { engine.seed = (juce::uint32) juce::Random::getSystemRandom().nextInt (1000000); };
            addAndMakeVisible (fresh); addAndMakeVisible (wav); startTimerHz (30);
        }
        void resized() override { auto r = getLocalBounds().withTrimmedRight (4); auto side = r.removeFromRight (190); side.removeFromLeft (10); fresh.setBounds (side.removeFromTop (r.getHeight() / 2 - 4)); side.removeFromTop (8); wav.setBounds (side); area = r; }
        void paint (juce::Graphics& g) override
        {
            g.setColour (colours::soft); g.fillRoundedRectangle (area.toFloat(), 12.0f); const auto& x = loops()[(size_t) juce::jlimit (0, kBreaks - 1, juce::roundToInt (getControl (proc, "break")))][0]; const auto r = area.toFloat().reduced (8.0f, 6.0f); const float w = r.getWidth() / kSlices; const int now = engine.shown.load();
            for (int s = 0; s < kSlices; ++s) { if (s == now) { g.setColour (colours::yellow); g.fillRect (r.getX() + w * (float) s, r.getY(), w, r.getHeight()); } g.setColour (colours::ink.withAlpha (s % 4 == 0 ? 0.5f : 0.15f)); g.fillRect (r.getX() + w * (float) s, r.getY(), 1.5f, r.getHeight()); }
            juce::Path p; for (float q = 0; q < r.getWidth(); q += 2.0f) { const auto from = (size_t) ((float) x.size() * q / r.getWidth()), to = std::min (x.size(), from + x.size() * 2 / (size_t) r.getWidth() + 1); float m = 0; for (auto k = from; k < to; k += 8) m = std::max (m, std::abs (x[k])); const float h = std::max (0.8f, m * r.getHeight() * 0.48f); p.addRectangle (r.getX() + q, r.getCentreY() - h, 1.6f, h * 2.0f); }
            g.setColour (colours::pink); g.fillPath (p); g.setColour (colours::ink); g.drawRoundedRectangle (area.toFloat().reduced (1.0f), 12.0f, 2.5f);
        }
    private:
        void timerCallback() override { repaint (area); }
        BreakMachine& engine; FxProcessor& proc; juce::TextButton fresh { "Cut it again" }; DragButton wav; juce::Rectangle<int> area;
    };

    Oversampled os; Room rm; Filter lo[2], hi[2]; Piece cur; int breakNow = 0; juce::int64 step = -1; float held[2] {}, hold = 1.0f, kickEnv = 0, kickPhase = 0, kickAge = 1.0f; std::pair<int, float> queue[16]; int count = 0;
};
} // namespace msg::fx
