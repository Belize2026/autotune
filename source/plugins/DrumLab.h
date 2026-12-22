#pragma once
#include "fx/Tools.h"
#include "fx/DragOut.h"

namespace msg::fx
{
// A drum machine. Every drum is made from scratch, so there are no samples to clear.
class DrumLab : public Engine
{
public:
    static constexpr int kDrums = 8, kSteps = 16, kOwn = 12;
    enum Drum { Kick, Snare, Clap, Hat, OpenHat, Bass808, Perc, Crash };
    enum { punch, beat, play, swing, rolls, kit, kickTune, kickLength, snareTune, snareSnap, hatLength, bassNote, bassLength, bassDirt, fills, dirt, room,
           vol0, vol1, vol2, vol3, vol4, vol5, vol6, vol7, duck };

    static const Info& info()
    {
        static const Info i {
            "Drum Lab", "A drum machine for hyperpop, scenecore and rave. Press play in your DAW and it plays along. Click the boxes to change the beat.",
            {
                { "punch", "Punch", "How hard everything hits.", 0, 100, 55, "%" },
                choice ("beat", "Beat", "Pick one, then click the boxes to make it yours.",
                        { "Hyperpop", "Trap", "Rage", "House", "Rave", "Scenecore", "Donk", "Breakcore", "Jersey club", "Dembow", "Half time", "Drum and bass", "My own" }, 0),
                choice ("play", "Play", "When the beat plays.", { "With my DAW", "All the time", "Only my notes" }, 0),
                { "swing", "Swing", "Makes it bounce.", 0, 100, 0 },
                { "rolls", "Hat rolls", "Adds fast hat rolls now and then.", 0, 100, 25 },

                choice ("kit", "Kit", "The whole set of sounds.", { "Hyper", "Trap", "Rave", "Hardcore", "Toy", "Garage" }, 0, 1),
                { "kicktune", "Kick tune", "Higher or lower kick.", -12, 12, 0, "st", {}, 1 },
                { "kicklength", "Kick length", "Short and tight, or long and boomy.", 0, 100, 45, "", {}, 1 },
                { "snaretune", "Snare tune", "Higher or lower snare.", -12, 12, 0, "st", {}, 1 },
                { "snaresnap", "Snare snap", "More of the sharp noise.", 0, 100, 55, "", {}, 1 },
                { "hatlength", "Hat length", "Tiny ticks, or long and splashy.", 0, 100, 30, "", {}, 1 },
                choice ("bassnote", "808 note", "The key of your song. You can also play the 808 on keys from C3 up.", keyNames(), 5, 1),
                { "basslength", "808 length", "How long the 808 rings.", 0, 100, 55, "", {}, 1 },
                { "bassdirt", "808 dirt", "Distortion, so phones can play it.", 0, 100, 40, "", {}, 1 },
                onOff ("fills", "Fills", "Adds a small snare fill at the end of every 4 bars.", true, 1),
                { "dirt", "Dirt", "Distorts the whole kit.", 0, 100, 10, "", {}, 1 },
                { "room", "Room", "Puts the kit in a space.", 0, 100, 12, "", {}, 1 },

                { "vol0", "Kick", "Kick volume.", 0, 100, 75, "", {}, 2 },
                { "vol1", "Snare", "Snare volume.", 0, 100, 65, "", {}, 2 },
                { "vol2", "Clap", "Clap volume.", 0, 100, 55, "", {}, 2 },
                { "vol3", "Hat", "Closed hat volume.", 0, 100, 45, "", {}, 2 },
                { "vol4", "Open hat", "Open hat volume.", 0, 100, 45, "", {}, 2 },
                { "vol5", "808", "808 volume.", 0, 100, 70, "", {}, 2 },
                { "vol6", "Perc", "Percussion volume.", 0, 100, 50, "", {}, 2 },
                { "vol7", "Crash", "Crash volume.", 0, 100, 45, "", {}, 2 },
                { "duck", "808 duck", "The 808 gets out of the way of the kick.", 0, 100, 60, "", {}, 2 },
            },
            {
                { "Hyperpop Bounce", "Bright, punchy and quick.", {} },
                { "Trap Night", "Long 808 and busy hats.", { { "beat", 1 }, { "kit", 1 }, { "rolls", 65 }, { "basslength", 80 }, { "kicklength", 25 } } },
                { "Rage Mode", "Distorted 808, fast hats.", { { "beat", 2 }, { "kit", 1 }, { "bassdirt", 85 }, { "dirt", 30 }, { "rolls", 40 } } },
                { "Main Room", "Kick on every beat.", { { "beat", 3 }, { "kit", 2 }, { "rolls", 0 }, { "room", 20 } } },
                { "Rave Warehouse", "Hard and loud.", { { "beat", 4 }, { "kit", 3 }, { "dirt", 40 }, { "kicklength", 75 }, { "rolls", 0 }, { "room", 30 } } },
                { "Scenecore Smash", "Fast breaks under a synth wall.", { { "beat", 5 }, { "kit", 0 }, { "dirt", 25 }, { "punch", 75 } } },
                { "Donk Factory", "Put a donk on it.", { { "beat", 6 }, { "kit", 2 }, { "rolls", 0 }, { "vol6", 85 } } },
                { "Breakcore Panic", "Chaos on purpose.", { { "beat", 7 }, { "kit", 5 }, { "rolls", 90 }, { "dirt", 45 }, { "punch", 80 } } },
                { "Jersey Bed Squeak", "The five kick bounce.", { { "beat", 8 }, { "kit", 0 }, { "rolls", 10 } } },
                { "Toy Box", "Small and cute.", { { "beat", 0 }, { "kit", 4 }, { "punch", 25 }, { "bassdirt", 0 }, { "room", 25 } } },
            }, { "Beat", "Drums", "Volumes" }, true, 0, 338, 0 };
        return i;
    }

    static const char* drumName (int d) { static const char* n[] = { "Kick", "Snare", "Clap", "Hat", "Open hat", "808", "Perc", "Crash" }; return n[d]; }
    // The note numbers most drum kits use.
    static int noteFor (int d) { static const int n[] = { 36, 38, 39, 42, 46, 35, 37, 49 }; return n[d]; }

    // 0: nothing. 1: soft. 2: loud.
    static int builtIn (int p, int d, int s)
    {
        static const char* rows[kOwn][kDrums] = {
            { "2000002000200000", "0000200000002000", "0000200000002000", "2010201020102010", "0000000000000010", "2000002000200000", "0002000000020020", "2000000000000000" },
            { "2000000200200000", "0000000020000000", "0000000020000000", "2020202020202020", "0000000000000020", "2000000200200000", "0000000000000100", "0000000000000000" },
            { "2000002000002000", "0000200000002000", "0000200000002000", "2222222222222222", "0000000000000000", "2000002000002000", "0000000000000000", "2000000000000000" },
            { "2000200020002000", "0000000000000000", "0000200000002000", "0000000000000000", "0020002000200020", "0000000000000000", "0001000000010010", "2000000000000000" },
            { "2000200020002000", "0000000000000000", "0000200000002000", "1010101010101010", "0020002000200020", "0020002000200020", "0000000000000000", "2000000000000000" },
            { "2020000000200000", "0000200100102000", "0000000000002000", "2020202020202020", "0000000000000000", "2000000000200000", "0000000000000000", "2000000000000000" },
            { "2000200020002000", "0000000000000000", "0000200000002000", "0000000000000000", "0020002000200020", "0000000000000000", "0020002200200022", "0000000000000000" },
            { "2002002000220020", "0000200120010212", "0000000000000000", "2121212121212121", "0000000000000000", "2000000000200000", "0000010000001000", "2000000000000000" },
            { "2000200002002020", "0000000000000000", "0000200000002000", "0010001000100010", "0000000000000000", "2000000000200000", "0000002000000020", "0000000000000000" },
            { "2000200020002000", "0002002000020020", "0000000000000000", "2020202020202020", "0000000000000000", "2000000020000000", "0002002000020020", "0000000000000000" },
            { "2000000000200000", "0000000020000000", "0000000020000000", "2020202020202020", "0000000000000000", "2000000000200000", "0000000000000010", "2000000000000000" },
            { "2000000000200000", "0000200000002000", "0000000000000000", "2020202020202020", "0000000000000000", "2000000000200000", "0000000100000001", "0000000000000000" },
        };
        return rows[p][d][s] - '0';
    }
    int step (int p, int d, int s) const { return p >= kOwn ? own[(size_t) (d * kSteps + s)].load (std::memory_order_relaxed) : builtIn (p, d, s); }

    void prepare (double rate) override
    {
        for (auto& v : voices) v = {};
        os.prepare(); rnd = {}; last = -1; subLeft = 0; duckEnv = 0.0f; keysDown = 0;
        for (int c = 0; c < 2; ++c) { dc[c].reset(); for (int k = 0; k < 4; ++k) { rooms[c][k].prepare ((int) (rate * 0.06)); damp[c][k] = 0.0f; } }
        for (auto& h : hats) h = 0.0f;
    }
    int latency() const override { return os.latency(); }

    void noteOn (int note, float vel) override
    {
        if (note >= 60) { bassPitch = (float) (note - 36); trigger (Bass808, vel); return; }
        for (int d = 0; d < kDrums; ++d) if (noteFor (d) == note) { if (d == Bass808) bassPitch = -1.0f; trigger (d, vel); return; }
        trigger ((note + 4) % kDrums, vel);
    }

    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        bpm.store (t.bpm, std::memory_order_relaxed);
        for (int d = 0; d < kDrums; ++d) if (auditions[(size_t) d].exchange (false)) { if (d == Bass808) bassPitch = -1.0f; trigger (d, 1.0f); }
        const int which = (int) v[beat], mode = (int) v[play];
        const bool run = mode == 1 || (mode == 0 && t.playing);
        if (! run) { last = -1; subLeft = 0; playing.store (-1, std::memory_order_relaxed); }
        const auto& k = kits()[(size_t) v[kit]];
        const float hit = v[punch] / 100.0f;
        float vols[kDrums]; for (int d = 0; d < kDrums; ++d) vols[d] = std::pow (v[vol0 + d] / 100.0f, 1.6f) * 1.25f;
        const float kickOut = std::exp (-1.0f / (float) (sr * k.kickLen * (0.3 + 2.0 * std::pow (v[kickLength] / 100.0f, 1.5))));
        const float hatOut = std::exp (-1.0f / (float) (sr * k.hatLen * (0.4 + 2.6 * v[hatLength] / 100.0)));
        const float openOut = std::exp (-1.0f / (float) (sr * 0.11 * (0.5 + 2.0 * v[hatLength] / 100.0)));
        const float bassOut = std::exp (-1.0f / (float) (sr * (0.08 + 1.4 * std::pow (v[bassLength] / 100.0f, 1.6))));
        const float snareOut = std::exp (-1.0f / (float) (sr * k.snareLen)), clapOut = std::exp (-1.0f / (float) (sr * 0.075)), percOut = std::exp (-1.0f / (float) (sr * k.percLen)), crashOut = std::exp (-1.0f / (float) (sr * 0.55));
        const float kickHz = k.kickHz * std::exp2 (v[kickTune] / 12.0f), snareHz = k.snareHz * std::exp2 (v[snareTune] / 12.0f), snap = v[snareSnap] / 100.0f;
        const float key = bassPitch >= 0.0f ? bassPitch : 24.0f + v[bassNote] + (v[bassNote] < 3.5f ? 12.0f : 0.0f), bassHz = noteToHz (key);
        const float bd = 1.0f + std::pow (v[bassDirt] / 100.0f, 1.5f) * 14.0f, bdTrim = 1.0f / std::pow (bd, 0.45f), kd = 1.0f + k.drive * 5.0f;
        voices[Snare].f.set (sr, k.snareNoise, 0.7f); voices[Clap].f.set (sr, k.clapHz, 1.6f); voices[Hat].f.set (sr, k.hatHz); voices[OpenHat].f.set (sr, k.hatHz * 0.9f);
        voices[Crash].f.set (sr, 4200.0f, 0.6f); voices[Perc].f.set (sr, k.percHz * 1.8f, 2.0f);
        const float ducking = v[duck] / 100.0f;

        for (int i = 0; i < n; ++i)
        {
            if (run) clock (t.ppq + t.beatsPerSample * i, which, v, t.beatsPerSample);
            const float nz = rnd.next();
            float metal = 0.0f;       // six squares that do not agree, like old drum machines
            static const float ratios[6] = { 1.0f, 1.342f, 1.2312f, 1.6532f, 1.9523f, 2.1523f };
            for (int m = 0; m < 6; ++m) { hats[m] = wrapF (hats[m] + 415.0f * k.metalTune * ratios[m] / (float) sr); metal += hats[m] < 0.5f ? 0.17f : -0.17f; }
            const float hatNoise = lerp (nz, metal * 1.6f, k.metal);
            float out[kDrums] {};
            const float inv = 1.0f / (float) sr;
            for (int d = 0; d < kDrums; ++d)
            {
                auto& x = voices[(size_t) d];
                if (x.env < 0.0002f && std::abs (x.carry) < 0.0002f) continue;
                const float tm = x.age;
                x.age += inv;
                float s = 0.0f;
                switch (d)
                {
                    case Kick:
                        x.phase = wrapF (x.phase + (kickHz + k.sweep * std::exp (-tm * 38.0f) + 900.0f * hit * std::exp (-tm * 420.0f)) * inv);
                        s = std::tanh (std::sin (kTau * x.phase) * kd * (1.0f + hit * std::exp (-tm * 60.0f))) * x.env + nz * std::exp (-tm * 700.0f) * (0.15f + 0.35f * hit) * x.vel;
                        x.env *= kickOut; break;
                    case Snare:
                        x.phase = wrapF (x.phase + snareHz * (1.0f + 0.9f * std::exp (-tm * 55.0f)) * inv);
                        s = std::sin (kTau * x.phase) * std::exp (-tm * 19.0f) * x.vel * (1.05f - 0.55f * snap) + x.f.highpass (nz) * x.env * (0.25f + 0.75f * snap) * (1.0f + hit * std::exp (-tm * 120.0f));
                        x.env *= snareOut; break;
                    case Clap:
                    {
                        const float burst = tm < 0.034f ? std::exp (-std::fmod (tm, 0.0115f) * 260.0f) : 1.0f;
                        s = x.f.bandpass (nz) * x.env * burst * 2.4f; if (tm > 0.034f) x.env *= clapOut; break;
                    }
                    case Hat: s = x.f.highpass (hatNoise) * x.env * 0.9f; x.env *= hatOut; break;
                    case OpenHat: s = x.f.highpass (hatNoise) * x.env * 0.8f; x.env *= openOut; break;
                    case Bass808:
                        x.phase = wrapF (x.phase + bassHz * (1.0f + 1.6f * std::exp (-tm * 70.0f)) * inv);
                        s = std::tanh (std::sin (kTau * x.phase) * bd * x.env) * bdTrim * std::min (1.0f, x.env * 40.0f); x.env *= bassOut; break;
                    case Perc:
                    {
                        x.phase = wrapF (x.phase + k.percHz * (1.0f + k.percDrop * std::exp (-tm * 45.0f)) * inv);
                        x.phase2 = wrapF (x.phase2 + k.percHz * 1.504f * inv);
                        const float a = x.phase < 0.5f ? 1.0f : -1.0f, b = x.phase2 < 0.5f ? 1.0f : -1.0f;
                        s = lerp (std::sin (kTau * x.phase), x.f.bandpass (a + b), k.cowbell) * x.env; x.env *= percOut; break;
                    }
                    default: s = (x.f.highpass (nz) * 0.6f + x.f.highpass (metal) * 0.4f) * x.env * 0.8f; x.env *= crashOut; break;
                }
                x.carry *= 0.985f;
                x.out = s + x.carry;
                out[d] = x.out * vols[d];
            }
            duckEnv = std::max (duckEnv * (1.0f - 9.0f * inv), voices[Kick].env > 0.05f && voices[Kick].age < 0.05f ? 1.0f : 0.0f);
            out[Bass808] *= 1.0f - ducking * duckEnv;
            const float mid = out[Kick] + out[Snare] + out[Bass808] * 0.9f;
            const float clapSide = out[Clap] * 0.25f;
            l[i] = mid + out[Clap] + clapSide + out[Hat] * 0.8f + out[OpenHat] * 1.1f + out[Perc] * 1.15f + out[Crash];
            r[i] = mid + out[Clap] - clapSide + out[Hat] * 1.1f + out[OpenHat] * 0.8f + out[Perc] * 0.75f - out[Crash] * 0.5f;
        }
        const float drive = 1.0f + hit * 1.1f + std::pow (v[dirt] / 100.0f, 1.6f) * 16.0f, trim = 1.0f / std::pow (drive, 0.6f);
        os.process (l, r, n, [=] (float s, int) { return std::tanh (s * drive) * trim; });
        const float wet = v[room] / 100.0f;
        static const float ms[2][4] = { { 19.1f, 27.7f, 35.3f, 47.9f }, { 21.7f, 25.3f, 38.9f, 44.3f } };
        for (int i = 0; i < n; ++i)
        {
            float* io[2] = { l + i, r + i };
            for (int c = 0; c < 2; ++c)
            {
                float sum = 0.0f; const float in = *io[c];
                for (int q = 0; q < 4; ++q)
                {
                    const float y = rooms[c][q].at ((int) (ms[c][q] * 0.001f * (float) sr));
                    damp[c][q] += (y - damp[c][q]) * 0.5f;
                    rooms[c][q].push (in * 0.35f + damp[c][q] * (0.55f + 0.33f * wet));
                    sum += (q & 1) ? -y : y;
                }
                *io[c] = softCeiling (dc[c].process (in + sum * wet * 1.1f));
            }
        }
    }

    juce::MidiFile midi (int which, const std::vector<float>& v) const
    {
        juce::MidiMessageSequence s;
        for (int d = 0; d < kDrums; ++d)
            for (int k = 0; k < kSteps; ++k)
                if (const int lev = step (which, d, k))
                {
                    const double at = 240.0 * k + (k & 1 ? 0.34 * 240.0 * v[swing] / 100.0 : 0.0);
                    s.addEvent (juce::MidiMessage::noteOn (10, noteFor (d), (juce::uint8) (lev == 2 ? 115 : 70)), at);
                    s.addEvent (juce::MidiMessage::noteOff (10, noteFor (d)), at + 200.0);
                }
        s.addEvent (juce::MidiMessage::endOfTrack(), 240.0 * kSteps);
        s.updateMatchedPairs();
        juce::MidiFile f; f.setTicksPerQuarterNote (960); f.addTrack (s);
        return f;
    }

    void save (juce::ValueTree& t) override
    {
        juce::String s;
        for (auto& o : own) s << o.load();
        t.setProperty ("steps", "s" + s, nullptr);   // the letter stops it turning into a number
    }
    void load (const juce::ValueTree& t) override
    {
        const auto s = t["steps"].toString().substring (1);
        if (s.length() == kDrums * kSteps) for (int i = 0; i < s.length(); ++i) own[(size_t) i] = juce::jlimit (0, 2, (int) s[i] - '0');
    }

    std::unique_ptr<juce::Component> createExtra (FxProcessor& p) override { return std::make_unique<Panel> (*this, p); }

    std::array<std::atomic<int>, kDrums * kSteps> own {};
    std::array<std::atomic<bool>, kDrums> auditions {};
    std::atomic<int> playing { -1 };
    std::atomic<double> bpm { 120.0 };

private:
    struct Kit { float kickHz, sweep, kickLen, drive, snareHz, snareNoise, snareLen, clapHz, hatHz, hatLen, metal, metalTune, percHz, percDrop, percLen, cowbell; };
    static const std::array<Kit, 6>& kits()
    {
        static const std::array<Kit, 6> k { {
            { 52, 210, 0.16f, 0.35f, 205, 1700, 0.075f, 1500, 7800, 0.022f, 0.35f, 1.15f, 620, 1.4f, 0.05f, 0.0f },     // hyper: bubble perc
            { 48, 150, 0.12f, 0.15f, 185, 1400, 0.085f, 1200, 8200, 0.018f, 0.6f, 1.0f, 1650, 0.2f, 0.025f, 0.0f },     // trap: rim
            { 50, 240, 0.18f, 0.5f,  220, 1500, 0.110f, 1350, 7000, 0.030f, 0.7f, 1.0f, 210, 2.2f, 0.07f, 0.35f },      // rave: donk
            { 49, 330, 0.26f, 1.0f,  240, 1200, 0.130f, 1100, 6500, 0.034f, 0.5f, 0.9f, 330, 3.0f, 0.06f, 0.2f },       // hardcore
            { 78, 160, 0.07f, 0.05f, 330, 2600, 0.040f, 2100, 9500, 0.012f, 0.2f, 1.4f, 1180, 0.6f, 0.06f, 0.0f },      // toy
            { 55, 130, 0.11f, 0.3f,  195, 1000, 0.120f, 1300, 6000, 0.028f, 0.8f, 0.85f, 545, 0.0f, 0.12f, 1.0f },      // garage: cowbell
        } };
        return k;
    }
    struct Voice { float env = 0, vel = 0, age = 0, phase = 0, phase2 = 0, out = 0, carry = 0; Filter f; };
    static float wrapF (float x) { return x - std::floor (x); }

    void trigger (int d, float vel)
    {
        auto& x = voices[(size_t) d];
        x.carry = x.out;              // fades the old hit out, so there is no click
        x.env = x.vel = 0.25f + 0.75f * vel; x.age = 0.0f; x.phase = x.phase2 = 0.0f;
        if (d == Hat) voices[OpenHat].env *= 0.02f;    // a closed hat stops an open one
    }

    void clock (double ppq, int which, const float* v, double beatsPerSample)
    {
        const double pos = ppq * 2.0, pair = std::floor (pos), in = pos - pair, mid = 0.5 + 0.17 * v[swing] / 100.0;
        const auto abs = (juce::int64) pair * 2 + (in >= mid ? 1 : 0);
        if (abs != last)
        {
            last = abs;
            const int s = (int) (abs & (kSteps - 1)), bar = (int) ((abs >> 4) & 3);
            playing.store (s, std::memory_order_relaxed);
            const juce::uint32 dice = (juce::uint32) (abs * 2654435761u) >> 8;
            const bool fill = v[fills] > 0.5f && bar == 3 && s >= 12;
            for (int d = 0; d < kDrums; ++d)
            {
                int lev = step (which, d, s);
                if (d == Crash && (abs >> 4) % 4 != 0) lev = 0;          // the crash marks every fourth bar
                if (fill && d == Snare) lev = 1 + (s & 1 ? 0 : 1);
                if (fill && (d == Hat || d == Clap)) lev = 0;
                if (lev > 0) { if (d == Bass808) bassPitch = -1.0f; trigger (d, lev == 2 ? 1.0f : 0.45f); }
            }
            subLeft = 0;
            if (step (which, Hat, s) > 0 && ! fill && (float) (dice % 1000) < v[rolls] * 4.5f)
            {
                const int parts = 2 + (int) ((dice >> 10) % 3);      // 2, 3 or 4 fast hits
                subLeft = parts - 1; subEvery = subWait = (int) (0.25 / beatsPerSample / parts);
            }
        }
        else if (subLeft > 0 && --subWait <= 0) { --subLeft; subWait = subEvery; trigger (Hat, 0.4f + 0.15f * (float) (subLeft & 1)); }
    }

    class Panel : public juce::Component, private juce::Timer
    {
    public:
        Panel (DrumLab& e, FxProcessor& p) : engine (e), proc (p),
            midiButton ("Drag MIDI", "The beat as notes.", [this] { auto m = engine.midi (current(), valuesOf (proc)); return writeMidiFile (m, dragFile ("Drum Lab beat.mid")); }),
            wavButton ("Drag audio", "The beat as sound, 4 bars.", [this] { return audioFile(); })
        {
            for (int d = 0; d < kDrums; ++d)
            {
                auto* b = names.add (new juce::TextButton (drumName (d)));
                b->setTooltip (juce::String ("Hear the ") + drumName (d) + ".");
                b->onClick = [this, d] { engine.auditions[(size_t) d] = true; };
                addAndMakeVisible (b);
            }
            clear.onClick = [this] { for (auto& o : engine.own) o = 0; goOwn(); };
            clear.setTooltip ("Empty every box.");
            twist.onClick = [this] { change(); };
            twist.setTooltip ("Keeps your beat but changes a few hits.");
            for (auto* b : std::initializer_list<juce::Component*> { &clear, &twist, &midiButton, &wavButton }) addAndMakeVisible (b);
            startTimerHz (30);
        }
        void resized() override
        {
            for (int d = 0; d < kDrums; ++d) names[d]->setBounds (0, rowY (d) + 2, 92, rowH() - 4);
            const int y = getHeight() - 38, w = (getWidth() - 4 - 30) / 4;
            int x = 0;
            for (auto* b : std::initializer_list<juce::Component*> { &clear, &twist, &midiButton, &wavButton }) { b->setBounds (x, y, w, 36); x += w + 10; }
        }
        void paint (juce::Graphics& g) override
        {
            const int p = current(), now = engine.playing.load();
            for (int d = 0; d < kDrums; ++d)
                for (int s = 0; s < kSteps; ++s)
                {
                    const auto b = box (d, s);
                    const int lev = engine.step (p, d, s);
                    g.setColour ((s / 4) % 2 == 0 ? colours::soft.darker (0.07f) : colours::soft);
                    g.fillRoundedRectangle (b, 6.0f);
                    if (lev > 0)
                    {
                        g.setColour (s == now ? colours::teal : d == Bass808 ? colours::yellow : colours::pink);
                        g.fillRoundedRectangle (lev == 2 ? b : b.withTrimmedTop (b.getHeight() * 0.5f), 6.0f);
                    }
                    g.setColour (colours::ink);
                    g.drawRoundedRectangle (b, 6.0f, s == now ? 3.0f : 1.5f);
                }
        }
        void mouseDown (const juce::MouseEvent& e) override
        {
            const auto [d, s] = at (e);
            if (d < 0) return;
            goOwn();
            const int was = engine.own[(size_t) (d * kSteps + s)];
            brush = was == 0 ? 2 : was == 2 ? 1 : 0;
            if (brush > 0) engine.auditions[(size_t) d] = true;
            mouseDrag (e);
        }
        void mouseDrag (const juce::MouseEvent& e) override
        {
            const auto [d, s] = at (e);
            if (d >= 0) { engine.own[(size_t) (d * kSteps + s)] = brush; repaint(); }
        }
    private:
        int current() const { return juce::roundToInt (proc.apvts.getRawParameterValue ("beat")->load()); }
        void goOwn()
        {
            const int p = current();
            if (p >= kOwn) return;
            for (int d = 0; d < kDrums; ++d) for (int s = 0; s < kSteps; ++s) engine.own[(size_t) (d * kSteps + s)] = builtIn (p, d, s);
            auto* q = proc.apvts.getParameter ("beat");
            q->setValueNotifyingHost (q->convertTo0to1 ((float) kOwn));
        }
        void change()
        {
            goOwn();
            auto& rng = juce::Random::getSystemRandom();
            for (int k = 0; k < 6; ++k)
            {
                static const int pick[] = { Kick, Kick, Hat, Hat, Perc, Perc, OpenHat, Bass808, Snare };
                const int d = pick[rng.nextInt (9)];
                int s = rng.nextInt (kSteps);
                if ((d == Kick || d == Bass808) && s == 0) s = 10;       // keep the first beat
                if (d == Snare && s % 4 == 0) s += 3;                     // keep the main snare
                auto& o = engine.own[(size_t) (d * kSteps + s)];
                o = o.load() > 0 ? 0 : d == Snare ? 1 : 2;
            }
            repaint();
        }
        juce::File audioFile()
        {
            DrumLab copy;
            for (size_t i = 0; i < copy.own.size(); ++i) copy.own[i] = engine.own[i].load();
            auto v = valuesOf (proc);
            v[play] = 1.0f;
            return writeWavFile (renderEngine (copy, v, engine.bpm.load(), 16.0), 48000.0, dragFile ("Drum Lab beat " + juce::String (juce::roundToInt (engine.bpm.load())) + " bpm.wav"));
        }
        int rowH() const { return (getHeight() - 46) / kDrums; }
        int rowY (int d) const { return d * rowH(); }
        juce::Rectangle<float> box (int d, int s) const
        {
            const float w = (float) (getWidth() - 100 - 4) / (float) kSteps;
            return juce::Rectangle<float> (100.0f + (float) s * w, (float) rowY (d), w, (float) rowH()).reduced (2.0f);
        }
        std::pair<int, int> at (const juce::MouseEvent& e) const
        {
            if (e.x < 100 || e.y < 0 || e.y >= rowH() * kDrums) return { -1, 0 };
            return { e.y / rowH(), juce::jlimit (0, kSteps - 1, (e.x - 100) * kSteps / std::max (1, getWidth() - 104)) };
        }
        void timerCallback() override { repaint(); }
        DrumLab& engine; FxProcessor& proc;
        juce::OwnedArray<juce::TextButton> names;
        juce::TextButton clear { "Clear" }, twist { "Change it up" };
        DragButton midiButton, wavButton;
        int brush = 2;
    };

    std::array<Voice, kDrums> voices;
    Oversampled os;
    Noise rnd;
    Delay rooms[2][4];
    DcBlock dc[2];
    float damp[2][4] {}, hats[6] {}, duckEnv = 0.0f, bassPitch = -1.0f;
    juce::int64 last = -1;
    int subLeft = 0, subEvery = 0, subWait = 0, keysDown = 0;
};
} // namespace msg::fx
