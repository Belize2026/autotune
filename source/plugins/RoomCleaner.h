#pragma once
#include "fx/Spectrum.h"

namespace msg::fx
{
// Makes a bedroom recording sound more like a studio one.
class RoomCleaner : public Engine
{
public:
    enum { amount, hiss, echo, hum, rumble, ess, boxy, warmth, removed };

    static const Info& info()
    {
        static const Info i {
            "Room Cleaner", "Makes a bedroom recording sound more like a studio. Put it first, before autotune and other effects.",
            {
                { "amount", "Clean", "Turns all the cleaning up or down together.", 0, 100, 80, "%" },
                { "hiss", "Noise", "Removes steady noise like hiss, fans and computers. It learns the noise by itself in about two seconds.", 0, 100, 60 },
                { "echo", "Room echo", "Makes the room sound smaller and drier.", 0, 100, 35 },
                choice ("hum", "Hum", "Removes electric buzz. 50 is for the UK and Europe, 60 is for the USA.", { "Off", "50 Hz", "60 Hz" }, 1),
                { "rumble", "Rumble", "Cuts low rumble such as traffic and mic bumps.", 0, 100, 50 },
                { "ess", "Soft S", "Turns down sharp S and T sounds.", 0, 100, 30 },
                { "boxy", "Boxy", "Takes out the small room sound around 400 Hz.", 0, 100, 30 },
                { "warmth", "Warmth", "Puts a little body back.", 0, 100, 20 },
                onOff ("removed", "Hear removed", "Plays only what is being taken away. If you hear your voice, turn things down. Remember to switch it off."),
            },
            {
                { "Bedroom Vocal", "A good start for most home recordings.", {} },
                { "Noisy Laptop", "Strong noise removal for fans and hiss.", { { "amount", 100 }, { "hiss", 90 }, { "echo", 25 } } },
                { "Echoey Room", "For bare walls and kitchens.", { { "amount", 100 }, { "echo", 80 }, { "hiss", 45 }, { "boxy", 50 } } },
                { "Phone Recording", "For voice memos.", { { "hiss", 75 }, { "echo", 50 }, { "ess", 45 }, { "warmth", 60 }, { "rumble", 70 } } },
                { "Just a Tidy", "Very light. Hard to notice.", { { "amount", 50 }, { "hiss", 35 }, { "echo", 10 }, { "ess", 20 }, { "boxy", 15 } } },
            }, { "Controls" }, false, false, 0, 0, false };
        return i;
    }

    void prepare (double rate) override
    {
        box.prepare (rate, 4);
        const auto n = (size_t) box.size / 2 + 1;
        power.assign (n, 0.0f); slowPower.assign (n, 0.0f); floorNow.assign (n, 0.0f); for (auto& q : quietest) q.assign (n, 1.0e9f); tail.assign (n, 0.0f); gains.assign (n, 1.0f); smooth.assign (n, 1.0f);
        frames = 0; bucket = 0;
        for (int c = 0; c < 2; ++c)
        {
            for (auto& f : notch[c]) f.reset();
            hp[c].reset(); box1[c].reset(); warm[c].reset(); sSplit[c].reset();
            dry[c].prepare (box.size + kChunk);
        }
        sEnv.setup (rate, 1.0f, 60.0f); sEnv.reset(); allEnv.setup (rate, 5.0f, 120.0f); allEnv.reset();
    }
    int latency() const override { return box.latency(); }

    void process (float* l, float* r, int n, const float* v, const Transport&) override
    {
        const float a = v[amount] / 100.0f, noise = v[hiss] / 100.0f * a, room = v[echo] / 100.0f * a;
        for (int i = 0; i < n; ++i) { dry[0].push (l[i]); dry[1].push (r[i]); }

        box.process (l, r, n, [&] (auto& x, auto& y)
        {
            const float perSecond = (float) (sr / box.hop);
            const float die = std::pow (10.0f, -6.0f / (4.0f * perSecond));
            const auto count = x.size();
            // Remember the quietest moment of the last three seconds, in four parts. That is the noise.
            if (++frames >= (int) (perSecond * 0.75f)) { frames = 0; bucket = (bucket + 1) % 4; std::fill (quietest[bucket].begin(), quietest[bucket].end(), 1.0e9f); }
            for (size_t b = 0; b < count; ++b)
            {
                const float p = std::norm (x[b]) + std::norm (y[b]);
                power[b] += (p - power[b]) * 0.35f;
                slowPower[b] += (p - slowPower[b]) * 0.12f;
                if (p > 1.0e-9f) quietest[bucket][b] = std::min (quietest[bucket][b], slowPower[b]);   // skip true silence
                const float low = std::min ({ quietest[0][b], quietest[1][b], quietest[2][b], quietest[3][b] });
                floorNow[b] = low < 1.0e8f ? low * 1.8f : 0.0f;
                float g = 1.0f;
                const float now = std::max (p, 1.0e-12f);
                if (noise > 0.0f) g = std::min (g, std::max (dbToGain (-36.0f * noise), 1.0f - (1.0f + 2.5f * noise) * floorNow[b] / std::max (now * 0.5f, power[b])));
                if (room > 0.0f)
                {
                    // Once a frequency has fallen well below its last peak, what is left is mostly the room.
                    g = std::min (g, std::max (dbToGain (-24.0f * room), std::pow (std::min (1.0f, power[b] * 1.5f / (tail[b] + 1.0e-12f)), 1.5f * room)));
                }
                tail[b] = p > tail[b] ? tail[b] + (p - tail[b]) * 0.5f : tail[b] * die;
                gains[b] = std::max (0.0f, g);
            }
            for (size_t b = 0; b < count; ++b)
            {
                // Average with the neighbours, and close slower than it opens. This avoids watery sounds.
                const float g = 0.5f * gains[b] + 0.25f * (gains[b > 0 ? b - 1 : 0] + gains[std::min (count - 1, b + 1)]);
                smooth[b] += (g - smooth[b]) * (g > smooth[b] ? 0.8f : 0.4f);
                x[b] *= smooth[b]; y[b] *= smooth[b];
            }
        });

        const int humChoice = (int) v[hum];
        const float mains = humChoice == 2 ? 60.0f : 50.0f, notchDepth = humChoice > 0 ? a : 0.0f;
        float* io[2] = { l, r };
        for (int c = 0; c < 2; ++c)
        {
            for (int h = 0; h < 5; ++h) notch[c][(size_t) h].set (sr, mains * (float) (h + 1), 18.0f);
            hp[c].set (sr, 20.0f + 90.0f * v[rumble] / 100.0f * a);
            box1[c].set (sr, 420.0f, 1.0f); warm[c].set (sr, 180.0f, 0.8f); sSplit[c].set (sr, 5200.0f);
        }
        const float boxGain = dbToGain (-8.0f * v[boxy] / 100.0f * a), warmGain = dbToGain (4.5f * v[warmth] / 100.0f * a);
        const float essAmt = v[ess] / 100.0f * a;
        for (int i = 0; i < n; ++i)
        {
            float hi[2], lo[2];
            for (int c = 0; c < 2; ++c)
            {
                float& x = io[c][i];
                if (notchDepth > 0.0f) for (auto& f : notch[c]) { f.process (x); x -= f.band * f.k * notchDepth; }
                if (v[rumble] * a > 0.5f) x = hp[c].highpass (x);
                x = warm[c].bell (box1[c].bell (x, boxGain), warmGain);
                sSplit[c].process (x, lo[c], hi[c]);
            }
            const float s = sEnv.process (std::max (std::abs (hi[0]), std::abs (hi[1])));
            const float all = allEnv.process (std::max (std::abs (io[0][i]), std::abs (io[1][i])));
            // S sounds are mostly top end, so turn down only when the top wins.
            const float over = juce::jlimit (0.0f, 1.0f, (s / (all + 1.0e-4f) - 0.25f) * 2.5f);
            const float g = 1.0f - over * essAmt * 0.85f;
            for (int c = 0; c < 2; ++c)
            {
                const float clean = io[c][i] - hi[c] * (1.0f - g);
                io[c][i] = v[removed] > 0.5f ? dry[c].at (n - 1 - i + box.latency()) - clean : clean;
            }
        }
        float down = 0.0f;
        for (size_t b = 4; b < smooth.size() / 2; ++b) down += smooth[b];
        working.store (1.0f - down / (float) (smooth.size() / 2 - 4), std::memory_order_relaxed);
    }

private:
    SpectrumBox box;
    std::vector<float> power, slowPower, quietest[4], floorNow, tail, gains, smooth;
    std::array<Filter, 5> notch[2];
    Filter hp[2], box1[2], warm[2];
    Split sSplit[2];
    Delay dry[2];
    Envelope sEnv, allEnv;
    std::atomic<float> working { 0.0f };
    int frames = 0;
    size_t bucket = 0;
};
} // namespace msg::fx
