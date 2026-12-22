#pragma once
#include "fx/Squash.h"

namespace msg::fx
{
// You draw two lines. The sound stays between them: never too quiet, never too loud.
class ComfortZone : public Squeezer
{
public:
    enum { strict, quietest, loudest_, speed, ignore, bottom };
    static const Info& info()
    {
        static const Info i {
            "Comfort Zone", "Drag the two lines. Your sound stays between them, so nothing is too quiet to hear and nothing is too loud to enjoy.",
            {
                { "strict", "How strict", "How firmly it keeps the sound between the lines.", 0, 100, 80, "%" },
                { "quietest", "Quietest", "Sounds below this line are lifted up. You can drag the line in the picture.", -60, 0, -26, "dB" },
                { "loudest", "Loudest", "Sounds above this line are held down. You can drag this one too.", -60, 0, -14, "dB" },
                { "speed", "Speed", "Left moves slowly like a hand on a volume knob. Right is fast.", 0, 100, 45 },
                { "ignore", "This is silence", "Anything quieter than this is left alone, so it does not lift noise.", -80, -30, -55, "dB" },
                { "bottom", "Ignore bass", "Low sounds do not move it.", 0, 100, 20 },
            },
            {
                { "Podcast Calm", "One steady voice.", {} },
                { "Narrow Zone", "Everything is the same.", { { "quietest", -18 }, { "loudest", -16 }, { "strict", 100 }, { "speed", 60 } } },
                { "Only Lift", "Brings up quiet words.", { { "loudest", 0 }, { "quietest", -22 } } },
                { "Only Hold", "Stops loud shouts.", { { "quietest", -60 }, { "loudest", -18 }, { "speed", 75 } } },
                { "Night Mode", "Listen at night. No surprises.", { { "quietest", -28 }, { "loudest", -24 }, { "strict", 95 }, { "speed", 70 } } },
                { "Slow Hands", "Rides the volume like a person.", { { "speed", 8 }, { "strict", 90 }, { "quietest", -22 }, { "loudest", -18 } } },
            }, { "Controls" }, false, 1, 230 };
        return i;
    }
    // Positive goes down, negative comes up.
    static float change (float db, const float* v) { const float s = v[strict] / 100.0f, lo = std::min (v[quietest], v[loudest_]), hi = std::max (v[quietest], v[loudest_]); if (db > hi) return (db - hi) * s; if (db < lo) return -std::min (26.0f, lo - db) * s * clamp01 ((db - v[ignore]) / 6.0f + 1.0f); return 0.0f; }
    float shape (float db, const std::vector<float>& v) const override { return db - change (db, v.data()); }
    void prepare (double rate) override { story.prepare (rate); gr = 0; for (auto& f : side) f.reset(); key.setup (rate, 2.0f, 70.0f); key.reset(); wait = (int) (rate * 0.004); for (auto& d : late) d.prepare (wait); }
    int latency() const override { return (int) (sr * 0.004); }
    void process (float* l, float* r, int n, const float* v, const Transport&) override
    {
        const float k = v[speed] / 100.0f, down = glideFor (sr, 90.0 * std::pow (0.015, (double) k)), up = glideFor (sr, 900.0 * std::pow (0.06, (double) k)); for (auto& f : side) f.set (sr, 20.0f * std::pow (15.0f, v[bottom] / 100.0f));
        for (int i = 0; i < n; ++i)
        {
            const float big = Squeezer::loudest (l[i], r[i]), db = gainToDb (key.process (Squeezer::loudest (side[0].highpass (l[i]), side[1].highpass (r[i]))) + 1.0e-6f), want = change (db, v); gr += (want - gr) * (want > gr ? down : up); const float g = dbToGain (-gr);
            l[i] = softCeiling (late[0].process (l[i]) * g); r[i] = softCeiling (late[1].process (r[i]) * g); story.push (big, Squeezer::loudest (l[i], r[i]), gr);
        }
    }
    std::unique_ptr<juce::Component> createExtra (FxProcessor& p) override
    {
        auto values = std::make_shared<std::vector<float>> (p.info.params.size()); auto w = std::make_unique<SqueezeView> (story, p, [this, values] (float db) { return shape (db, *values); }, std::vector<SqueezeView::Line> { { "loudest", "Loudest" }, { "quietest", "Quietest" } });
        w->before = [values, &p] { for (size_t k = 0; k < values->size(); ++k) (*values)[k] = getControl (p, p.info.params[k].id); }; return w;
    }
private:
    Filter side[2]; Envelope key; msg::FixedDelay late[2]; int wait = 1; float gr = 0;
};
} // namespace msg::fx
