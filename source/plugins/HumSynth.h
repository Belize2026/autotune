#pragma once
#include "fx/NotePanel.h"
#include "plugins/IdolSynth.h"

namespace msg::fx
{
// Sing or hum a tune and a synth plays it.
class HumSynth : public Engine
{
public:
    enum { amount, sound, voice, key, scale, octave, chord, steady, sense, slide, bright };

    static const Info& info()
    {
        static const Info i {
            "Hum to Synth", "Hum a tune and a synth plays it. Then drag the notes into your song as MIDI. No piano skills needed.",
            {
                { "synth", "Synth", "How loud the synth is.", 0, 100, 80, "%" },
                choice ("sound", "Sound", "What plays your tune.", sounds(), 1),
                { "voice", "Your voice", "How loud your real voice is.", 0, 100, 0, "%" },
                choice ("key", "Key", "The key of your song.", keyNames(), 9),
                choice ("scale", "Notes", "Which notes it may use.", { "Major", "Minor", "Any note" }, 1),
                choice ("octave", "Octave", "Moves the synth up or down.", { "2 down", "1 down", "Same as you", "1 up", "2 up" }, 3),
                choice ("chord", "Chord", "Play one note, or build a chord on it.", { "One note", "Octaves", "Fifths", "Full chord" }, 0),
                { "steady", "Ignore wobbles", "How long a note must last before it counts. Turn up if it plays wrong little notes.", 10, 250, 45, "ms" },
                { "sense", "Listen harder", "Turn up if it misses quiet singing.", 0, 100, 60 },
                { "slide", "Follow slides", "The synth bends with your voice instead of staying on the note.", 0, 100, 0 },
                { "bright", "Bright", "Opens the synth up.", 0, 100, 65 },
            },
            {
                { "Hum A Lead", "A cute lead plays along.", {} },
                { "Hum A Bass Line", "Your voice, two octaves down.", { { "sound", 3 }, { "octave", 1 }, { "bright", 55 }, { "steady", 60 }, { "output", 2 } } },
                { "Hum Big Chords", "A whole wall of saws.", { { "sound", 0 }, { "chord", 3 }, { "octave", 2 }, { "steady", 90 }, { "output", -2.5f } } },
                { "Bells On My Voice", "Keeps your voice and adds bells.", { { "sound", 2 }, { "voice", 100 }, { "synth", 55 }, { "octave", 4 } } },
                { "Boss Fight Hum", "A game console sings your tune.", { { "sound", 5 }, { "steady", 30 }, { "output", -5 } } },
                { "Theremin", "Slides everywhere, like an old ghost film.", { { "sound", 1 }, { "slide", 100 }, { "scale", 2 }, { "bright", 45 } } },
            }, { "Controls" }, false, 0, 200, 0 };
        return i;
    }
    static std::vector<const char*> sounds() { return { "Hyperpop Saws", "Sugar Lead", "Phone Bells", "Reese", "Trance Pluck", "Boss Fight", "Angel Choir", "Toy Piano" }; }

    HumSynth()
    {
        for (auto* s : sounds())
        {
            const juce::String n (s);
            if (n == "Boss Fight") bank.push_back (IdolSynth::presetValues (n, { { "arp", 0 }, { "octave", 2 }, { "mono", 1 } }));
            else bank.push_back (IdolSynth::presetValues (n, { { "octave", 2 }, { "mono", n == "Sugar Lead" || n == "Reese" ? 1.0f : 0.0f } }));
        }
    }

    void prepare (double rate) override
    {
        synth.sr = rate; synth.prepare (rate); pitch.prepare (rate); level.setup (rate, 3.0f, 60.0f); level.reset();
        std::fill (std::begin (on), std::end (on), -1); candidate = -1; now = -1; heldFor = quietFor = 0; gain = 0.0f; bend = 0.0f; mean = 57.0f; settings = -1;
    }
    int latency() const override { return synth.latency(); }

    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        const bool major = v[scale] < 0.5f, any = v[scale] > 1.5f; const int home = (int) v[key];
        // Changing the chord or octave while a note is held starts it again.
        const int s = (int) v[chord] + 10 * (int) v[octave] + 100 * (int) v[sound]; if (s != settings) { stop (t.ppq); settings = s; }
        const float open = 0.004f + 0.05f * std::pow (1.0f - v[sense] / 100.0f, 2.0f); const int need = (int) (v[steady] * 0.001f * (float) sr);
        for (int i = 0; i < n; ++i)
        {
            const float x = 0.5f * (l[i] + r[i]), e = level.process (std::abs (x));
            const bool fresh = pitch.push (x), singing = e > open && pitch.voiced;
            quietFor = singing ? 0 : quietFor + 1;
            if (fresh && singing)
            {
                const float note = pitch.note(); mean += (note - mean) * 0.5f;
                int want = any ? (int) std::round (note) : home + scaleStep (! major, nearestDegree (home, ! major, note));
                // Stay on the old note until you are clearly nearer to a new one.
                if (now >= 0 && std::abs (note - (float) now) < 0.7f) want = now;
                if (want != candidate) { candidate = want; heldFor = 0; }
            }
            if (singing && candidate >= 0) ++heldFor;
            if (singing && candidate != now && heldFor >= need) { stop (t.ppq + t.beatsPerSample * i); start (candidate, juce::jlimit (0.3f, 1.0f, 0.35f + e * 2.5f), v, t.ppq + t.beatsPerSample * std::max (0, i - need)); }
            if (now >= 0 && quietFor > (int) (sr * 0.07)) stop (t.ppq + t.beatsPerSample * i);
        }
        bend += (juce::jlimit (-2.0f, 2.0f, now >= 0 ? mean - (float) now : 0.0f) * v[slide] / 100.0f - bend) * 0.2f;
        synth.pitchBend (bend);
        auto& values = bank[(size_t) v[sound]]; values[IdolSynth::bright] = v[bright];
        float a[kChunk], b[kChunk]; synth.process (a, b, n, values.data(), t);
        const float g = v[amount] / 100.0f * 1.3f, me = v[voice] / 100.0f;
        for (int i = 0; i < n; ++i) { gain += (g - gain) * 0.005f; l[i] = softCeiling (l[i] * me + a[i] * gain); r[i] = softCeiling (r[i] * me + b[i] * gain); }
    }

    void save (juce::ValueTree& t) override { t.setProperty ("tidy", tidy.load(), nullptr); }
    void load (const juce::ValueTree& t) override { tidy = juce::jlimit (0, 3, (int) t.getProperty ("tidy", 2)); }
    std::unique_ptr<juce::Component> createExtra (FxProcessor&) override { return std::make_unique<NotePanel> (log, tidy, "Hum to Synth", "Put this on a microphone track and hum a tune."); }

    NoteLog log; std::atomic<int> tidy { 2 };

private:
    void start (int note, float vel, const float* v, double beat)
    {
        now = note;
        const int up = note + 12 * ((int) v[octave] - 2);
        const bool maj = v[scale] < 0.5f; const int home = (int) v[key], deg = nearestDegree (home, ! maj, (float) note);
        const int two = home + scaleStep (! maj, deg + 2) - note, four = home + scaleStep (! maj, deg + 4) - note;
        const int kind = (int) v[chord]; int list[4] { 0, 99, 99, 99 };
        if (kind == 1) list[1] = 12;
        if (kind == 2) list[1] = 7;
        if (kind == 3) { list[1] = two; list[2] = four; list[3] = -12; }
        for (int k = 0; k < 4; ++k) if (list[k] < 90) { on[k] = juce::jlimit (12, 120, up + list[k]); synth.noteOn (on[k], vel); logs[k] = log.add (beat, on[k], vel); }
    }
    void stop (double beat)
    {
        for (int k = 0; k < 4; ++k) if (on[k] >= 0) { synth.noteOff (on[k]); log.finish (logs[k], beat); on[k] = -1; }
        now = -1;
    }
    IdolSynth synth; std::vector<std::vector<float>> bank; VoicePitch pitch; Envelope level;
    int on[4] { -1, -1, -1, -1 }, logs[4] {}, candidate = -1, now = -1, heldFor = 0, quietFor = 0, settings = -1;
    float gain = 0.0f, bend = 0.0f, mean = 57.0f;
};
} // namespace msg::fx
