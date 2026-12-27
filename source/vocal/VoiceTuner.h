#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace msg::vocal
{
// Moves a voice to a new note without ever playing it faster or slower. It cuts the voice into single waves and puts
// them closer together or further apart. A shifter that changes the playing speed sounds like a DJ scratching when the
// note jumps. This one can not, because the speed stays the same. Breath, "s" and "t" go through untouched.
class VoiceTuner
{
public:
    // What one moment of the voice should become. Periods are in samples.
    struct Plan { bool sung = false; double period = 200.0, newPeriod = 200.0; };

    // delay is how late the sound comes out, in samples, always.
    void prepare (double rate, int delay)
    {
        sr = rate; late = delay; int size = 1; while (size < (int) (sr * 0.35)) size <<= 1;
        mask = size - 1; line.assign ((size_t) size, 0.0f); now = 0; from = to = {}; to.at = 1.0;
    }

    // size: 1 = your own voice size, more = smaller and brighter. It is a steady setting, not something the notes move.
    void setSize (double ratio) noexcept { size = std::clamp (ratio, 0.35, 2.8); }
    // grit, 0 to 1: how long each wave is repeated, and how sharply one follows the other. High is robotic and electric.
    void setGrit (double g) noexcept { grit = std::clamp (g, 0.0, 1.0); }

    // ask (moment) gives the Plan for the sound that came in at that moment, counted in samples from the start.
    template <typename Ask> float process (float x, Ask&& ask)
    {
        line[(size_t) (now & mask)] = x;
        while ((double) now >= to.at) { from = to; next (ask); }
        const double span = to.at - from.at, t = std::clamp (((double) now - from.at) / span, 0.0, 1.0);
        const double edge = to.sung && from.sung ? 1.0 - 0.7 * grit : 1.0, u = std::clamp ((t - 0.5) / edge + 0.5, 0.0, 1.0);
        const float g = (float) (0.5 - 0.5 * std::cos (pi * u));
        const float y = g < 1.0f ? read (from) : 0.0f, z = g > 0.0f ? read (to) : 0.0f; ++now;
        return y + (z - y) * g;
    }

    void skip (float x) noexcept { line[(size_t) (now & mask)] = x; ++now; if ((double) now >= to.at) { from = {}; to = {}; from.at = (double) now - 1.0; to.at = (double) now; from.middle = from.at - late; to.middle = to.at - late; } }

private:
    // One wave: when it plays, which spot of the voice is in its middle, and how fast it is read (the voice size).
    struct Wave { double at = 0.0, middle = 0.0, speed = 1.0; bool sung = false; double period = 200.0; };

    float sample (int64_t i) const noexcept { return line[(size_t) (i & mask)]; }

    float read (const Wave& w) const noexcept
    {
        const double p = std::min (w.middle + ((double) now - w.at) * w.speed, (double) now); const auto i = (int64_t) std::floor (p); const float f = (float) (p - (double) i);
        if (f < 1.0e-4f || i + 2 > now) return sample (i);
        const float a = sample (i - 1), b = sample (i), c = sample (i + 1), d = sample (i + 2);     // smooth curve through four points
        return b + 0.5f * f * (c - a + f * (2.0f * a - 5.0f * b + 4.0f * c - d + f * (3.0f * (b - c) + d - a)));
    }

    template <typename Ask> void next (Ask&& ask)
    {
        // First guess when the next wave plays, then ask what that moment of the voice should become.
        const double hop = sr * 0.005; Plan p = ask (from.at + (from.sung ? from.period : hop) - late);
        to = {}; to.speed = size; to.sung = p.sung;
        if (! p.sung) { plain (hop); return; }
        double period = std::clamp (p.period, sr / 1100.0, sr / 60.0), step = std::clamp (p.newPeriod, sr / 2200.0, sr / 45.0);
        // Does the voice really repeat at this length, here? If it only repeats every second time, take two waves at once.
        // If it does not repeat at all, the ear is wrong or it is not a note, and the voice goes through as it is.
        const double around = from.at + step - late; double one = repeats (around, period);
        if (one < 0.9 && period * 2.0 <= sr / 60.0) { const double two = repeats (around, period * 2.0); if (two > one + 0.12) { one = two; period *= 2.0; step *= 2.0; } }
        if (one < (from.sung ? kKeep : kStart)) { plain (hop); return; }
        to.at = from.at + step; to.period = step; const double wish = to.at - late;
        if (from.sung)
        {
            // The same wave again (that is how a note goes up), the next one, or a jump over some (that is how it goes down).
            const double behind = wish - from.middle, keep = std::max (0.5 * period, grit * grit * 0.005 * sr);
            if (std::abs (behind) < keep) { to.middle = from.middle; return; }
            // With grit a wave is repeated for a while, half of it early and half of it late, so the timing stays right.
            const double lead = keep - 0.5 * period;
            to.middle = settle (from.middle + std::round ((behind + lead) / period) * period, 0.18 * period, period, true);
        }
        // In the middle of a note it goes on from where the plain voice is, so the two never cancel each other out.
        else if (repeats (from.at - late, period) > 0.5) to.middle = from.middle + (to.at - from.at);
        else to.middle = settle (wish, 0.5 * period, period, false);
    }

    // A piece of the plain voice. After a tuned wave it first goes on from the same spot, up to half a wave early or late,
    // because a jump there makes a hole in the sound. It goes back to the exact time as soon as the voice is not a tone.
    void plain (double hop)
    {
        to.sung = false; to.at = std::floor (from.at + hop); to.period = from.period; const double wish = to.at - late, on = from.middle + (to.at - from.at), off = on - wish;
        to.middle = size == 1.0 && std::abs (off) > 0.5 && std::abs (off) < 0.012 * sr && repeats (wish, from.period) > 0.5 ? on : wish;
    }

    // How alike the voice is just before and just after a spot, for waves of this length. 1 is a perfect repeat.
    double repeats (double about, double period) const
    {
        double best = 0.0; const auto c = (int64_t) std::llround (about);
        for (double p : { period * 0.985, period, period * 1.015 })
        {
            const int lag = (int) std::lround (p), half = std::max (lag / 2, (int) (sr * 0.003)), skip = std::max (1, half / 60); int64_t start = c - lag / 2; start = std::min (start, now - half - lag - 1);
            double ab = 0.0, a = 1.0e-9, b = 1.0e-9; for (int k = -half; k <= half; k += skip) { const double x = sample (start + k), y = sample (start + k + lag); ab += x * y; a += x * x; b += y * y; }
            best = std::max (best, ab / std::sqrt (a * b));
        }
        return best;
    }

    // Finds the best middle near a spot. The first wave of a word puts the pulse of the voice in its centre. Every wave
    // after that must look the same as the one before, down to a part of a sample, or a held note starts to growl.
    double settle (double about, double reach, double period, bool follow) const
    {
        const int half = std::max (8, (int) (period * 0.5)), jump = std::max (1, half / 40), width = std::max (2, (int) reach); const int64_t top = now - half - 2, start = (int64_t) std::llround (about);
        const auto before = (int64_t) std::floor (from.middle); const double part = from.middle - (double) before;
        auto look = [&] (int64_t c, int grid)
        {
            double all = 1.0e-9, mid = 0.0, same = 0.0, old = 1.0e-9;
            for (int k = -half; k <= half; k += grid)
            {
                const double v = sample (c + k); all += v * v;
                if (follow) { const double o = sample (before + k); same += v * o; old += o * o; } else mid += v * v * (1.0 - std::abs ((double) k) / half);
            }
            return follow ? same / std::sqrt (all * old) : mid / all;
        };
        double best = -1.0e9; int64_t where = start;
        for (int d = -width; d <= width; d += jump) { const int64_t c = start + d; if (c > top) break; const double score = look (c, jump) - 0.05 * std::abs ((double) d) / width; if (score > best) { best = score; where = c; } }
        if (! follow) return (double) where;
        // Closer: every sample around the best one, then the top of the curve through three of them.
        const int64_t rough = where; best = -1.0e9; for (int64_t c = rough - jump; c <= std::min (rough + jump, top); ++c) { const double score = look (c, 1); if (score > best) { best = score; where = c; } }
        const double a = look (where - 1, 1), c = look (where + 1, 1), bend = a - 2.0 * best + c, fine = bend < -1.0e-12 ? std::clamp (0.5 * (a - c) / bend, -0.5, 0.5) : 0.0;
        return (double) where + fine + part;
    }

    static constexpr double kStart = 0.6, kKeep = 0.5, pi = 3.14159265358979323846;
    std::vector<float> line; int64_t mask = 0, now = 0; double sr = 48000.0, late = 1200.0, size = 1.0, grit = 0.5; Wave from, to;
};
} // namespace msg::vocal
