#pragma once
#include "fx/Spectrum.h"

namespace msg::fx
{
// Old machines: phones, radios, tapes, dial up and terrible MP3s.
class OldInternet : public Engine
{
public:
    enum { amount, machine, age, wobble, broken, noise, squash, width };

    static const Info& info()
    {
        static const Info i {
            "Old Internet", "Makes your sound come out of an old machine. For intros, breakdowns and that 2005 download feeling.",
            {
                { "amount", "Old", "How much of the old machine you hear.", 0, 100, 100, "%" },
                choice ("machine", "Machine", "Which old thing it plays through.",
                        { "Phone call", "AM radio", "Cassette", "VHS tape", "Dial up", "Bad MP3", "Toy speaker", "Vinyl" }, 5),
                { "age", "Damage", "How bad the machine is.", 0, 100, 50 },
                { "wobble", "Wobble", "The pitch drifts like a worn out tape.", 0, 100, 15 },
                { "broken", "Dropouts", "Short gaps, like a bad signal.", 0, 100, 0 },
                { "noise", "Noise", "Hiss, crackle or buzz, depending on the machine.", 0, 100, 20 },
                { "squash", "Squash", "Flattens loud and quiet together.", 0, 100, 35 },
                { "width", "Stereo", "Old machines are usually mono. 100 keeps your stereo.", 0, 100, 40 },
            },
            {
                { "2005 Download", "A very bad MP3 with watery cymbals.", {} },
                { "Phone Call Intro", "Thin and close, like a voicemail.", { { "machine", 0 }, { "wobble", 0 }, { "squash", 70 }, { "width", 0 } } },
                { "Lost Cassette", "Warm, wobbly and hissy.", { { "machine", 2 }, { "wobble", 45 }, { "noise", 40 }, { "age", 55 }, { "width", 70 } } },
                { "VHS Memory", "Soft top and a slow drift.", { { "machine", 3 }, { "wobble", 65 }, { "noise", 45 }, { "age", 60 } } },
                { "Dial Up", "Broken data and buzzing.", { { "machine", 4 }, { "broken", 45 }, { "noise", 35 }, { "age", 70 }, { "width", 0 } } },
                { "Radio in the Kitchen", "Small and crackly.", { { "machine", 1 }, { "noise", 50 }, { "wobble", 5 }, { "width", 0 }, { "squash", 60 } } },
                { "Toy Box", "A tiny plastic speaker.", { { "machine", 6 }, { "age", 75 }, { "noise", 5 }, { "width", 0 } } },
                { "Dusty Vinyl", "Crackle and slow turning.", { { "machine", 7 }, { "noise", 55 }, { "wobble", 30 }, { "age", 35 }, { "width", 80 } } },
            }, { "Controls" }, false, 2 };
        return i;
    }

    void prepare (double rate) override
    {
        box.prepare (rate, 4);
        held.assign ((size_t) box.size / 2 + 1, 1.0f);
        for (int c = 0; c < 2; ++c) { hp[c].reset(); hp2[c].reset(); lp[c].reset(); lp2[c].reset(); peak[c].reset(); tape[c].prepare ((int) (rate * 0.05)); }
        env.setup (rate, 2.0f, 120.0f); env.reset(); os.prepare();
        gate = 1.0f; presence = 0.0f; gap = 0; slow = fast = 0.0; rnd = {}; hiss.reset(); crackle = 0.0f; drift = 0.0f; frame = 0;
    }
    int latency() const override { return box.latency() + os.latency() + (int) (sr * 0.006); }

    void process (float* l, float* r, int n, const float* v, const Transport&) override
    {
        struct Machine { float low, high, peakHz, peakQ, peakDb, drive; };
        static const Machine machines[] = { { 380, 3300, 1500, 1.0f, 7, 3 }, { 220, 4300, 1000, 0.8f, 5, 2.5f }, { 45, 10500, 110, 0.8f, 3, 1.8f }, { 70, 7500, 300, 0.8f, 2, 1.6f },
                                            { 500, 2700, 1800, 3.0f, 10, 6 }, { 25, 15000, 3000, 0.7f, 0, 1.0f }, { 650, 5200, 2300, 2.0f, 9, 4 }, { 35, 13500, 250, 0.7f, 2, 1.4f } };
        const int k = (int) v[machine];
        const auto& m = machines[k];
        const float a = v[age] / 100.0f;

        box.process (l, r, n, [&] (auto& x, auto& y)
        {
            if (k != 5 && k != 4) return;
            // A bad MP3 throws away anything hidden behind something louder, and changes its mind every few moments.
            const int count = (int) x.size();
            const bool fresh = ++frame % 3 == 0;
            const float throwAway = k == 5 ? 0.06f + 0.5f * a : 0.15f + 0.4f * a;
            const int cut = (int) ((float) count * juce::jlimit (0.05f, 1.0f, (k == 5 ? lerp (16000.0f, 7000.0f, a) : 4000.0f) / (float) (sr * 0.5)));
            for (int from = 0; from < count; from += 0)
            {
                const int to = std::min (count, from + std::max (4, from / 6));
                float top = 0.0f;
                for (int b = from; b < to; ++b) top = std::max (top, std::norm (x[(size_t) b]) + std::norm (y[(size_t) b]));
                for (int b = from; b < to; ++b)
                {
                    const float p = std::norm (x[(size_t) b]) + std::norm (y[(size_t) b]);
                    if (fresh) held[(size_t) b] = p > top * throwAway * throwAway * (0.4f + 1.2f * rnd.next01()) && b < cut ? 1.0f : 0.0f;
                    x[(size_t) b] *= held[(size_t) b]; y[(size_t) b] *= held[(size_t) b];
                }
                from = to;
            }
        });

        for (int c = 0; c < 2; ++c)
        {
            hp[c].set (sr, m.low * (1.0f + 0.5f * a)); hp2[c].set (sr, m.low);
            lp[c].set (sr, m.high * (1.2f - 0.6f * a)); lp2[c].set (sr, m.high * (1.2f - 0.6f * a));
            peak[c].set (sr, m.peakHz, m.peakQ);
        }
        const float peakGain = dbToGain (m.peakDb * (0.4f + 0.8f * a)), base = 0.006f * (float) sr;
        const float depth = std::pow (v[wobble] / 100.0f, 1.5f) * 0.0025f * (float) sr;
        const float drive = 1.0f + (m.drive - 1.0f) * (0.3f + a), side = v[width] / 100.0f, sq = v[squash] / 100.0f, nz = v[noise] / 100.0f;
        for (int i = 0; i < n; ++i)
        {
            slow = wrap1 (slow + 0.55 / sr); fast = wrap1 (fast + 6.3 / sr);
            drift += (rnd.next() - drift) * 0.00004f;
            const float move = depth * (0.6f * std::sin (kTau * (float) slow) + 0.16f * std::sin (kTau * (float) fast) + juce::jlimit (-1.0f, 1.0f, drift * 40.0f) * 0.6f);
            if (gap > 0) --gap;
            else if (v[broken] > 0.5f && rnd.next01() < v[broken] / 100.0f * 7.0f / (float) sr) gap = (int) (sr * (0.015 + 0.09 * rnd.next01()));
            gate += ((gap > 0 ? 0.0f : 1.0f) - gate) * 0.02f;
            const float level = env.process (std::max (std::abs (l[i]), std::abs (r[i])));
            // The machine noise fades out about a second after the music stops.
            presence = level > 0.002f ? std::min (1.0f, presence + 0.0005f) : presence * (1.0f - 2.0f / (float) sr);
            const float g = lerp (1.0f, std::min (8.0f, 0.3f / std::max (level, 0.02f)), sq * 0.8f) * gate;
            const float mid = 0.5f * (l[i] + r[i]), s = 0.5f * (l[i] - r[i]) * side;
            float* io[2] = { l + i, r + i };
            for (int c = 0; c < 2; ++c)
            {
                tape[c].push ((mid + (c == 0 ? s : -s)) * g);
                float x = tape[c].read (base + move);
                if (k != 5 || a > 0.0f) x = peak[c].bell (lp2[c].lowpass (lp[c].lowpass (hp2[c].highpass (hp[c].highpass (x)))), peakGain);
                *io[c] = x;
            }
        }
        const float trim = 1.0f / std::pow (drive, 0.6f);
        os.process (l, r, n, [=] (float x, int) { return drive > 1.01f ? std::tanh (x * drive) * trim : x; });
        hiss.set (sr, k == 2 || k == 3 ? 5000.0f : 2500.0f, 0.6f);
        for (int i = 0; i < n; ++i)
        {
            float z = hiss.bandpass (rnd.next()) * 0.035f;
            if (k == 7 || k == 1)
            {
                if (rnd.next01() < 14.0f / (float) sr) crackle = rnd.next() * 0.35f;
                crackle *= -0.55f;
                z = z * 0.25f + crackle;
            }
            if (k == 4) { modem = wrap1 (modem + (rnd.next01() < 0.004f ? 0.37 : 0.0) + (std::fmod (slow * 40.0, 1.0) < 0.5 ? 1200.0 : 2200.0) / sr); z = std::sin (kTau * (float) modem) * 0.05f; }
            z *= nz * gate * presence;
            l[i] += z; r[i] += z;
        }
    }

private:
    SpectrumBox box;
    Oversampled os;
    std::vector<float> held;
    Filter hp[2], hp2[2], lp[2], lp2[2], peak[2], hiss;
    Delay tape[2];
    Envelope env;
    Noise rnd;
    float gate = 1.0f, presence = 0.0f, crackle = 0.0f, drift = 0.0f;
    double slow = 0.0, fast = 0.0, modem = 0.0;
    int gap = 0, frame = 0;
};
} // namespace msg::fx
