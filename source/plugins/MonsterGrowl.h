#pragma once
#include "fx/More.h"

namespace msg::fx
{
// A bass that talks, screams and eats people.
class MonsterGrowl : public Engine
{
public:
    enum { talk, monster, speed, shape, mouthA, mouthB, metal, squash, dirt, sub, teeth, glide, wide, octave, pump, room };

    static const Info& info()
    {
        static const Info i {
            "Monster Growl", "A bass that talks. Hold a low key and it says yoi, wub and rawr in time with your song.",
            {
                { "talk", "Talk", "How much the mouth moves.", 0, 100, 80, "%" },
                choice ("monster", "Monster", "Who is growling.", { "Yoi", "Robot dog", "Zombie", "Chainsaw", "Laser frog", "Dragon", "Vacuum" }, 0),
                choice ("speed", "Speed", "How fast it talks, in time with your song.", { "1 bar", "1/2", "1/4", "1/4 triplet", "1/8", "1/8 triplet", "1/16" }, 4),
                choice ("shape", "Move", "How the mouth moves.", { "Open and close", "Snap open", "Snap shut", "Two mouths", "Random" }, 0),
                choice ("from", "Mouth starts on", "The first sound.", { "Oo", "Oh", "Ah", "Eh", "Ee" }, 0),
                choice ("to", "Mouth goes to", "The second sound.", { "Oo", "Oh", "Ah", "Eh", "Ee" }, 4),
                { "metal", "Metal", "Harsh, like a broken robot.", 0, 100, 45, "" },
                { "squash", "Squash", "Pushes every part of the sound to the front.", 0, 100, 65, "" },
                { "dirt", "Dirt", "Distorts it.", 0, 100, 45, "" },
                { "sub", "Low end", "A clean low note under the monster.", 0, 100, 65, "", {}, 1 },
                { "teeth", "Teeth", "More top end.", 0, 100, 45, "", {}, 1 },
                { "glide", "Glide", "Slides from note to note.", 0, 500, 40, "ms", {}, 1 },
                { "wide", "Wide", "The low end always stays in the middle.", 0, 100, 45, "", {}, 1 },
                choice ("octave", "Octave", "Moves it up or down.", { "2 down", "1 down", "Normal" }, 2, 1),
                { "pump", "Pump", "Ducks on every beat, like there is a kick.", 0, 100, 0, "", {}, 1 },
                { "room", "Cave", "Where the monster lives.", 0, 100, 8, "", {}, 1 },
            },
            {
                { "Yoi Yoi", "The classic.", { { "output", -2 } } },
                { "Wub Machine", "Slow and heavy.", { { "monster", 6 }, { "speed", 5 }, { "from", 0 }, { "to", 2 }, { "metal", 20 }, { "sub", 90 }, { "output", -1.5f } } },
                { "Robot Dog", "Barks in time.", { { "monster", 1 }, { "shape", 2 }, { "speed", 4 }, { "from", 2 }, { "to", 0 }, { "metal", 70 }, { "output", -1.5f } } },
                { "Zombie Choir", "Groans for a whole bar.", { { "monster", 2 }, { "speed", 1 }, { "from", 1 }, { "to", 3 }, { "room", 45 }, { "dirt", 60 } } },
                { "Chainsaw", "Do not touch.", { { "monster", 3 }, { "speed", 6 }, { "shape", 1 }, { "dirt", 85 }, { "teeth", 80 }, { "metal", 80 }, { "output", -2 } } },
                { "Laser Frog", "Jumps and croaks.", { { "monster", 4 }, { "shape", 4 }, { "speed", 5 }, { "talk", 100 }, { "wide", 75 }, { "output", -2 } } },
                { "Dragon", "Breathes fire.", { { "monster", 5 }, { "speed", 2 }, { "from", 0 }, { "to", 2 }, { "teeth", 70 }, { "dirt", 70 }, { "room", 25 } } },
            }, { "Growl", "Body" }, true, 0 };
        return i;
    }
    void prepare (double rate) override
    {
        os.prepare(); for (auto& s : sides) s = {}; for (auto& s : sides) { s.cut[0].set (rate, 220.0f); s.cut[1].set (rate, 2400.0f); for (auto& e : s.env) { e.setup (rate, 2.0f, 45.0f); e.reset(); } } rm.prepare (rate); noise = {}; stack.fill (-1); held = 0; amp = phase = mod = subP = 0; pitch = goal = 36; beat = 0; bend = 0; f1 = 300; f2 = 800; duck = 1; vel = 1; sawP[0] = sawP[1] = sawP[2] = 0; hp.reset(); dcs[0].reset(); dcs[1].reset(); low.reset(); seen = -1; pick = 0.5f; age = 0;
    }
    int latency() const override { return os.latency(); }
    void noteOn (int note, float velocity) override { if (held < 16) stack[(size_t) held++] = note; goal = (float) note; if (held == 1) { beat = 0; seen = -1; age = 0; if (amp < 0.01f) pitch = goal; } vel = 0.5f + 0.5f * velocity; }
    void noteOff (int note) override { int k = 0; for (int q = 0; q < held; ++q) if (stack[(size_t) q] != note) stack[(size_t) k++] = stack[(size_t) q]; held = k; if (held > 0) goal = (float) stack[(size_t) held - 1]; }
    void allNotesOff() override { held = 0; }
    void pitchBend (float st) override { bend = st; }

    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        static const float vow[5][2] = { { 300, 720 }, { 480, 900 }, { 760, 1250 }, { 560, 1850 }, { 300, 2500 } }; static const double lens[] = { 4, 2, 1, 2.0 / 3.0, 0.5, 1.0 / 3.0, 0.25 };
        // fm: how wild, ratio of the second wave, how much buzz, how sharp the mouth, second fm
        struct M { float fm, ratio, buzz, q, wobble, noise; }; static const M ms[] = { { 1.0f, 2.0f, 0.55f, 5.0f, 0.0f, 0.0f }, { 2.6f, 1.0f, 0.3f, 7.0f, 0.0f, 0.02f }, { 0.9f, 0.5f, 0.8f, 4.0f, 0.5f, 0.12f }, { 3.6f, 3.0f, 0.9f, 3.0f, 0.2f, 0.10f }, { 1.6f, 4.0f, 0.2f, 11.0f, 0.0f, 0.0f }, { 1.8f, 1.5f, 0.7f, 4.5f, 0.35f, 0.25f }, { 0.4f, 1.0f, 1.0f, 3.5f, 0.0f, 0.0f } };
        const auto& m = ms[(int) v[monster]]; const double len = lens[(int) v[speed]]; const float dt = 1.0f / (float) sr, go = v[glide] < 1 ? 1.0f : glideFor (sr, v[glide] * 0.35), met = v[metal] / 100.0f, bite = v[teeth] / 100.0f, w = v[wide] / 100.0f, up = 12.0f * (v[octave] - 2.0f);
        const auto k = floorTo (beat / len); if (k != seen) { seen = k; pick = dice ((juce::uint32) k, 3); } const float x0 = (float) wrap1 (beat / len); float open = 0; switch ((int) v[shape]) { case 0: open = 0.5f - 0.5f * std::cos (kTau * x0); break; case 1: open = std::exp (-x0 * 4.0f); break; case 2: open = x0 * x0; break; case 3: open = k & 1 ? 0.5f - 0.5f * std::cos (kTau * wrapF (x0 * 2)) : 0.5f - 0.5f * std::cos (kTau * x0); break; default: open = pick * (0.6f + 0.4f * std::sin (kPi * x0)); }
        const float d = open * v[talk] / 100.0f; const auto *a = vow[(int) v[mouthA]], *b = vow[(int) v[mouthB]]; const float w1 = a[0] * std::pow (b[0] / a[0], d), w2 = a[1] * std::pow (b[1] / a[1], d), ease = std::min (1.0f, (float) n * dt / 0.006f); f1 += (w1 - f1) * ease; f2 += (w2 - f2) * ease; beat += t.beatsPerSample * n;
        for (int c = 0; c < 2; ++c) { auto& s = sides[c]; const float sp = c == 0 ? 1.0f - 0.06f * w : 1.0f + 0.06f * w; s.f[0].set (sr, f1 * sp, m.q * 0.8f); s.f[1].set (sr, f2 * sp, m.q); s.f[2].set (sr, std::min ((float) sr * 0.4f, (2600.0f + f2 * 0.5f) * sp), m.q * 0.7f); s.top.set (sr, 1400.0f + 2600.0f * d, 0.6f); }
        const float drive = 1.0f + 9.0f * std::pow (v[dirt] / 100.0f, 1.5f), fm = m.fm * (0.3f + 1.6f * met) * (0.45f + 0.9f * d), trim = 0.9f / std::pow (drive, 0.4f);
        float subs[kChunk], level[kChunk];
        for (int i = 0; i < n; ++i)
        {
            pitch += (goal - pitch) * go; age += dt; amp += ((held > 0 ? vel : 0.0f) - amp) * (held > 0 ? 0.008f : 0.0025f); level[i] = amp; wob = wrapF (wob + 27.0f * dt); const float hz = noteToHz (pitch + bend + up + m.wobble * 0.5f * std::sin (kTau * wob)), inc = hz * dt;
            phase = wrapF (phase + inc); mod = wrapF (mod + inc * m.ratio); subP = wrapF (subP + inc); const float md = std::sin (kTau * mod), nz = noise.next() * m.noise; subs[i] = std::sin (kTau * subP);
            for (int c = 0; c < 2; ++c) { auto& s = sides[c]; auto& p = sawP[c]; const float q = inc * (c == 0 ? 1.0f - 0.006f * w : 1.0f + 0.006f * w); p = wrapF (p + q); const float x = (std::sin (kTau * phase + fm * md + (c == 0 ? 0.3f : -0.3f) * w) * (1.0f - 0.5f * m.buzz) + sawWave (p, q) * m.buzz + nz) * 0.7f; const float y = s.f[0].bandpass (x) * 2.0f + s.f[1].bandpass (x) * 2.6f + s.f[2].bandpass (x) * (0.8f + 1.8f * bite) + s.top.highpass (x) * bite * 0.35f + x * 0.12f; (c == 0 ? l : r)[i] = y; }
        }
        os.process (l, r, n, [=] (float x, int) { return std::tanh (x * drive) * trim; });
        // Three parts, each pushed up to the same level.
        const float sq = v[squash] / 100.0f, lowG = v[sub] / 100.0f, pu = v[pump] / 100.0f, wet = v[room] / 100.0f;
        for (int i = 0; i < n; ++i)
        {
            float o[2] = { l[i], r[i] };
            for (int c = 0; c < 2; ++c) { auto& s = sides[c]; float a0, rest, mid, hi; s.cut[0].process (o[c], a0, rest); s.cut[1].process (rest, mid, hi); float part[3] = { a0, mid, hi }; float y = 0; static const float goals[] = { 0.10f, 0.26f, 0.17f }; for (int q = 0; q < 3; ++q) { const float e = s.env[q].process (std::abs (part[q])) + 0.004f; y += part[q] * std::pow (juce::jlimit (0.15f, 7.0f, goals[q] / e), sq * 0.85f); } o[c] = dcs[c].process (y); }
            const float g = level[i]; float x = o[0] * g, y = o[1] * g; const float mid = 0.5f * (x + y); hp.set (sr, 120.0f); low.set (sr, 120.0f); const float lm = low.lowpass (mid); x = x - lm * 0.8f; y = y - lm * 0.8f; const float s = subs[i] * lowG * g * 0.55f; const float du = 1.0f - pu * std::exp (-(float) wrap1 (t.ppq + t.beatsPerSample * i) * 5.0f); duck += (du - duck) * 0.01f;
            float ra, rb; rm.process (x * wet, y * wet, 1.6f, 0.6f, 0.4f, ra, rb); l[i] = softCeiling ((x * 0.75f + s + ra) * duck); r[i] = softCeiling ((y * 0.75f + s + rb) * duck);
        }
        mouth.store (d, std::memory_order_relaxed); loud.store (amp, std::memory_order_relaxed);
    }
    // The monster in the yellow box opens its mouth.
    bool draw (juce::Graphics& g, juce::Rectangle<float> r) override
    {
        const float d = mouth.load() * std::min (1.0f, loud.load() * 2.0f), s = std::min (r.getWidth(), r.getHeight() * 1.4f); auto f = juce::Rectangle<float> (s, r.getHeight()).withCentre (r.getCentre()); g.setColour (colours::teal); g.fillRoundedRectangle (f, 30); g.setColour (colours::ink); g.drawRoundedRectangle (f, 30, 3);
        for (int k = 0; k < 2; ++k) { const auto e = juce::Rectangle<float> (26, 26).withCentre ({ f.getX() + f.getWidth() * (k == 0 ? 0.3f : 0.7f), f.getY() + f.getHeight() * 0.25f }); g.setColour (colours::paper); g.fillEllipse (e); g.setColour (colours::ink); g.drawEllipse (e, 2.5f); g.fillEllipse (e.reduced (8).translated (0, 2)); }
        const float h = 8.0f + f.getHeight() * 0.46f * d; const auto m = juce::Rectangle<float> (f.getWidth() * (0.66f - 0.2f * d), h).withCentre ({ f.getCentreX(), f.getY() + f.getHeight() * 0.68f }); g.setColour (colours::ink); g.fillRoundedRectangle (m, std::min (h * 0.5f, 18.0f)); g.setColour (colours::paper); if (h > 16) for (int k = 0; k < 5; ++k) { juce::Path t; const float w = m.getWidth() / 5.6f, x = m.getX() + m.getWidth() * 0.055f + w * (float) k; t.addTriangle (x, m.getY(), x + w, m.getY(), x + w * 0.5f, m.getY() + std::min (14.0f, h * 0.35f)); g.fillPath (t); } return true;
    }
    std::atomic<float> mouth { 0 }, loud { 0 };
private:
    struct Side { Filter f[3], top; Split cut[2]; Envelope env[3]; };
    Side sides[2]; Oversampled os; Room rm; Noise noise; DcBlock dcs[2]; Filter hp, low; std::array<int, 16> stack {}; int held = 0; juce::int64 seen = -1; double beat = 0; float amp = 0, phase = 0, mod = 0, subP = 0, sawP[3] {}, pitch = 36, goal = 36, bend = 0, f1 = 300, f2 = 800, duck = 1, vel = 1, wob = 0, pick = 0.5f, age = 0;
};
} // namespace msg::fx
