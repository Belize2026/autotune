#pragma once
#include "fx/NotePanel.h"
#include "plugins/DrumLab.h"

namespace msg::fx
{
// Beatbox with your mouth and real drums come out.
class BeatboxBuddy : public Engine
{
public:
    enum { amount, voice, kit, sense, kicks, hats, punch, dirt, room, bass };

    static const Info& info()
    {
        static const Info i {
            "Beatbox Buddy", "Beatbox with your mouth and real drums come out. Say B for a kick, K or Psh for a snare and Ts for a hat. Tapping a table works too.",
            {
                { "drums", "Drums", "How loud the drums are.", 0, 100, 85, "%" },
                { "voice", "Your mouth", "How loud your real beatbox is.", 0, 100, 0, "%" },
                choice ("kit", "Kit", "The set of drum sounds.", { "Hyper", "Trap", "Rave", "Hardcore", "Toy", "Garage" }, 0),
                { "sense", "Listen harder", "Turn up if it misses hits. Turn down if it adds extra ones.", 0, 100, 60 },
                { "kicks", "More kicks", "Turn up if your kicks come out as snares. Turn down if snares come out as kicks.", -100, 100, 0 },
                { "hats", "More hats", "Turn up if your hats come out as snares.", -100, 100, 0 },
                { "punch", "Punch", "How hard the drums hit.", 0, 100, 55 },
                { "dirt", "Dirt", "Distorts the kit.", 0, 100, 10 },
                { "room", "Room", "Puts the kit in a space.", 0, 100, 15 },
                { "bass", "808 under kick", "Plays a low 808 note with every kick.", 0, 100, 0 },
            },
            {
                { "Mouth To Hyperpop", "Tight and bright.", {} },
                { "Mouth To Trap", "Kicks come with an 808.", { { "kit", 1 }, { "bass", 75 }, { "punch", 45 } } },
                { "Mouth To Hardcore", "Loud and broken.", { { "kit", 3 }, { "dirt", 60 }, { "punch", 85 }, { "room", 30 } } },
                { "Toy Drums", "Small and cute.", { { "kit", 4 }, { "punch", 25 }, { "room", 30 } } },
                { "Both Together", "Your beatbox with drums on top.", { { "voice", 80 }, { "drums", 65 } } },
            }, { "Controls" }, false, 0, 200, 0 };
        return i;
    }

    BeatboxBuddy() { for (auto& p : DrumLab::info().params) values.push_back (p.defaultValue); values[DrumLab::play] = 2.0f; }

    void prepare (double rate) override
    {
        drums.sr = rate; drums.prepare (rate); finder.prepare (rate); a.reset(); b.reset(); c.reset(); left = 0; low = mid = high = peak = 0.0f; look = (int) (rate * 0.014); gain = 0.0f;
        for (auto& d : dry) d.prepare (look + drums.latency() + 8);
    }
    int latency() const override { return (int) (sr * 0.014) + drums.latency(); }

    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        a.set (sr, 180.0f, 0.7f); b.set (sr, 1600.0f, 0.5f); c.set (sr, 6500.0f, 0.7f);
        const float s = v[sense] / 100.0f, me = v[voice] / 100.0f, g = v[amount] / 100.0f * 1.15f; const int late = latency();
        float mine[2][kChunk];
        for (int i = 0; i < n; ++i)
        {
            const float x = 0.5f * (l[i] + r[i]);
            dry[0].push (l[i]); dry[1].push (r[i]); mine[0][i] = dry[0].at (late); mine[1][i] = dry[1].at (late);
            const float p = a.lowpass (x), q = b.bandpass (x), h = c.highpass (x);
            if (left > 0)
            {
                // Listen to the first moment of the hit, then decide what it was.
                low += p * p; mid += q * q; high += h * h; peak = std::max (peak, std::abs (x));
                if (--left == 0)
                {
                    const float total = low + mid + high + 1.0e-9f, kickNeed = 0.45f * std::exp2 (-v[kicks] / 60.0f), hatNeed = 0.5f * std::exp2 (-v[hats] / 90.0f), vel = juce::jlimit (0.35f, 1.0f, 0.3f + peak * 1.4f);
                    const int note = low / total > kickNeed ? 36 : high / total > hatNeed ? 42 : 38;
                    drums.noteOn (note, vel); if (note == 36 && v[bass] > 0.5f) drums.noteOn (35, vel);
                    log.finish (log.add (t.ppq + t.beatsPerSample * (i - look), note, vel), t.ppq + t.beatsPerSample * (i - look) + 0.2);
                }
            }
            else if (finder.process (x, s, 85.0f)) { left = look; low = mid = high = peak = 0.0f; }
        }
        values[DrumLab::punch] = v[punch]; values[DrumLab::kit] = v[kit]; values[DrumLab::dirt] = v[dirt]; values[DrumLab::room] = v[room]; values[DrumLab::vol5] = v[bass];
        drums.process (l, r, n, values.data(), t);
        for (int i = 0; i < n; ++i) { gain += (g - gain) * 0.005f; l[i] = softCeiling (l[i] * gain + mine[0][i] * me); r[i] = softCeiling (r[i] * gain + mine[1][i] * me); }
    }

    void save (juce::ValueTree& t) override { t.setProperty ("tidy", tidy.load(), nullptr); }
    void load (const juce::ValueTree& t) override { tidy = juce::jlimit (0, 3, (int) t.getProperty ("tidy", 2)); }
    std::unique_ptr<juce::Component> createExtra (FxProcessor&) override
    { return std::make_unique<NotePanel> (log, tidy, "Beatbox Buddy", "Put this on a microphone track and beatbox.", std::vector<std::pair<juce::String, int>> { { "Hat", 42 }, { "Snare", 38 }, { "Kick", 36 } }); }

    NoteLog log; std::atomic<int> tidy { 2 };

private:
    DrumLab drums; std::vector<float> values; HitFinder finder; Filter a, b, c; Delay dry[2];
    int left = 0, look = 600; float low = 0, mid = 0, high = 0, peak = 0, gain = 0;
};
} // namespace msg::fx
