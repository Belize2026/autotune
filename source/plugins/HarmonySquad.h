#pragma once
#include "fx/Parts.h"
#include "dsp/FormantShifter.h"
#include "msg/MsgDSP.h"

namespace msg::fx
{
// Up to four backing singers that stay in your key.
class HarmonySquad : public Engine
{
public:
    enum { amount, key, scale, squad, lead, size, robot, loose, wide, room };

    static const Info& info()
    {
        static const Info i {
            "Harmony Squad", "Up to four backing singers made from your voice. They always sing in your key. Use it on one voice at a time.",
            {
                { "amount", "Squad", "How loud the backing singers are.", 0, 100, 70, "%" },
                choice ("key", "Key", "The key of your song. Key Buddy can find it for you.", keyNames(), 9),
                choice ("scale", "Scale", "Minor sounds darker, major sounds happier.", scaleNames(), 1),
                choice ("squad", "Who sings", "The notes your squad sings.",
                        { "One above", "Two above", "One below", "Above and below", "Octaves", "Big choir", "Power fifths", "Girl group" }, 1),
                { "lead", "Your voice", "How loud your own voice is.", 0, 100, 100, "%" },
                { "size", "Voice size", "Left makes the singers deeper, right makes them smaller and cuter.", -100, 100, 0 },
                { "robot", "Robot", "High snaps every singer hard to the note. Low lets them slide like you do.", 0, 100, 70 },
                { "loose", "Loose", "Each singer is a little early, late and out of tune, like real people.", 0, 100, 35 },
                { "wide", "Wide", "Spreads the singers left and right.", 0, 100, 80 },
                { "room", "Room", "Puts only the singers in a room behind you.", 0, 100, 20 },
            },
            {
                { "Two Friends", "A third and a fifth above. The classic.", {} },
                { "Angel Choir", "Four high singers in a big room.", { { "squad", 5 }, { "size", 25 }, { "room", 65 }, { "loose", 60 }, { "wide", 100 }, { "output", -1.5f } } },
                { "Hyperpop Stack", "Small, bright and very robotic.", { { "squad", 7 }, { "size", 55 }, { "robot", 100 }, { "loose", 10 }, { "amount", 85 } } },
                { "Dark Twin", "One deep voice under you.", { { "squad", 2 }, { "size", -45 }, { "loose", 15 }, { "wide", 20 } } },
                { "Octave Wall", "High and low copies of the same note.", { { "squad", 4 }, { "robot", 85 }, { "amount", 80 } } },
                { "Emo Chorus", "Above and below, a bit messy.", { { "squad", 3 }, { "loose", 75 }, { "amount", 75 }, { "room", 30 } } },
                { "Only The Squad", "Just the backing singers, without you.", { { "lead", 0 }, { "squad", 5 }, { "amount", 100 } } },
            }, { "Controls" }, false, 0 };
        return i;
    }

    void prepare (double rate) override
    {
        pitch.prepare (rate); room_.prepare (rate); noise = {}; target = 57.0f;
        for (auto& s : singers) { s.shift.prepare (rate, 22.0f, 16.0f, 7.0f); s.body.prepare (rate); s.wait.prepare ((int) (rate * 0.06)); s.ratio = 1.0f; s.wander = s.level = 0.0f; s.note = 57.0f; s.step = 0; }
    }

    void process (float* l, float* r, int n, const float* v, const Transport&) override
    {
        static const int steps[8][4] = { { 2, 99, 99, 99 }, { 2, 4, 99, 99 }, { -2, 99, 99, 99 }, { 2, -3, 99, 99 }, { 7, -7, 99, 99 }, { 2, 4, 7, -7 }, { 4, -3, 99, 99 }, { 2, 4, 7, 9 } };
        static const float place[4] = { -0.8f, 0.8f, 0.45f, -0.45f }, lateMs[4] = { 9.0f, 14.0f, 21.0f, 5.0f }, cents[4] = { 7.0f, -8.0f, 11.0f, -5.0f };
        const bool minor = v[scale] > 0.5f; const int home = (int) v[key];
        const float vol = v[amount] / 100.0f * 0.85f, me = v[lead] / 100.0f, spread = v[wide] / 100.0f, lo = v[loose] / 100.0f, hard = v[robot] / 100.0f, body = std::exp2 (v[size] / 100.0f * 0.55f), wet = v[room] / 100.0f;
        for (int i = 0; i < n; ++i)
        {
            const float x = 0.5f * (l[i] + r[i]);
            if (pitch.push (x) && pitch.voiced && pitch.since > 1) target = pitch.note();
            const int deg = nearestDegree (home, minor, target);
            const float mine = (float) (home + scaleStep (minor, deg));
            float a = 0.0f, b = 0.0f;
            for (int k = 0; k < 4; ++k)
            {
                auto& s = singers[k];
                const int st = steps[(int) v[squad]][k];
                const float want = st < 90 ? 1.0f : 0.0f;
                s.level += (want - s.level) * 0.0005f;
                if (st > 90 && s.level < 0.001f) continue;
                if (st < 90) s.step = st;
                if ((i & 15) == 0)
                {
                    s.wander += (noise.next() * cents[k] * lo - s.wander) * 0.004f;
                    // Hard: exactly on the note of the key. Soft: the same distance from whatever you sing.
                    const float note = (float) (home + scaleStep (minor, deg + s.step)) + (1.0f - hard) * juce::jlimit (-0.7f, 0.7f, target - mine);
                    s.note += (note - s.note) * (0.25f + 0.7f * hard);
                    s.ratio = std::exp2 ((s.note + (cents[k] * lo + s.wander * 3.0f) * 0.01f - target) / 12.0f);
                }
                s.wait.push (x);
                const float in = s.wait.read (1.0f + lateMs[k] * lo * 0.001f * (float) sr);
                const double hz = std::max (60.0f, pitch.hz);
                const float up = s.shift.process (in, s.ratio, sr / hz);
                s.body.setFundamental (hz * s.ratio); s.body.setRatio (juce::jlimit (0.5f, 2.0f, body / std::pow (s.ratio, 0.85f)));
                const float y = s.body.processSample (up) * s.level * (std::abs (s.step) >= 7 ? 0.75f : 1.0f);
                const float p = place[k] * spread;
                a += y * std::min (1.0f, 1.0f - p); b += y * std::min (1.0f, 1.0f + p);
            }
            float ra, rb; room_.process (a * wet, b * wet, 1.8f, 0.7f, 0.6f, ra, rb);
            l[i] = l[i] * me + (a + ra * 1.2f) * vol; r[i] = r[i] * me + (b + rb * 1.2f) * vol;
        }
    }

private:
    struct Singer { msg::PitchShifter shift; hardtune::FormantShifter body; Delay wait; float ratio = 1.0f, note = 60.0f, wander = 0.0f, level = 0.0f; int step = 0; };
    Singer singers[4];
    VoicePitch pitch;
    Room room_;
    Noise noise;
    float target = 57.0f;
};
} // namespace msg::fx
