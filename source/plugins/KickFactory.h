#pragma once
#include "fx/More.h"

namespace msg::fx
{
// Builds a kick from nothing, tuned to your song.
class KickFactory : public Engine
{
public:
    enum { hard, kind, play, note, length, start, drop, click, scream, screamHz, body, rev, crush, wide, room };

    static const Info& info()
    {
        static const Info i {
            "Kick Factory", "Builds a kick from nothing and tunes it to your song. From soft pop kicks to hardcore. Drag the finished kick into your DAW.",
            {
                { "hard", "Hard", "From soft to painful.", 0, 100, 45, "%" },
                choice ("kind", "Type", "The kind of kick.", { "Pop", "Rave", "Hardstyle", "Gabber", "Saw kick", "Jersey", "Long 808" }, 0),
                choice ("play", "Play", "Play it with keys, or let it make a beat with your DAW.", { "Only my keys", "Every beat", "Jersey bounce", "Gallop", "Double time", "Half time" }, 0),
                choice ("note", "Note", "Tune it to the key of your song. A tuned kick sounds much bigger.", { "Follow my keys", "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }, 6),
                { "length", "Length", "How long it rings.", 0, 100, 45, "", {}, 1 },
                { "start", "Snap", "How high the pitch starts. Higher is snappier.", 0, 100, 50, "", {}, 1 },
                { "drop", "Fall", "How quickly the pitch falls.", 0, 100, 45, "", {}, 1 },
                { "click", "Click", "A tick at the start, so small speakers hear it.", 0, 100, 40, "", {}, 1 },
                { "scream", "Scream", "Pushes one part of the tail, like in hardstyle.", 0, 100, 30, "", {}, 1 },
                { "screamhz", "Scream tone", "Where it screams.", 150, 2500, 520, "Hz", {}, 1 },
                { "body", "Clean low", "A clean low note under the dirt.", 0, 100, 40, "", {}, 1 },
                { "rev", "Reverse bass", "A bass between the kicks. Needs one of the beats.", 0, 100, 0, "", {}, 1 },
                { "crush", "Crush", "Breaks it like an old computer.", 0, 100, 0, "", {}, 1 },
                { "wide", "Wide tail", "Spreads the dirt. The low end stays in the middle.", 0, 100, 20, "", {}, 1 },
                { "room", "Warehouse", "A short dark room.", 0, 100, 10, "", {}, 1 },
            },
            {
                { "Hyperpop Kick", "Tight and round.", {} },
                { "Warehouse Rave", "Long and dirty.", { { "kind", 1 }, { "hard", 60 }, { "length", 60 }, { "room", 35 } } },
                { "Hardstyle Tok", "Tok at the start, scream at the end.", { { "kind", 2 }, { "hard", 75 }, { "length", 70 }, { "scream", 75 }, { "click", 75 } } },
                { "Gabber Hammer", "1994.", { { "kind", 3 }, { "hard", 90 }, { "length", 45 }, { "scream", 40 }, { "body", 20 } } },
                { "Saw Kick", "Very rude.", { { "kind", 4 }, { "hard", 85 }, { "length", 70 }, { "scream", 85 }, { "screamhz", 900 }, { "wide", 50 } } },
                { "Jersey Club", "Short, with the famous bounce.", { { "kind", 5 }, { "play", 2 }, { "length", 30 }, { "hard", 35 } } },
                { "808 Boom", "One kick that is also the bass.", { { "kind", 6 }, { "length", 85 }, { "hard", 25 }, { "note", 0 } } },
                { "Reverse Bass", "Kick, bass, kick, bass.", { { "kind", 2 }, { "play", 1 }, { "rev", 80 }, { "hard", 65 }, { "length", 40 } } },
            }, { "Kick", "Shape" }, true, 0, 262, 0 };
        return i;
    }
    void prepare (double rate) override { os.prepare(); rm.prepare (rate); on = false; age = 100; last = -1; phase = 0; lastX = 0; vel = 1; noise = {}; for (int c = 0; c < 2; ++c) { peak[c].reset(); peak2[c].reset(); dc[c].reset(); hold[c] = 0; } lowCut.reset(); tick = 1; bassP = bassAmp = 0; fade = 0; old = 0; waiting = {}; hz = 43.65f; }
    int latency() const override { return os.latency(); }
    void noteOn (int key_, float velocity) override { waiting.add (key_, velocity); }
    static float rootOf (int n, int keyNote) { int k = n > 0 ? 24 + (n - 1) : keyNote; while (k < 28) k += 12; while (k > 45) k -= 12; return (float) k; }

    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        bpm.store (t.bpm, std::memory_order_relaxed);
        for (int k = 0; k < waiting.count; ++k) hit (rootOf ((int) v[note], waiting.on[k].note), waiting.on[k].vel);
        waiting.count = 0;
        // start pitch, fall time, tail, drive, how much wave shape, level
        struct K { float top, fall, tail, drive, saw, dirtHold; }; static const K ks[] = { { 6.5f, 0.022f, 0.16f, 1.2f, 0, 0 }, { 7.5f, 0.030f, 0.24f, 5.0f, 0.1f, 0.4f }, { 9.0f, 0.036f, 0.26f, 9.0f, 0.25f, 0.8f }, { 11.0f, 0.060f, 0.22f, 16.0f, 0.1f, 0.7f }, { 8.0f, 0.045f, 0.30f, 14.0f, 0.8f, 0.9f }, { 5.0f, 0.030f, 0.10f, 1.6f, 0, 0 }, { 4.0f, 0.028f, 0.75f, 1.3f, 0, 0.2f } }; const auto& q = ks[(int) v[kind]];
        const float h = v[hard] / 100.0f, drive = 1.0f + (q.drive * 2.4f) * h * h + q.drive * 0.25f * h, tail = q.tail * std::pow (7.0f, v[length] / 100.0f - 0.45f), top = 1.0f + (q.top - 1.0f) * 2.0f * v[start] / 100.0f, fall = q.fall * std::pow (6.0f, 0.45f - v[drop] / 100.0f), dt = 1.0f / (float) sr, sc = v[scream] / 100.0f, clean = v[body] / 100.0f, ck = v[click] / 100.0f;
        static const char* beats[] = { "", "1000100010001000", "1000100010010010", "1000101010001010", "1010101010101010", "1000000010000000" }; const int pat = (int) v[play]; const float base = noteToHz (rootOf ((int) v[note], 29));
        float cleanBuf[kChunk], envBuf[kChunk], bassBuf[kChunk];
        for (int i = 0; i < n; ++i)
        {
            const double b = t.ppq + t.beatsPerSample * i; float bassWant = 0; if (pat > 0 && t.playing) { const auto k = floorTo (b * 4); if (k != last) { last = k; if (beats[pat][modTo (k, 16)] == '1') hit (rootOf ((int) v[note], 29), 1.0f); } const float in = (float) wrap1 (b); bassWant = in > 0.28f && in < 0.95f ? 1.0f : 0.0f; } else last = -1;
            bassAmp += (bassWant * v[rev] / 100.0f - bassAmp) * 0.003f; bassP = wrapF (bassP + base * dt); bassBuf[i] = bassAmp > 0.0005f ? sawWave (bassP, base * dt) * bassAmp : 0.0f;
            float x = 0, e = 0, c = 0;
            if (on)
            {
                const float f = hz * (1.0f + (top - 1.0f) * std::exp (-age / fall) + 1.5f * top * std::exp (-age * 900.0f)), inc = f * dt; phase = wrapF (phase + inc); const float s = std::sin (kTau * phase); x = lerp (s, sawWave (phase, std::min (0.4f, inc)) * 0.8f, q.saw * std::min (1.0f, age * 12.0f) * (0.4f + 0.6f * h)); e = (age < 0.0006f ? age / 0.0006f : 1.0f) * std::exp (-std::pow (age / tail, 1.25f)); c = s * std::exp (-std::pow (age / tail, 1.4f)) * clamp01 ((age - 0.012f) * 90.0f);
                x += noise.next() * ck * 0.75f * std::exp (-age * 750.0f) + std::sin (kTau * 2600.0f * age) * ck * 0.5f * std::exp (-age * 420.0f); if (age > tail * 6.0f + 0.05f) on = false; age += dt;
            }
            if (fade > 0) { --fade; const float z = (float) fade / 96.0f; x = lerp (x, 0.0f, z) + old * z; } lastX = x * e; envBuf[i] = e; cleanBuf[i] = c * vel; const float in = lerp (x * e, x, q.dirtHold * h); l[i] = r[i] = in;       // hard kicks get squashed before they fade
        }
        const float w = v[wide] / 100.0f * 0.35f, sh = v[screamHz]; for (int c = 0; c < 2; ++c) { peak[c].set (sr, sh * (c == 0 ? 1.0f - w : 1.0f + w), 2.2f); peak2[c].set (sr, std::min (9000.0f, sh * 2.7f * (c == 0 ? 1.0f + w : 1.0f - w)), 1.6f); }
        const float g1 = 1.0f + 6.0f * sc, trim = 1.0f / std::tanh (std::max (0.75f, drive * 0.9f));
        os.process (l, r, n, [&, first = std::tanh (0.08f * h)] (float x, int c) { float y = std::tanh (x * drive + 0.08f * h) - first; if (sc > 0.005f) { auto& p = peak[c]; auto& p2 = peak2[c]; juce::ignoreUnused (p2); y = std::tanh (p.bell (y, g1)); } return y * trim; });
        const float cr = v[crush] / 100.0f, steps = std::exp2 (9.0f - 6.0f * cr), keep = cr < 0.01f ? 1.0f : std::min (1.0f, 44100.0f * std::pow (0.12f, cr) / (float) sr), wet = v[room] / 100.0f; const float under = clean * 0.85f; lowCut.set (sr, 90.0f);
        for (int i = 0; i < n; ++i)
        {
            const float gate = q.dirtHold * h > 0.01f ? std::pow (envBuf[i], 0.75f) : 1.0f; float a = l[i] * gate * vel, b = r[i] * gate * vel; if (cr >= 0.01f) { tick += keep; if (tick >= 1) { tick -= 1; hold[0] = std::round (a * steps) / steps; hold[1] = std::round (b * steps) / steps; } a = hold[0]; b = hold[1]; }
            const float bass = std::tanh (bassBuf[i] * (1.5f + 6.0f * h)) * 0.42f; a = dc[0].process (a) * (1.0f - 0.3f * under) + cleanBuf[i] * under * 0.6f + bass; b = dc[1].process (b) * (1.0f - 0.3f * under) + cleanBuf[i] * under * 0.6f + bass; float ra, rb; rm.process (a * wet, b * wet, 0.8f, 0.45f, 0.35f, ra, rb); l[i] = softCeiling (a * 0.85f + ra * 0.9f); r[i] = softCeiling (b * 0.85f + rb * 0.9f);
        }
    }
    std::unique_ptr<juce::Component> createExtra (FxProcessor& p) override { return std::make_unique<Panel> (*this, p); }
    static juce::AudioBuffer<float> one (std::vector<float> v, double seconds = 1.6) { KickFactory k; k.sr = 48000; k.prepare (48000); v[play] = 0; k.noteOn (29, 1.0f); const int lat = k.latency(), n = (int) (seconds * 48000) / 32 * 32; juce::AudioBuffer<float> b (2, n + lat + 32); b.clear(); Transport t; t.beatsPerSample = 2.0 / 48000; for (int i = 0; i + 32 <= b.getNumSamples(); i += 32) k.process (b.getWritePointer (0, i), b.getWritePointer (1, i), 32, v.data(), t); juce::AudioBuffer<float> o (2, n); for (int c = 0; c < 2; ++c) { o.copyFrom (c, 0, b, c, lat, n); o.applyGainRamp (c, n - 4800, 4800, 1, 0); } return o; }
    std::atomic<double> bpm { 120 };
private:
    void hit (float midi, float velocity) { old = lastX; fade = 96; on = true; age = 0; phase = 0; hz = noteToHz (midi); vel = 0.4f + 0.6f * velocity; }
    class Panel : public juce::Component, private juce::Timer
    {
    public:
        Panel (KickFactory& e, FxProcessor& p) : engine (e), proc (p), wav ("Drag kick", "This kick as a sound.", [this] { return writeWavFile (one (valuesOf (proc)), 48000.0, dragFile ("Kick Factory kick.wav")); }), loop ("Drag 2 bars", "Two bars of the beat. Pick a beat in the Play box first.", [this] { KickFactory k; auto v = valuesOf (proc); if (v[play] < 0.5f) v[play] = 1; return writeWavFile (renderEngine (k, v, engine.bpm.load(), 8.0), 48000.0, dragFile ("Kick Factory " + juce::String (juce::roundToInt (engine.bpm.load())) + " bpm.wav")); })
        { hitButton.setTooltip ("Hear it."); hitButton.onClick = [this] { proc.keyboard.noteOn (1, 29, 1.0f); proc.keyboard.noteOff (1, 29, 0); }; for (auto* c : std::initializer_list<juce::Component*> { &hitButton, &wav, &loop }) addAndMakeVisible (c); refresh(); startTimerHz (12); }
        void resized() override { auto r = getLocalBounds().withTrimmedRight (4); layRow (r.removeFromBottom (36), { &hitButton, &wav, &loop }, 10); r.removeFromBottom (8); area = r; }
        void paint (juce::Graphics& g) override
        {
            const auto b = area.toFloat().reduced (1.5f); g.setColour (colours::soft); g.fillRoundedRectangle (b, 12); g.setColour (colours::pink); const int n = shape_.getNumSamples(); const float w = b.getWidth() - 16; if (n > 0) for (float x = 0; x < w; x += 2) { const int a = (int) ((float) n * x / w), m = std::max (1, std::min (n - a, (int) ((float) n * 2 / w))); const auto q = shape_.findMinMax (0, a, m); g.fillRect (b.getX() + 8 + x, b.getCentreY() - q.getEnd() * b.getHeight() * 0.46f, 2.0f, std::max (1.5f, (q.getEnd() - q.getStart()) * b.getHeight() * 0.46f)); }
            const int k = (int) getControl (proc, "note"); g.setColour (colours::ink); g.drawRoundedRectangle (b, 12, 2.5f); g.setFont (font (15, true)); g.drawText (k == 0 ? "Tuned to the key you play" : "Tuned to " + juce::String (keyNames()[(size_t) (k - 1)]), area.reduced (14, 8).removeFromTop (20), juce::Justification::right);
        }
    private:
        void timerCallback() override { refresh(); }
        void refresh() { auto v = valuesOf (proc); if (v != seen) { seen = v; shape_ = one (v, 0.7); repaint(); } }
        KickFactory& engine; FxProcessor& proc; juce::TextButton hitButton { "Hit it" }; DragButton wav, loop; juce::Rectangle<int> area; juce::AudioBuffer<float> shape_; std::vector<float> seen;
    };
    Oversampled os; Room rm; Noise noise; Filter peak[2], peak2[2], lowCut; DcBlock dc[2]; Waiting waiting; bool on = false; juce::int64 last = -1; int fade = 0; float age = 100, phase = 0, hz = 43.65f, vel = 1, hold[2] {}, tick = 1, bassP = 0, bassAmp = 0, old = 0, lastX = 0;
};
} // namespace msg::fx
