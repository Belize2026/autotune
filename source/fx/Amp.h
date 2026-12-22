#pragma once
#include "fx/Parts.h"

namespace msg::fx
{
// A guitar amp and speaker. Used by Scene Amp and Scene Guitar.
struct Amp
{
    enum Kind { Clean, Crunch, Metalcore, Fuzz, BassAmp, Tiny };
    static std::vector<const char*> names() { return { "Clean", "Crunch", "Metalcore", "Fuzz", "Bass", "Tiny" }; }
    static std::vector<const char*> cabs() { return { "None", "Small", "Big", "Old radio" }; }

    void prepare (double rate)
    {
        sr = rate; os.prepare();
        for (int c = 0; c < 2; ++c) { for (auto* f : { &tight[c], &push[c], &low[c], &mid[c], &high[c], &cabLow[c], &cabHigh[c], &cabHigh2[c], &cabPeak[c], &cabDip[c] }) f->reset(); dc[c].reset(); set[c] = -1; }
    }
    int latency() const { return os.latency(); }

    // Everything from 0 to 1. bass, middle and treble are flat at 0.5.
    void process (float* l, float* r, int n, int kind, float gain, float tightness, float bass, float middle, float treble, int cab)
    {
        struct K { float drive, pushHz, pushGain, bias, level; };
        static const K kinds[] = { { 2.0f, 1200, 1.2f, 0.02f, 0.95f }, { 18.0f, 900, 1.8f, 0.12f, 0.72f }, { 90.0f, 1100, 2.6f, 0.05f, 0.62f }, { 140.0f, 500, 1.3f, 0.35f, 0.58f }, { 10.0f, 700, 1.4f, 0.1f, 0.9f }, { 30.0f, 1700, 3.0f, 0.2f, 0.7f } };
        const auto& k = kinds[kind];
        const float drive = 1.0f + (k.drive - 1.0f) * std::pow (gain, 1.7f) + gain * 1.5f, trim = k.level / std::pow (drive, 0.12f), bias = k.bias * gain;
        auto tone = [] (float x) { return std::pow (10.0f, (x - 0.5f) * 1.3f); };
        const float g1 = tone (bass), g2 = tone (middle), g3 = tone (treble);
        for (int c = 0; c < 2; ++c)
        {
            tight[c].set (sr, 30.0f * std::pow (12.0f, tightness)); push[c].set (sr, k.pushHz, 0.6f);
            low[c].set (sr, 120.0f, 0.7f); mid[c].set (sr, 750.0f, 0.7f); high[c].set (sr, 3200.0f, 0.7f);
        }
        float* io[2] = { l, r };
        for (int c = 0; c < 2; ++c) for (int i = 0; i < n; ++i) io[c][i] = push[c].bell (tight[c].highpass (io[c][i]), k.pushGain);
        const float flat = std::tanh (bias);
        os.process (l, r, n, [=] (float x, int)
        {
            const float a = std::tanh (x * drive * 0.6f + bias) - flat;      // two stages, like two valves in a row
            return (kind == Fuzz ? juce::jlimit (-0.8f, 0.8f, a * 3.0f) : std::tanh (a * (1.0f + gain * 1.6f))) * trim;
        });
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < n; ++i)
            {
                float x = dc[c].process (io[c][i]);
                x = high[c].bell (mid[c].bell (low[c].bell (x, g1), g2), g3);
                io[c][i] = speaker (x, c, cab);
            }
    }

private:
    float speaker (float x, int c, int cab)
    {
        if (cab == 0) return x * 0.7f;
        struct C { float lowHz, peakHz, peak, dipHz, dip, topHz; };
        static const C cabs_[] = { {}, { 130, 2300, 1.7f, 600, 0.8f, 5600 }, { 75, 2700, 2.0f, 420, 0.62f, 4900 }, { 420, 1500, 2.6f, 3000, 0.6f, 3300 } };
        const auto& q = cabs_[cab];
        if (cab != set[c]) { set[c] = cab; cabLow[c].set (sr, q.lowHz, 0.9f); cabPeak[c].set (sr, q.peakHz, 1.1f); cabDip[c].set (sr, q.dipHz, 0.9f); cabHigh[c].set (sr, q.topHz, 0.9f); cabHigh2[c].set (sr, q.topHz * 1.15f, 0.6f); }
        x = cabDip[c].bell (cabPeak[c].bell (cabLow[c].highpass (x), q.peak), q.dip);
        return cabHigh2[c].lowpass (cabHigh[c].lowpass (x)) * 1.05f;
    }
    double sr = 44100.0;
    Oversampled os;
    Filter tight[2], push[2], low[2], mid[2], high[2], cabLow[2], cabHigh[2], cabHigh2[2], cabPeak[2], cabDip[2];
    DcBlock dc[2];
    int set[2] { -1, -1 };
};
} // namespace msg::fx
