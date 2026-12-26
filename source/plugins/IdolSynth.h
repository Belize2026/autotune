#pragma once
#include "fx/Tools.h"

namespace msg::fx
{
// A synth made for hyperpop: big saws, bells, plucks, basses and game sounds.
class IdolSynth : public Engine
{
public:
    enum { bright, sound, detune, colour, sub, noise, vibrato, octave, cutoff, bite, filterEnv, attack, decay, sustain, release,
           arp, arpRate, glide, mono, pump, wide, crush, echo, space };

    static const Info& info()
    {
        static const Info i {
            "Idol Synth", "A synth made for hyperpop. Play it with notes from your DAW, or click the keys below.",
            {
                { "bright", "Bright", "Opens the whole sound up. Low is dark, high is shiny. A great knob to automate.", 0, 100, 65, "%" },
                choice ("sound", "Sound", "The basic sound. Everything else shapes this.",
                        { "Supersaw", "Square lead", "Bell", "Pluck", "Glass", "Choir", "Reese bass", "Game console" }, 0, 0),
                { "detune", "Detune", "How far apart the copies are tuned. More is wider and messier.", 0, 100, 35 },
                { "colour", "Colour", "Changes the character. Every sound uses it in its own way.", 0, 100, 40 },
                { "sub", "Sub", "Adds a clean low note underneath.", 0, 100, 0 },
                { "noise", "Air", "Adds breathy noise to each note.", 0, 100, 5 },
                { "vibrato", "Vibrato", "The pitch wobbles after a moment, like a singer.", 0, 100, 0 },
                choice ("octave", "Octave", "Moves everything up or down.", { "2 down", "1 down", "Normal", "1 up", "2 up" }, 2, 0),

                { "cutoff", "Filter", "Cuts the top off. Low is muffled.", 100, 16000, 9000, "Hz", {}, 1 },
                { "bite", "Bite", "A sharp peak at the filter point.", 0, 100, 15, "", {}, 1 },
                { "filterenv", "Filter pluck", "The filter opens on every note, then closes again.", 0, 100, 20, "", {}, 1 },
                { "attack", "Fade in", "How slowly each note starts.", 1, 3000, 3, "ms", {}, 1 },
                { "decay", "Fall", "How fast it falls after the start.", 20, 5000, 500, "ms", {}, 1 },
                { "sustain", "Hold", "How loud it stays while you hold the key.", 0, 100, 70, "", {}, 1 },
                { "release", "Fade out", "How long it rings after you let go.", 5, 6000, 220, "ms", {}, 1 },

                choice ("arp", "Arp", "Hold a chord and it plays the notes one by one.", { "Off", "Up", "Down", "Up and down", "Random", "Up, two octaves" }, 0, 2),
                choice ("arprate", "Arp speed", "How fast the notes come, in time with your song.", { "1/4", "1/8", "1/16", "1/16 triplet", "1/32" }, 2, 2),
                { "glide", "Glide", "Notes slide into each other.", 0, 1000, 0, "ms", {}, 2 },
                onOff ("mono", "One note only", "Good for basses and leads. New notes replace old ones.", false, 2),
                { "pump", "Pump", "Ducks on every beat, like it is under a kick.", 0, 100, 0, "", {}, 2 },

                { "wide", "Wide", "Spreads the sound left and right.", 0, 100, 70, "", {}, 3 },
                { "crush", "Crush", "Distortion and broken pixels.", 0, 100, 0, "", {}, 3 },
                { "echo", "Echo", "A bouncing echo in time with your song.", 0, 100, 15, "", {}, 3 },
                { "space", "Space", "A big dreamy room.", 0, 100, 25, "", {}, 3 },
            },
            {
                { "Hyperpop Saws", "The big wide chord sound.", { { "output", 1.5f } } },
                { "Sugar Lead", "A cute, bright lead with a slide.", { { "sound", 1 }, { "mono", 1 }, { "glide", 70 }, { "vibrato", 40 }, { "colour", 60 }, { "echo", 30 }, { "output", 3.5f } } },
                { "Phone Bells", "Soft digital bells.", { { "sound", 2 }, { "decay", 1600 }, { "sustain", 0 }, { "release", 1200 }, { "octave", 3 }, { "space", 40 }, { "detune", 15 } } },
                { "Trance Pluck", "Short and bouncy.", { { "decay", 260 }, { "sustain", 0 }, { "filterenv", 75 }, { "cutoff", 900 }, { "echo", 40 }, { "bright", 70 }, { "output", 10.5f } } },
                { "Rave Stab", "A loud old school chord hit.", { { "decay", 320 }, { "sustain", 10 }, { "colour", 90 }, { "crush", 30 }, { "bite", 40 }, { "cutoff", 3500 }, { "filterenv", 45 }, { "output", 2 } } },
                { "Arp Machine", "Hold a chord.", { { "sound", 1 }, { "arp", 5 }, { "decay", 180 }, { "sustain", 20 }, { "echo", 45 }, { "cutoff", 5000 }, { "colour", 25 }, { "output", 4 } } },
                { "Reese", "A dark moving bass.", { { "sound", 6 }, { "mono", 1 }, { "octave", 1 }, { "cutoff", 1200 }, { "sub", 60 }, { "space", 0 }, { "echo", 0 }, { "glide", 50 }, { "wide", 40 }, { "output", 6.5f } } },
                { "Growl Bass", "Crunchy and angry.", { { "sound", 6 }, { "mono", 1 }, { "octave", 1 }, { "crush", 75 }, { "bite", 55 }, { "filterenv", 60 }, { "cutoff", 700 }, { "sub", 45 }, { "space", 5 }, { "echo", 0 } } },
                { "Boss Fight", "An 8 bit game lead.", { { "sound", 7 }, { "arp", 1 }, { "arprate", 4 }, { "crush", 25 }, { "space", 5 }, { "echo", 25 }, { "sustain", 100 }, { "detune", 5 } } },
                { "Angel Choir", "Slow soft voices.", { { "sound", 5 }, { "attack", 500 }, { "release", 1800 }, { "space", 65 }, { "sustain", 90 }, { "vibrato", 25 }, { "output", 4.5f } } },
                { "Glass Rain", "Tiny high notes.", { { "sound", 4 }, { "octave", 3 }, { "decay", 700 }, { "sustain", 0 }, { "arp", 4 }, { "arprate", 2 }, { "space", 60 }, { "echo", 50 }, { "output", 1.5f } } },
                { "Toy Piano", "A plucked string toy.", { { "sound", 3 }, { "decay", 1500 }, { "sustain", 0 }, { "release", 500 }, { "colour", 60 }, { "octave", 3 }, { "detune", 25 }, { "output", 3 } } },
                { "Pumping Pad", "Breathes with the beat.", { { "attack", 300 }, { "pump", 85 }, { "release", 900 }, { "cutoff", 4500 }, { "space", 45 }, { "sustain", 90 }, { "output", 1.5f } } },
                { "Scene Scream", "A screaming lead with a slide.", { { "sound", 0 }, { "mono", 1 }, { "glide", 140 }, { "crush", 60 }, { "bite", 50 }, { "octave", 3 }, { "vibrato", 50 }, { "echo", 35 } } },
            }, { "Sound", "Shape", "Play", "Space" }, true, 0 };
        return i;
    }

    IdolSynth() { held.reserve (128); }

    // All the knob values of one preset, for plugins that borrow this synth.
    static std::vector<float> presetValues (const juce::String& preset, std::initializer_list<std::pair<const char*, float>> extra = {})
    {
        const auto& in = info();
        std::vector<float> v;
        for (auto& p : in.params) v.push_back (p.defaultValue);
        auto put = [&] (const char* id, float x) { for (size_t i = 0; i < in.params.size(); ++i) if (juce::String (in.params[i].id) == id) v[i] = x; };
        for (auto& p : in.presets) if (preset == p.name) for (auto& [id, x] : p.settings) put (id, x);
        for (auto& [id, x] : extra) put (id, x);
        return v;
    }

    void prepare (double rate) override
    {
        for (auto& v : voices) { v = {}; v.string.prepare ((int) (rate / 18.0)); }
        for (int c = 0; c < 2; ++c) { echoes[c].prepare ((int) (rate * 1.6)); echoLp[c].reset(); dc[c].reset(); crushHeld[c] = 0.0f; for (int k = 0; k < 4; ++k) { room[c][k].prepare ((int) (rate * 0.1)); damp[c][k] = 0.0f; } for (int k = 0; k < 2; ++k) smear[c][k].prepare ((int) (rate * (0.0047 + 0.0031 * k + 0.0007 * c))); }
        os.prepare(); held.clear(); arpAt = -1; arpStep = 0; bend = 0.0f; lastHz = 0.0f; pumpGain = 1.0f; crushPhase = 1.0f; noiseGen = {}; stamp = 0;
    }
    int latency() const override { return os.latency(); }

    void noteOn (int note, float vel) override
    {
        for (auto& h : held) if (h.note == note) { h.vel = vel; return; }
        if (held.size() < held.capacity()) held.push_back ({ note, vel });
        if (arpOn) return;
        start (note, vel);
    }
    void noteOff (int note) override
    {
        held.erase (std::remove_if (held.begin(), held.end(), [=] (auto& h) { return h.note == note; }), held.end());
        if (arpOn) return;
        if (monoOn && ! held.empty())
        {
            // Go back to the note that is still held.
            for (auto& v : voices) if (v.on && v.down && v.note == note) { v.note = held.back().note; v.target = (float) v.note; }
            return;
        }
        for (auto& v : voices) if (v.on && v.note == note) v.down = false;
    }
    void pitchBend (float st) override { bend = st; }
    void allNotesOff() override { held.clear(); for (auto& v : voices) v.down = false; }

    void process (float* l, float* r, int n, const float* raw, const Transport& t) override
    {
        auto val = [&] (int k) { return raw[k]; };
        const float open = val (bright) / 100.0f;
        monoOn = val (mono) > 0.5f;
        const bool arpWanted = val (arp) > 0.5f;
        if (arpWanted != arpOn) { arpOn = arpWanted; for (auto& x : voices) x.down = false; arpAt = -1; if (! arpOn) for (auto& h : held) start (h.note, h.vel); }
        std::fill (l, l + n, 0.0f); std::fill (r, r + n, 0.0f);
        glideMs = val (glide);

        if (arpOn) runArp ((int) val (arp), (int) val (arpRate), t);

        const int kind = (int) val (sound);
        const float det = val (detune) / 100.0f, col = val (colour) / 100.0f, wideness = val (wide) / 100.0f;
        const float a = 1.0f - std::exp (-1.0f / (float) (sr * val (attack) * 0.0004)), d = std::exp (-1.0f / (float) (sr * val (decay) * 0.0004));
        const float rel = std::exp (-1.0f / (float) (sr * val (release) * 0.00025)), sus = val (sustain) / 100.0f;
        const float shift = 12.0f * (val (octave) - 2.0f) + bend, glideA = glideMs < 1.0f ? 1.0f : 1.0f - std::exp (-(float) n / (float) (sr * glideMs * 0.0004));
        const float vib = val (vibrato) / 100.0f, base = val (cutoff) * std::exp2 ((open - 0.65f) * 5.0f), q = 0.7f + std::pow (val (bite) / 100.0f, 2.0f) * 8.0f, fenv = val (filterEnv) / 100.0f * 5.0f;

        for (auto& x : voices)
        {
            if (! x.on) continue;
            x.pitch += (x.target - x.pitch) * glideA;
            x.age += (float) n / (float) sr;
            const float wob = std::sin (kTau * 5.6f * x.age) * vib * 0.45f * juce::jlimit (0.0f, 1.0f, (x.age - 0.15f) * 4.0f);
            const float hz = std::min (noteToHz (x.pitch + shift + wob), (float) sr * 0.4f);
            const float inc = hz / (float) sr;
            const float cut = std::min (base * std::exp2 (fenv * x.fenv) * std::exp2 ((x.pitch - 60.0f) / 48.0f), (float) sr * 0.42f);
            for (int c = 0; c < 2; ++c) { x.filter[c].set (sr, cut, q); x.filter2[c].set (sr, cut, 0.6f); }
            x.fenv *= std::exp (-(float) n / (float) (sr * std::max (0.05f, val (decay) * 0.00045f)));
            for (int i = 0; i < n; ++i)
            {
                if (x.down)
                {
                    if (x.rising) { x.env += (1.05f - x.env) * a; if (x.env >= 1.0f) { x.env = 1.0f; x.rising = false; } }
                    else x.env = sus + (x.env - sus) * d;
                }
                else x.env *= rel;
                float o[2] {};
                oscillate (x, kind, inc, hz, det, col, wideness, o);
                x.subPhase = wrapF (x.subPhase + inc * 0.5f);
                const float low = std::sin (kTau * x.subPhase) * val (sub) / 100.0f * 0.5f, air = noiseGen.next() * val (noise) / 100.0f * 0.12f;
                const float g = x.env * x.vel;
                o[0] = x.filter2[0].lowpass (x.filter[0].lowpass (o[0] + air)) + low;
                o[1] = x.filter2[1].lowpass (x.filter[1].lowpass (o[1] + air)) + low;
                l[i] += o[0] * g * 0.3f; r[i] += o[1] * g * 0.3f;
            }
            if (! x.down && x.env < 0.0004f) x.on = false;
            if (x.down && ! x.rising && x.env < 0.0004f && sus < 0.001f) x.on = false;
        }

        // Crush, then the echo and the room.
        const float cr = val (crush) / 100.0f, drive = 1.0f + cr * cr * 22.0f, trim = 1.0f / std::pow (drive, 0.62f);
        os.process (l, r, n, [=] (float s, int) { return drive > 1.001f ? std::tanh (s * drive * 1.4f) * trim : s; });
        const float hold = cr > 0.02f ? std::min (1.0f, 22000.0f * std::pow (0.22f, cr) / (float) sr) : 1.0f;
        const float echoAmt = val (echo) / 100.0f, roomAmt = val (space) / 100.0f, pumpAmt = val (pump) / 100.0f;
        const float gap = (float) std::min (1.5 * sr, 0.75 / t.beatsPerSample);
        for (auto& f : echoLp) f.set (sr, 5500.0f);
        static const float ms[2][4] = { { 41.3f, 53.9f, 67.1f, 79.7f }, { 43.7f, 56.3f, 64.7f, 83.3f } };
        for (int i = 0; i < n; ++i)
        {
            crushPhase += hold;
            if (crushPhase >= 1.0f) { crushPhase -= std::floor (crushPhase); if (hold >= 1.0f) crushPhase = 0.0f; crushHeld[0] = l[i]; crushHeld[1] = r[i]; }
            float x[2] = { crushHeld[0], crushHeld[1] };
            const float e0 = echoLp[0].lowpass (echoes[0].read (gap)), e1 = echoLp[1].lowpass (echoes[1].read (gap));
            echoes[0].push (0.5f * (x[0] + x[1]) + e1 * 0.45f); echoes[1].push (e0 * 0.8f);
            x[0] += e0 * echoAmt * 0.7f; x[1] += e1 * echoAmt * 0.7f;
            float in[2] = { x[0] + 0.3f * x[1], x[1] + 0.3f * x[0] }, wet[2] {};
            for (int c = 0; c < 2; ++c)
            {
                float s = in[c] * 0.3f;
                for (auto& sm : smear[c]) s = sm.process (s, 0.65f);
                for (int k = 0; k < 4; ++k)
                {
                    const float y = room[c][k].at ((int) (ms[c][k] * 0.001f * (float) sr));
                    damp[c][k] += (y - damp[c][k]) * 0.42f;
                    room[c][k].push (s + damp[c][k] * (0.84f + 0.1f * roomAmt));
                    wet[c] += (k & 1) ? -y : y;
                }
            }
            const float beat = (float) wrap1 (t.ppq + t.beatsPerSample * i), down = 1.0f - pumpAmt * std::pow (1.0f - std::min (1.0f, beat * 1.35f), 1.6f);
            pumpGain += (down - pumpGain) * 0.012f;
            l[i] = softCeiling (dc[0].process (x[0] + wet[0] * roomAmt * 0.9f) * pumpGain);
            r[i] = softCeiling (dc[1].process (x[1] + wet[1] * roomAmt * 0.9f) * pumpGain);
        }
    }

private:
    static constexpr int kVoices = 14, kSaws = 7;
    struct Held { int note; float vel; };
    struct Voice
    {
        bool on = false, down = false, rising = true;
        int note = 60, stamp = 0;
        float pitch = 60, target = 60, vel = 1, env = 0, fenv = 1, age = 0, subPhase = 0, mod = 0, z = 0;
        std::array<float, kSaws> phase {};
        Filter filter[2], filter2[2], v1[2], v2[2];
        Delay string;
        float excite = 0.0f, vowelCol = -1.0f;
        int vowelNote = -1;
    };

    static float wrapF (float x) { return x - std::floor (x); }
    // Rounds the corner of a saw or square, so high notes stay clean.
    static float corner (float p, float inc)
    {
        if (p < inc) { p /= inc; return p + p - p * p - 1.0f; }
        if (p > 1.0f - inc) { p = (p - 1.0f) / inc; return p * p + p + p + 1.0f; }
        return 0.0f;
    }
    static float saw (float p, float inc) { return 2.0f * p - 1.0f - corner (p, inc); }
    static float pulse (float p, float w, float inc) { return (p < w ? 1.0f : -1.0f) + corner (p, inc) - corner (wrapF (p - w + 1.0f), inc) - (2.0f * w - 1.0f); }

    void start (int note, float vel)
    {
        if (monoOn)
            for (auto& v : voices) if (v.on && v.down)
            {
                v.note = note; v.target = (float) note; v.vel = 0.35f + 0.65f * vel;
                if (glideMs < 1.0f) { v.rising = true; v.fenv = 1.0f; v.excite = 1.0f; }
                lastHz = (float) note;
                return;
            }
        Voice* best = nullptr;
        for (auto& v : voices) if (! v.on) { best = &v; break; }
        if (best == nullptr) best = &*std::min_element (voices.begin(), voices.end(), [] (auto& a, auto& b) { return a.down != b.down ? ! a.down : a.stamp < b.stamp; });
        auto& v = *best;
        const float from = glideMs >= 1.0f && lastHz > 0.0f ? lastHz : (float) note;
        v.on = v.down = v.rising = true; v.note = note; v.target = (float) note; v.pitch = from; v.vel = 0.35f + 0.65f * vel;
        v.env = std::min (v.env, 0.2f); v.fenv = 1.0f; v.age = 0.0f; v.stamp = ++stamp; v.excite = 1.0f; v.mod = 0.0f; v.z = 0.0f;
        for (size_t k = 0; k < kSaws; ++k) v.phase[k] = noiseGen.next01();
        v.subPhase = 0.0f; v.string.reset();
        lastHz = (float) note;
    }

    void runArp (int mode, int rateIndex, const Transport& t)
    {
        static const double beats[] = { 1.0, 0.5, 0.25, 1.0 / 6.0, 0.125 };
        const double pos = t.ppq / beats[rateIndex];
        const auto now = (juce::int64) std::floor (pos + 1.0e-6);
        if (pos - (double) now > 0.6) for (auto& v : voices) v.down = false;
        if (held.empty()) { arpAt = -1; arpStep = 0; for (auto& v : voices) v.down = false; return; }
        if (now == arpAt) return;
        arpAt = now;
        for (auto& v : voices) v.down = false;
        std::array<Held, 128> notes {};
        const int count = (int) held.size();
        std::copy (held.begin(), held.end(), notes.begin());
        std::sort (notes.begin(), notes.begin() + count, [] (auto& a, auto& b) { return a.note < b.note; });
        const int span = mode == 5 ? count * 2 : mode == 3 ? std::max (1, count * 2 - 2) : count;
        int k = mode == 4 ? (int) (noiseGen.next01() * 0.999f * (float) count) : arpStep % span;
        ++arpStep;
        if (mode == 2) k = count - 1 - k;
        if (mode == 3 && k >= count) k = span - k;
        start (notes[(size_t) (k % count)].note + (mode == 5 && k >= count ? 12 : 0), notes[(size_t) (k % count)].vel);
    }

    void oscillate (Voice& x, int kind, float inc, float hz, float det, float col, float wideness, float* o)
    {
        auto pan = [&] (float s, float p, float g) { p *= wideness; o[0] += s * g * (1.0f - std::max (0.0f, p)); o[1] += s * g * (1.0f + std::min (0.0f, p)); };
        auto next = [&] (size_t k, float ratio) { x.phase[k] = wrapF (x.phase[k] + inc * ratio); return x.phase[k]; };
        static const float spread[kSaws] = { 0.0f, -0.11f, 0.11f, -0.063f, 0.063f, -0.02f, 0.02f }, place[kSaws] = { 0, -0.95f, 0.95f, 0.6f, -0.6f, -0.3f, 0.3f };
        switch (kind)
        {
            case 0:     // colour mixes in the outer saws
                for (size_t k = 0; k < kSaws; ++k)
                {
                    const float rt = 1.0f + spread[k] * det * det * 0.9f + spread[k] * det * 0.12f;
                    pan (saw (next (k, rt), inc * rt), place[k], k == 0 ? 0.42f : 0.2f + 0.2f * col);
                }
                break;
            case 1:     // colour narrows the square
            {
                const float w = 0.5f - 0.42f * col;
                for (size_t k = 0; k < 3; ++k) { const float rt = 1.0f + spread[k] * det * 0.12f; pan (pulse (next (k, rt), w, inc * rt), place[k], k == 0 ? 0.42f : 0.25f); }
                break;
            }
            case 2:     // colour adds metal
            {
                const float die = std::exp (-x.age * 2.2f), top = std::sin (kTau * next (1, 3.5f + 0.02f * det)) * (0.4f + 3.0f * col) * die * juce::jlimit (0.0f, 1.0f, 3000.0f / hz);
                pan (std::sin (kTau * next (0, 1.0f) + top), -0.35f, 0.6f);
                pan (std::sin (kTau * next (2, 1.0f + 0.006f * det) + std::sin (kTau * next (3, 7.0f)) * col * die * die * juce::jlimit (0.0f, 1.0f, 1500.0f / hz)), 0.35f, 0.5f);
                break;
            }
            case 3:     // a plucked string; colour sets how bright the pick is
            {
                const float len = (float) sr / hz - 0.5f - 1.0f;
                float in = 0.0f;
                if (x.excite > 0.0f) { in = (2.0f * x.excite - 1.0f) * 0.9f + noiseGen.next() * 0.45f; x.excite -= hz / (float) sr; }
                x.mod += (in - x.mod) * (0.12f + 0.85f * col);
                const float y = x.string.read (std::max (2.0f, len));
                const float soft = 0.5f * (y + x.z); x.z = y;
                x.string.push (x.mod + soft * 0.9965f);
                pan (y, 0.0f, 1.1f);
                const float side = x.string.read (std::max (2.0f, len * (0.45f + 0.08f * det)));
                o[0] += side * 0.4f * wideness; o[1] -= side * 0.4f * wideness;
                break;
            }
            case 4:     // glass: pure tones that beat against each other
            {
                static const float parts[5] = { 1.0f, 2.01f, 4.02f, 5.43f, 8.1f };
                for (size_t k = 0; k < 5; ++k)
                    if (hz * parts[k] < sr * 0.45f) pan (std::sin (kTau * next (k, parts[k] * (1.0f + 0.004f * det * place[k + 1]))) * std::exp (-x.age * (float) k * 1.6f), place[k], (k == 0 ? 0.55f : 0.5f * std::pow (0.35f + 0.6f * col, (float) k)));
                break;
            }
            case 5:     // choir: saws through two mouth shapes; colour changes the vowel
            {
                float s[2] {};
                for (size_t k = 0; k < 6; ++k) { const float rt = 1.0f + spread[k] * (0.03f + 0.1f * det); (k & 1 ? s[1] : s[0]) += saw (next (k, rt), inc * rt) * 0.35f; }
                const float f1 = lerp (320.0f, 850.0f, col), f2 = lerp (900.0f, 1700.0f, 1.0f - std::abs (col - 0.5f) * 1.6f);
                for (int c = 0; c < 2; ++c)
                {
                    if (x.note != x.vowelNote || std::abs (col - x.vowelCol) > 0.001f) { x.v1[c].set (sr, f1, 6.0f); x.v2[c].set (sr, f2, 8.0f); }
                    const float mixed = s[c] + s[1 - c] * (1.0f - wideness);
                    o[c] += x.v1[c].bandpass (mixed) * 1.7f + x.v2[c].bandpass (mixed) * 1.1f + mixed * 0.12f;
                }
                x.vowelNote = x.note; x.vowelCol = col;
                break;
            }
            case 6:     // reese: two saws slowly sliding past each other
            {
                const float rt = 1.0f + 0.004f + 0.02f * det;
                const float a = saw (next (0, 1.0f), inc), b = saw (next (1, rt), inc * rt), c = saw (next (2, 1.0f / rt), inc);
                pan (a, 0.0f, 0.4f); pan (b, 0.7f, 0.4f); pan (c, -0.7f, 0.4f * (0.4f + 0.6f * col));
                break;
            }
            default:    // game console: narrow pulses with 4 bit steps
            {
                const float w = col < 0.33f ? 0.5f : col < 0.66f ? 0.25f : 0.125f;
                const float a = pulse (next (0, 1.0f), w, inc), b = pulse (next (1, 1.0f + 0.01f * det), w, inc);
                pan (std::round (a * 7.0f) / 7.0f, -0.3f, 0.35f); pan (std::round (b * 7.0f) / 7.0f, 0.3f, 0.3f);
                break;
            }
        }
    }

    std::array<Voice, kVoices> voices;
    std::vector<Held> held;
    Oversampled os;
    Delay echoes[2], room[2][4];
    AllPass smear[2][2];
    Filter echoLp[2];
    DcBlock dc[2];
    Noise noiseGen;
    float damp[2][4] {}, crushHeld[2] {}, crushPhase = 1.0f, bend = 0.0f, lastHz = 0.0f, pumpGain = 1.0f, glideMs = 0.0f;
    bool monoOn = false, arpOn = false;
    juce::int64 arpAt = -1;
    int arpStep = 0, stamp = 0;
};
} // namespace msg::fx
