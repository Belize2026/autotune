#pragma once
#include "fx/Parts.h"
#include "msg/Theme.h"

namespace msg::fx
{
// Repairs a damaged recording: clicks, mouth noises, pops, and parts that were recorded too loud.
class ClickFixer : public Engine
{
public:
    enum { clicks, clipping, pops, soft, listen };

    static const Info& info()
    {
        static const Info i {
            "Click Fixer", "Rescues a damaged recording. It removes clicks, mouth sounds and P pops, and rebuilds parts that were recorded too loud.",
            {
                { "clicks", "Fix clicks", "How hard it looks for clicks and mouth sounds. Too high can dull drums.", 0, 100, 60, "%" },
                { "clipping", "Too loud", "Redraws the tops of waves that hit the ceiling while recording.", 0, 100, 0 },
                { "pops", "P pops", "Takes the thump out of P and B sounds.", 0, 100, 40 },
                { "soft", "Soften", "Smooths the fizz that distortion leaves behind.", 0, 100, 0 },
                onOff ("listen", "Hear the repairs", "Plays only what it takes away, so you can check. Turn it off after."),
            },
            {
                { "Mouth Noises", "For close, quiet singing.", {} },
                { "Recorded Too Loud", "Rebuilds a clipped take.", { { "clicks", 20 }, { "clipping", 85 }, { "soft", 45 }, { "pops", 20 } } },
                { "Old Record", "Crackle and dust.", { { "clicks", 85 }, { "pops", 20 } } },
                { "No Pop Shield", "Strong help for P and B.", { { "clicks", 40 }, { "pops", 90 } } },
                { "Rescue Everything", "When it is really bad.", { { "clicks", 80 }, { "clipping", 100 }, { "pops", 75 }, { "soft", 65 } } },
            }, { "Controls" }, false, 0 };
        return i;
    }

    void prepare (double rate) override
    {
        size = juce::nextPowerOfTwo ((int) (rate * 0.06)); side = (int) (rate * 0.015); block = std::max (4, (int) (rate * 0.0005)); wait = side + (int) (rate * 0.006); longest = (int) (rate * 0.0035); context.assign (700 + kLongest + 400, 0.0); answer.assign ((size_t) kLongest, 0.0); band.assign ((size_t) kLongest, {});
        for (auto& c : ch) { c.x.assign ((size_t) size, 0.0f); c.bad.assign ((size_t) size, 0); c.bends.assign ((size_t) size, 0.0f); c.peaks.fill (0.0f); c.usual = 0.0f; c.runStart = -1; c.top = 0.0f; c.hp.reset(); c.hp2.reset(); c.lp.reset(); c.under.reset(); c.fast.setup (rate, 2.0f, 40.0f); c.slow.setup (rate, 30.0f, 300.0f); c.fast.reset(); c.slow.reset(); c.cut = 25.0f; c.blend = 0.0f; }
        for (auto& u : untouched) u.prepare (wait + 8);
        now = 0; fixes = 0;
    }
    int latency() const override { return wait; }

    void process (float* l, float* r, int n, const float* v, const Transport&) override
    {
        const float a = v[clicks] / 100.0f, clip = v[clipping] / 100.0f, need = 9.0f * std::pow (0.16f, a);
        const int grow = std::max (1, (int) (sr * 0.00006));
        float* io[2] = { l, r };
        for (int i = 0; i < n; ++i, ++now)
        {
            for (int c = 0; c < 2; ++c)
            {
                auto& s = ch[c]; const auto m = (juce::int64) size - 1;
                auto at = [&] (juce::int64 k) -> float& { return s.x[(size_t) (k & m)]; };
                auto bad = [&] (juce::int64 k) -> char& { return s.bad[(size_t) (k & m)]; };
                const float x = io[c][i];
                at (now) = x; bad (now) = 0;
                // A click bends the wave far more sharply than anything a moment before or after it.
                // A voice has sharp bends too, but they come back many times a second, so they are left alone.
                const float bend = std::abs (at (now) - 2.0f * at (now - 1) + at (now - 2));
                s.bends[(size_t) (now & m)] = bend;
                auto& pk = s.peaks[(size_t) ((now / block) & (kPeaks - 1))];
                pk = now % block == 0 ? bend : std::max (pk, bend);
                const auto q = now - side;
                const float there = s.bends[(size_t) (q & m)];
                if (a > 0.005f && there > s.usual * need + 0.003f && there >= s.peaks[(size_t) ((q / block) & (kPeaks - 1))])
                {
                    const float usual = around (s, q / block);
                    s.usual = std::max (s.usual, usual);
                    if (there > usual * need + 0.003f) for (int k = -grow - 2; k <= grow + 1; ++k) bad (q + k) = std::max (bad (q + k), (char) 1);
                }
                s.usual *= 0.9995f;
                // Flat tops: several samples in a row stuck at the loudest level.
                s.top = std::max (s.top * 0.999998f, std::abs (x));
                if (clip > 0.005f && std::abs (x) > 0.05f && std::abs (x) > s.top * (1.0f - 0.06f * clip) && std::abs (x - at (now - 1)) < 0.02f * s.top) { bad (now) = 2; bad (now - 1) = 2; }
                // Mend a damaged stretch once good sound follows it.
                const auto p = q - grow - 3;
                if (bad (p) != 0 && s.runStart < 0) s.runStart = p;
                if (s.runStart >= 0 && bad (p) == 0 && bad (p + 1) == 0)
                {
                    const auto from = s.runStart, to = p; s.runStart = -1;
                    if (to - from <= longest) mend (s, from, to, bad (from) == 2 || bad (to - 1) == 2);
                }
                else if (s.runStart >= 0 && p - s.runStart > longest) s.runStart = -1;

                float y = at (now - wait);
                const float was = before (c, x);
                // P pops: a sudden thump of very low sound. Lift the low cut only for that moment.
                const float f = s.fast.process (std::abs (s.under.lowpass (y))), sl = s.slow.process (f);
                const float pop = v[pops] / 100.0f * clamp01 ((f - sl * 1.4f - 0.01f) * 25.0f);
                s.cut += (25.0f + 190.0f * pop - s.cut) * (25.0f + 190.0f * pop > s.cut ? 0.01f : 0.0006f);
                if ((now & 7) == 0) { s.hp.set (sr, s.cut); s.hp2.set (sr, s.cut); s.under.set (sr, 110.0f); s.lp.set (sr, 19000.0f * std::pow (0.3f, v[soft] / 100.0f)); }
                const float cutAway = s.hp2.highpass (s.hp.highpass (y));
                s.blend += ((s.cut > 30.0f ? 1.0f : 0.0f) - s.blend) * 0.01f;
                y = lerp (y, cutAway, s.blend);
                const float smooth = s.lp.lowpass (y);
                if (v[soft] > 0.1f) y = smooth;
                io[c][i] = v[listen] > 0.5f ? was - y : y;
            }
        }
        if (clip > 0.005f) { const float g = dbToGain (-3.0f * clip); for (int i = 0; i < n; ++i) { l[i] *= g; r[i] *= g; } }     // room for the rebuilt tops
    }

    bool draw (juce::Graphics& g, juce::Rectangle<float> r) override
    {
        g.setColour (colours::ink); g.setFont (font (14.0f, true)); g.drawText ("Repairs so far", r.removeFromTop (20.0f), juce::Justification::left);
        g.setFont (font (44.0f, true)); g.drawText (juce::String (fixes.load()), r, juce::Justification::centred);
        return true;
    }

private:
    static constexpr int kPeaks = 128, kOrder = 24, kLongest = 700;
    struct Channel { std::vector<float> x; std::vector<char> bad; std::vector<float> bends; std::array<float, 128> peaks {}; float usual = 0, top = 0, cut = 25, blend = 0; juce::int64 runStart = -1; Filter hp, hp2, lp, under; Envelope fast, slow; };

    float before (int c, float x) { auto& d = untouched[c]; d.push (x); return d.at (wait); }

    // The second sharpest bend near a spot, not counting the spot itself.
    float around (const Channel& s, juce::int64 b) const
    {
        const int reach = side / block - 1; float best = 0.0f, second = 0.0f;
        for (int k = -reach; k <= reach; ++k)
        {
            if (std::abs (k) < 3) continue;
            const float x = s.peaks[(size_t) ((b + k) & (kPeaks - 1))];
            if (x < s.peaks[(size_t) ((b + k - 1) & (kPeaks - 1))] || x <= s.peaks[(size_t) ((b + k + 1) & (kPeaks - 1))]) continue;     // only the tops
            if (x > best) { second = best; best = x; } else second = std::max (second, x);
        }
        return second;
    }

    // Fills a gap by predicting it from the sound before and after, then blending the two guesses.
    void mend (Channel& s, juce::int64 from, juce::int64 to, bool tops)
    {
        const auto m = (juce::int64) size - 1; const int len = (int) (to - from);
        auto at = [&] (juce::int64 k) -> float& { return s.x[(size_t) (k & m)]; };
        if (len < 1 || len > kLongest) return;
        // Learn how this sound moves from the good parts around the gap, then find the filling that fits that best.
        const int before_ = 700, after_ = std::min (400, (int) (now - to));
        double r[kOrder + 1] {}, c[kOrder + 1] {}, f[kOrder + 1] {};
        const int all = before_ + len + after_;
        auto good = [&] (int i) { return i >= before_ && i < before_ + len ? 0.0 : (double) at (from - before_ + i) * (0.5 - 0.5 * std::cos (6.283185307 * (i + 0.5) / all)); };
        for (int i = 0; i < all; ++i) context[(size_t) i] = good (i);
        for (int k = 0; k <= kOrder; ++k) for (int i = k; i < all; ++i) r[k] += context[(size_t) i] * context[(size_t) (i - k)];
        double err = r[0] * 1.00001 + 1.0e-12; c[0] = 1.0;
        for (int k = 1; k <= kOrder; ++k)
        {
            double q = 0.0; for (int j = 0; j < k; ++j) q += c[j] * r[k - j];
            q = -q / err; std::copy (c, c + kOrder + 1, f);
            for (int j = 1; j <= k; ++j) c[j] = f[j] + q * f[k - j];
            err *= std::max (1.0e-9, 1.0 - q * q);
        }
        double w[kOrder + 1] {};
        for (int k = 0; k <= kOrder; ++k) for (int j = 0; j + k <= kOrder; ++j) w[k] += c[j] * c[j + k];
        // A small set of equations with only a narrow band of numbers, solved in place.
        for (int i = 0; i < len; ++i)
        {
            double d = 0.0;
            for (int k = 1; k <= kOrder; ++k) { if (i - k < 0) d -= w[k] * at (from + i - k); if (i + k >= len) d -= w[k] * at (from + i + k); }
            auto& row = band[(size_t) i];
            for (int k = std::min (i, (int) kOrder); k >= 0; --k)
            {
                double z = w[k] + (k == 0 ? 1.0e-9 : 0.0); const int j = i - k; auto& other = band[(size_t) j];
                for (int m2 = k + 1; m2 <= kOrder && i - m2 >= 0; ++m2) z -= row[(size_t) m2] * other[(size_t) (m2 - k)];
                row[(size_t) k] = k == 0 ? std::sqrt (std::max (1.0e-12, z)) : z / other[0];
            }
            for (int k = 1; k <= kOrder && i - k >= 0; ++k) d -= row[(size_t) k] * answer[(size_t) (i - k)];
            answer[(size_t) i] = d / row[0];
        }
        for (int i = len - 1; i >= 0; --i)
        {
            double d = answer[(size_t) i];
            for (int k = 1; k <= kOrder && i + k < len; ++k) d -= band[(size_t) (i + k)][(size_t) k] * answer[(size_t) (i + k)];
            answer[(size_t) i] = d / band[(size_t) i][0];
        }
        const float p1 = at (from - 1), p2 = at (to), sign = p1 + p2 >= 0.0f ? 1.0f : -1.0f, limit = std::max (std::abs (p1), std::abs (p2)) + 0.7f * s.top;
        for (int k = 0; k < len; ++k)
        {
            float y = (float) answer[(size_t) k];
            if (tops) y = sign * std::max (std::abs (at (from + k)), y * sign);          // a rebuilt top is never lower than the flat one
            at (from + k) = juce::jlimit (-limit, limit, y);
        }
        fixes.fetch_add (1, std::memory_order_relaxed);
    }

    Channel ch[2]; Delay untouched[2];
    std::vector<double> context, answer; std::vector<std::array<double, kOrder + 1>> band;
    int size = 2048, wait = 512, longest = 150, side = 720, block = 24;
    juce::int64 now = 0;
    std::atomic<int> fixes { 0 };
};
} // namespace msg::fx
