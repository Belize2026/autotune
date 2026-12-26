#pragma once
#include "fx/Amp.h"

namespace msg::fx
{
// A guitar and amp you play with one finger.
class SceneGuitar : public Engine
{
public:
    enum { gain, shape, mute, strum, tune, pick, amp, tight, cab, middle, twin, howl, room };
    static constexpr int kStrings = 24;

    static const Info& info()
    {
        static const Info i {
            "Scene Guitar", "A loud guitar you play with one finger. One key plays a whole power chord. Press softly for the short, chuggy sound.",
            {
                { "gain", "Gain", "How distorted the amp is.", 0, 100, 65, "%" },
                choice ("shape", "One key plays", "What you get from a single key.", { "One note", "Power chord", "Big power chord", "Octaves", "Sad chord", "Happy chord" }, 1),
                { "mute", "Chug", "Presses on the strings, for the short chuggy sound. Soft key presses always chug.", 0, 100, 0 },
                { "strum", "Strum", "The time between the first and last string.", 0, 60, 8, "ms" },
                choice ("tune", "Tuning", "Lower is heavier.", { "Bass guitar", "Very low", "Low", "Normal" }, 2),
                { "pick", "Pick", "Soft thumb, or hard plastic pick.", 0, 100, 65 },
                choice ("amp", "Amp", "The type of amp.", Amp::names(), 2, 1),
                { "tight", "Tight low end", "Turn up for fast riffs. Turn down for a huge slow sound.", 0, 100, 55, "", {}, 1 },
                choice ("cab", "Speaker", "The box the sound comes out of.", Amp::cabs(), 2, 1),
                { "middle", "Middle", "Low is the scooped metal sound. High cuts through.", 0, 100, 45, "", {}, 1 },
                { "twin", "Two guitars", "Records it twice, one on each side.", 0, 100, 100, "", {}, 1 },
                { "howl", "Howl", "Held notes slowly turn into feedback.", 0, 100, 0, "", {}, 1 },
                { "room", "Room", "The space around the amp.", 0, 100, 12, "", {}, 1 },
            },
            {
                { "Scene Kid Chords", "Two loud guitars, left and right.", {} },
                { "Breakdown Chug", "Low, tight and mean.", { { "tune", 1 }, { "mute", 80 }, { "gain", 85 }, { "tight", 80 }, { "middle", 30 }, { "strum", 2 }, { "output", 1.5f } } },
                { "Clean Emo", "Sparkly and sad.", { { "amp", 0 }, { "gain", 25 }, { "shape", 4 }, { "strum", 35 }, { "room", 40 }, { "tune", 3 }, { "cab", 1 } } },
                { "Lead Scream", "One note that howls.", { { "shape", 0 }, { "howl", 70 }, { "tune", 3 }, { "gain", 80 }, { "middle", 70 }, { "room", 30 }, { "output", -3 } } },
                { "Fuzz Bass", "Fills the whole low end.", { { "tune", 0 }, { "shape", 3 }, { "amp", 3 }, { "gain", 70 }, { "tight", 5 }, { "twin", 30 } } },
                { "Pop Punk", "Crunchy and happy.", { { "amp", 1 }, { "gain", 70 }, { "tune", 3 }, { "middle", 65 }, { "shape", 2 }, { "output", -4.5f } } },
                { "Broken Radio Riff", "Tiny and far away.", { { "cab", 3 }, { "amp", 5 }, { "gain", 75 }, { "twin", 0 }, { "output", -3.5f } } },
            }, { "Guitar", "Amp" }, true, 0 };
        return i;
    }

    void prepare (double rate) override
    {
        for (auto& s : strings) { s = {}; s.d.prepare ((int) (rate / 20.0)); }
        box.prepare (rate); air.prepare (rate); noise = {}; stamp = 0; bend = howlAmt = wake = 0.0f; count = 0;
        for (auto& f : body) f.reset();
    }
    int latency() const override { return box.latency(); }
    void noteOn (int note, float vel) override { if (count < 16) queue[count++] = { note, vel }; }
    void noteOff (int note) override { for (auto& s : strings) if (s.key == note) s.held = false; }
    void allNotesOff() override { for (auto& s : strings) s.held = false; }
    void pitchBend (float st) override { bend = st; }

    void process (float* l, float* r, int n, const float* v, const Transport&) override
    {
        for (int k = 0; k < count; ++k) play (queue[k].first, queue[k].second, v);
        count = 0;
        const float hard = v[pick] / 100.0f, two = v[twin] / 100.0f; float loudest = 0.0f;
        for (int i = 0; i < n; ++i)
        {
            float g[2] {};
            for (auto& s : strings)
            {
                if (s.key < 0) continue;
                if (s.wait > 0) { --s.wait; continue; }
                const float len = (float) sr / noteToHz (s.note + bend + s.off * (1.0f + std::exp (-s.age * 14.0f) * 2.5f)) - s.lag - 1.0f;
                float in = 0.0f;
                if (s.pluck > 0.0f)
                {
                    // A burst one string long, brighter with a harder pick, with a notch where the pick touches.
                    in = noise.next() * 0.7f + (s.pluck > 0.5f ? 0.5f : -0.5f); s.pluck -= 1.0f / len;
                    s.soft += (in - s.soft) * (0.08f + 0.85f * hard * hard * s.vel); in = s.soft * s.vel;
                }
                const float y = s.d.read (std::max (3.0f, len));
                s.damp += (y - s.damp) * s.bright; const float loop = s.damp * (s.held ? s.keep : s.keep * 0.982f);
                s.d.push (in + loop);
                s.age += 1.0f / (float) sr; s.env += (std::abs (y) - s.env) * 0.001f;
                g[s.side] += (y - 0.55f * s.d.read (std::max (3.0f, len * 0.13f))) * 0.55f;
                if (s.age > 0.3f && s.env < 0.0002f) s.key = -1;
            }
            const float x = g[0], y = g[1];
            wake = std::max (wake * (1.0f - 6.0f / (float) sr), std::abs (x) + std::abs (y));
            l[i] = lerp (0.7f * (x + y), x * 1.15f, two) ; r[i] = lerp (0.7f * (x + y), y * 1.15f, two);
            loudest = std::max (loudest, std::abs (l[i]));
        }
        for (int c = 0; c < 2; ++c) body[c].set (sr, 190.0f, 0.8f);
        for (int i = 0; i < n; ++i) { l[i] = body[0].bell (l[i], 1.35f); r[i] = body[1].bell (r[i], 1.35f); }
        // Feedback: the amp slowly pushes the string it hears back to life.
        howlAmt += (v[howl] / 100.0f - howlAmt) * 0.05f;
        if (howlAmt > 0.01f) for (auto& s : strings) if (s.key >= 0 && s.held && s.wait == 0) s.keep = std::min (0.99995f, s.keep + (0.99995f - s.keep) * 0.02f * howlAmt * (float) n / 32.0f), s.bright = std::max (0.25f, s.bright - 0.0008f * howlAmt);
        box.process (l, r, n, (int) v[amp], v[gain] / 100.0f, v[tight] / 100.0f, 0.6f, v[middle] / 100.0f, 0.58f, (int) v[cab]);
        const float w = v[room] / 100.0f;
        for (int i = 0; i < n; ++i)
        {
            const float shut = clamp01 (wake * 60.0f);             // closes the hiss of the amp when nothing rings
            const float a = l[i] * shut * 0.55f, b = r[i] * shut * 0.55f; float ra, rb; air.process (a, b, 1.1f, 0.5f, 0.55f, ra, rb);
            l[i] = softCeiling (a + ra * w); r[i] = softCeiling (b + rb * w);
        }
    }

private:
    struct String { Delay d; int key = -1, side = 0, wait = 0, stamp = 0; float note = 40, off = 0, vel = 1, pluck = 0, soft = 0, damp = 0, bright = 0.6f, keep = 0.998f, lag = 0, age = 0, env = 1; bool held = false; };

    void play (int key, float vel, const float* v)
    {
        static const int shapes[6][5] = { { 0, 99, 99, 99, 99 }, { 0, 7, 12, 99, 99 }, { 0, 7, 12, 19, 24 }, { 0, 12, 99, 99, 99 }, { 0, 7, 12, 15, 19 }, { 0, 7, 12, 16, 19 } }, down[] = { -24, -19, -12, 0 };
        for (auto& s : strings) if (s.key >= 0) { s.held = false; if (s.key == key) s.keep = std::min (s.keep, 0.9f); }
        const float chug = std::max (v[mute] / 100.0f, vel < 0.45f ? 0.8f : 0.0f);
        for (int k = 0; k < 5; ++k)
        {
            const int st = shapes[(int) v[shape]][k]; if (st > 90) break;
            for (int side = 0; side < 2; ++side)
            {
                auto* s = &strings[0]; for (auto& q : strings) { if (q.key < 0) { s = &q; break; } if (q.stamp < s->stamp) s = &q; }
                float note = (float) (key + down[(int) v[tune]] + st); while (note < 21.0f) note += 12.0f;
                s->d.reset(); s->key = key; s->side = side; s->note = note; s->off = noise.next() * 0.05f + (side ? 0.03f : -0.03f); s->vel = 0.45f + 0.55f * vel; s->held = true; s->pluck = 1.0f; s->soft = s->damp = 0.0f; s->age = 0.0f; s->env = 1.0f; s->stamp = ++stamp;
                s->wait = (int) (sr * 0.001 * ((double) v[strum] * k / 4.0 + side * (3.0 + 5.0 * noise.next01())));
                const float hz = noteToHz (note), full = std::pow (10.0f, -3.0f / (hz * 5.5f)), dead = std::pow (10.0f, -3.0f / (hz * 0.16f));
                s->keep = lerp (full, dead, chug > 0.01f ? 0.35f + 0.65f * chug : 0.0f);
                const float cut = std::min ((float) sr * 0.42f, lerp (9000.0f, 1400.0f, std::sqrt (chug)));
                s->bright = 1.0f - std::exp (-kTau * cut / (float) sr); s->lag = (1.0f - s->bright) / s->bright;      // the filter delays the string a little, so shorten it
            }
        }
    }

    std::array<String, kStrings> strings; Amp box; Room air; Noise noise; Filter body[2];
    std::pair<int, float> queue[16]; int count = 0, stamp = 0; float bend = 0.0f, howlAmt = 0.0f, wake = 0.0f;
};
} // namespace msg::fx
