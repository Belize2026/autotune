#pragma once
#include "fx/Squash.h"

namespace msg::fx
{
// One knob from a close whisper to a proud shout. A vocal compressor, a gate and tone, moving together.
class InsideVoice : public Squeezer
{
public:
    enum { place, control, quiet, ess, close, air, match };
    static const Info& info()
    {
        static const Info i {
            "Inside Voice", "People say: use your inside voice. Left is a close, soft voice right by your ear. Right is your outside voice: big, bright and proud.",
            {
                { "place", "Inside or outside", "Left is inside. Right is outside.", -100, 100, -40 },
                { "control", "Volume control", "Keeps every word at the same level.", 0, 100, 55 },
                { "quiet", "Quiet room", "Turns down the room between your words.", 0, 100, 35 },
                { "ess", "Soft S", "Makes S sounds gentle.", 0, 100, 45 },
                { "close", "Right by your ear", "More warmth, like a mouth near the microphone.", 0, 100, 25 },
                { "air", "Breath", "More air on top.", 0, 100, 25 },
                onOff ("match", "Same loudness", "Keeps it as loud as before, so you can hear the real difference.", true),
            },
            {
                { "Bedroom Whisper", "Close and soft.", {} },
                { "Outside Voice", "Big and proud.", { { "place", 80 }, { "control", 70 }, { "air", 40 }, { "close", 10 } } },
                { "Secret", "Almost inside your head.", { { "place", -100 }, { "close", 75 }, { "air", 80 }, { "ess", 75 }, { "control", 85 } } },
                { "Just Tidy", "Your voice, only steady.", { { "place", 0 }, { "close", 0 }, { "air", 10 }, { "control", 45 } } },
                { "Main Character", "On top of everything.", { { "place", 45 }, { "control", 90 }, { "air", 60 }, { "ess", 60 } } },
                { "Library", "Very quiet between the words.", { { "place", -70 }, { "quiet", 95 }, { "control", 60 } } },
            }, { "Controls" }, false, 1, 190 };
        return i;
    }
    static float line (const float* v) { return -10.0f - 0.26f * v[control]; }
    static float slope (const float* v) { return std::min (1.0f, v[control] / 6.0f) * slopeOf (2.5f + 0.035f * v[control] + 0.015f * std::abs (v[place])); }
    float shape (float db, const std::vector<float>& v) const override { return db - squash (db, line (v.data()), slope (v.data()), 9.0f); }
    void prepare (double rate) override { fair.prepare (rate); story.prepare (rate); os.prepare(); gr = shut = sNow = 0; gate = 1; open = 0; for (int c = 0; c < 2; ++c) { hp[c].reset(); warm[c].reset(); front[c].reset(); top[c].reset(); sHi[c].reset(); sAll[c].reset(); } key.setup (rate, 1.0f, 35.0f); key.reset(); ess_.setup (rate, 0.5f, 25.0f); ess_.reset(); }
    int latency() const override { return os.latency(); }
    void process (float* l, float* r, int n, const float* v, const Transport&) override
    {
        const float p = v[place] / 100.0f, in = std::max (0.0f, -p), out = std::max (0.0f, p), at = line (v), sl = slope (v), up = glideFor (sr, 4.0 - 2.5 * out + 3.0 * in), down = glideFor (sr, 140.0 - 60.0 * out + 120.0 * in), q = v[quiet] / 100.0f, s = v[ess] / 100.0f;
        const float warmDb = 5.0f * v[close] / 100.0f + 3.0f * in - 2.5f * out, frontDb = 6.0f * out - 4.0f * in, topDb = 9.0f * v[air] / 100.0f + 3.5f * in + 2.0f * out, a = dbToGain (warmDb) - 1.0f, f = dbToGain (frontDb), z = dbToGain (topDb) - 1.0f, gateUp = glideFor (sr, 3.0), gateDown = glideFor (sr, 90.0), drive = 0.75f * out;
        for (int c = 0; c < 2; ++c) { hp[c].set (sr, 70.0f + 40.0f * out); warm[c].set (sr, 230.0f, 0.6f); front[c].set (sr, 2700.0f, 0.7f); top[c].set (sr, 9000.0f, 0.6f); sHi[c].set (sr, 5800.0f, 0.8f); sAll[c].set (sr, 7500.0f, 0.5f); } float x[2][kChunk];
        for (int i = 0; i < n; ++i)
        {
            x[0][i] = l[i]; x[1][i] = r[i]; float y[2] = { hp[0].highpass (l[i]), hp[1].highpass (r[i]) }; const float level = key.process (loudest (y[0], y[1])), db = gainToDb (level + 1.0e-6f);
            // The gate opens above the line and closes 8 dB lower, so words are not chopped.
            const float gateLine = -66.0f + 26.0f * q; if (db > gateLine) open = 1; else if (db < gateLine - 8.0f) open = 0; const float to = open > 0.5f ? 1.0f : 1.0f - 0.96f * std::min (1.0f, q * 2.0f); gate += (to - gate) * (to > gate ? gateUp : gateDown);
            const float want = squash (db, at, sl, 9.0f); gr += (want - gr) * (want > gr ? up : down); const float g = dbToGain (-gr) * gate; for (int c = 0; c < 2; ++c) { float w = y[c] * g; w += a * warm[c].lowpass (w); w = front[c].bell (w, f); w += z * top[c].highpass (w); y[c] = w; }
            const float h0 = sHi[0].highpass (y[0]), h1 = sHi[1].highpass (y[1]), hiss = ess_.process (loudest (h0, h1)), line_ = 0.09f * std::pow (0.12f, s), cut = hiss > line_ && s > 0.003f ? line_ / hiss - 1.0f : 0.0f; sNow += (cut - sNow) * 0.05f; l[i] = sAll[0].bell (y[0], 1.0f + sNow); r[i] = sAll[1].bell (y[1], 1.0f + sNow); held[i] = gr;
        }
        const float boost = 1.0f + 3.0f * out; os.process (l, r, n, [=] (float w, int) { return drive < 0.003f ? w : tube (w * boost, drive) / boost; });
        for (int i = 0; i < n; ++i) { const float m = fair.process (0.5f * (x[0][i] * x[0][i] + x[1][i] * x[1][i]), 0.5f * (l[i] * l[i] + r[i] * r[i]), v[match] > 0.5f); l[i] = softCeiling (l[i] * m); r[i] = softCeiling (r[i] * m); story.push (loudest (x[0][i], x[1][i]), loudest (l[i], r[i]), held[i]); }
    }
private:
    Oversampled os; Filter hp[2], warm[2], front[2], top[2], sHi[2], sAll[2]; Envelope key, ess_; float gr = 0, shut = 0, sNow = 0, gate = 1, open = 0, held[kChunk] {};
};
} // namespace msg::fx
