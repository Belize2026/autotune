#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace msg::vocal
{
// Hears which note you sing. At every moment a voice fits several notes (the real one, one an octave up, one a fifth
// away). A simple ear picks the best one each time and so keeps slipping, which makes an autotune sound choppy. This
// one keeps all of them and follows the line that makes sense over time, as a person listening would.
class VoiceEar
{
public:
    struct Heard { bool voiced = false; float hz = 0.0f, clear = 0.0f; double ago = 0.0; };     // ago: how many samples back this was

    void prepare (double rate, int hopSamples)
    {
        sr = rate; hop = hopSamples; thin = std::max (1, (int) std::lround (sr / 12000.0)); const double slow = sr / thin;
        window = (int) std::lround (slow * kWindow); minLag = std::max (3, (int) std::floor (slow / 1000.0)); maxLag = (int) std::ceil (slow / 70.0);
        fine = (int) std::lround (sr * kWindow); longLine = 1; while (longLine < fine + (int) (sr / 60.0) + 64) longLine <<= 1; line.assign ((size_t) longLine, 0.0f);
        slowLine = 1; while (slowLine < window + maxLag + 8) slowLine <<= 1; low.assign ((size_t) slowLine, 0.0f); flat.assign ((size_t) (window + maxLag + 2), 0.0f); like.assign ((size_t) maxLag + 2, 0.0f);
        // A smooth filter before thinning out, so nothing folds back.
        const double c = 1.0 - std::exp (-2.0 * 3.14159265358979 * 2200.0 / sr); smooth = (float) c; f1 = f2 = f3 = 0.0f;
        at = slowAt = filled = step = 0; steps = {}; newest = 0; count = 0;
    }

    void push (float x) noexcept
    {
        line[(size_t) (at & (longLine - 1))] = x; ++at; f1 += smooth * (x - f1); f2 += smooth * (f1 - f2); f3 += smooth * (f2 - f3);
        if (++step >= thin) { step = 0; low[(size_t) (slowAt & (slowLine - 1))] = f3; ++slowAt; } filled = std::min (filled + 1, longLine);
    }

    // Call once every hop. The answer is about a moment a little while ago, because it waits to see how the line goes on.
    Heard listen()
    {
        newest = (newest + 1) % kSteps; count = std::min (count + 1, kSteps); auto& s = steps[(size_t) newest]; s = {};
        if (filled >= longLine - 1) candidates (s);
        const auto& p = steps[(size_t) ((newest - 1 + kSteps) % kSteps)];
        // The cheapest way to arrive at each note. Number 0 is "no note".
        double least = 1.0e9;
        for (int k = 0; k < s.n; ++k)
        {
            auto& c = s.c[(size_t) k]; double best = 1.0e9; int from = 0;
            for (int j = 0; j < p.n; ++j)
            {
                const auto& o = p.c[(size_t) j]; double move = 0.0;
                if ((k == 0) != (j == 0)) move = kStart; else if (k > 0) { const double d = std::abs (12.0 * std::log2 (o.lag / c.lag)); move = std::min (kSlide * d, kLeap); }
                if (o.total + move < best) { best = o.total + move; from = j; }
            }
            c.total = (p.n > 0 ? best : 0.0) + c.cost; c.from = from; least = std::min (least, c.total);
        }
        int at0 = 0; for (int k = 0; k < s.n; ++k) { s.c[(size_t) k].total -= least; if (s.c[(size_t) k].total < s.c[(size_t) at0].total) at0 = k; }
        // Walk back along the best line.
        int k = at0, i = newest; const int back = std::min (kWait, count - 1); for (int b = 0; b < back; ++b) { k = steps[(size_t) i].c[(size_t) k].from; i = (i - 1 + kSteps) % kSteps; }
        const auto& c = steps[(size_t) i].c[(size_t) k]; Heard h; h.voiced = k > 0; h.clear = (float) c.like;
        if (k > 0) h.hz = (float) (sr / c.lag);
        h.ago = back * hop + 0.5 * (fine + (k > 0 ? c.lag : 0.0)); return h;
    }

private:
    struct Note { double lag = 1.0, like = 0.0, cost = 0.0, total = 0.0; int from = 0; };
    static constexpr int kNotes = 9, kSteps = 32;
    struct Step { std::array<Note, kNotes> c {}; int n = 1; };

    // How alike the newest piece of the voice is to the piece "lag" samples before it, 0 to 1.
    double same (double lag) const
    {
        const auto whole = (int) std::floor (lag); const float f = (float) (lag - whole); double ab = 0.0, a = 1.0e-9, b = 1.0e-9; const auto m = longLine - 1;
        for (int i = 1; i <= fine; i += 2) { const float x = line[(size_t) ((at - i) & m)], y = line[(size_t) ((at - i - whole) & m)] * (1.0f - f) + line[(size_t) ((at - i - whole - 1) & m)] * f; ab += x * y; a += x * x; b += y * y; }
        return ab / std::sqrt (a * b);
    }

    void candidates (Step& s)
    {
        const int all = window + maxLag + 1; double mean = 0.0; for (int i = 0; i < all; ++i) { flat[(size_t) i] = low[(size_t) ((slowAt - 1 - i) & (slowLine - 1))]; mean += flat[(size_t) i]; }
        mean /= all; double e0 = 0.0; for (auto& v : flat) v -= (float) mean; for (int i = 0; i < window; ++i) e0 += flat[(size_t) i] * flat[(size_t) i];
        const double floor = window * 1.0e-6; double e = 0.0; for (int i = 0; i < window; ++i) e += flat[(size_t) (i + minLag - 1)] * flat[(size_t) (i + minLag - 1)];
        for (int lag = minLag - 1; lag <= maxLag; ++lag)
        {
            double r = 0.0; for (int i = 0; i < window; ++i) r += flat[(size_t) i] * flat[(size_t) (i + lag)];
            like[(size_t) lag] = (float) (r / std::sqrt ((e0 + floor) * (e + floor)));
            e += flat[(size_t) (lag + window)] * flat[(size_t) (lag + window)] - flat[(size_t) lag] * flat[(size_t) lag];
        }
        double top = 0.0;
        for (int lag = minLag; lag < maxLag; ++lag)
        {
            const double a = like[(size_t) lag - 1], b = like[(size_t) lag], c = like[(size_t) lag + 1]; if (b < 0.3 || b < a || b <= c) continue;
            const double bend = a - 2.0 * b + c, off = bend < -1.0e-9 ? std::clamp (0.5 * (a - c) / bend, -0.5, 0.5) : 0.0, high = b - 0.25 * (a - c) * off;
            Note n; n.lag = lag + off; n.like = std::min (1.0, high); n.cost = 1.0 - n.like * (1.0 - kShort * n.lag / maxLag); top = std::max (top, n.like);
            if (s.n < kNotes) s.c[(size_t) s.n++] = n;
            else { int worst = 1; for (int k = 2; k < kNotes; ++k) if (s.c[(size_t) k].cost > s.c[(size_t) worst].cost) worst = k; if (n.cost < s.c[(size_t) worst].cost) s.c[(size_t) worst] = n; }
        }
        s.c[0].cost = kQuiet + top * (1.0 - kQuiet); s.c[0].like = top;
        // Exact length of each wave, from the full sound.
        for (int k = 1; k < s.n; ++k)
        {
            auto& n = s.c[(size_t) k]; if (n.like < top - 0.35) { n.lag *= thin; continue; } double lag = n.lag * thin, width = 0.5 * thin;
            for (int pass = 0; pass < 2; ++pass, width *= 0.35) { const double a = same (lag - width), b = same (lag), c = same (lag + width), bend = a - 2.0 * b + c; lag += bend < -1.0e-9 ? std::clamp (0.5 * (a - c) / bend, -1.0, 1.0) * width : 0.0; }
            n.lag = lag;
        }
    }

public:
    static inline double kWindow = 0.020, kShort = 0.20, kLeap = 1.5, kSlide = 0.15, kStart = 0.6, kQuiet = 0.35; static inline int kWait = 2;
private:
    double sr = 48000.0; int hop = 144, thin = 4, window = 0, minLag = 0, maxLag = 0, fine = 0, longLine = 1, slowLine = 1, filled = 0, step = 0; int64_t at = 0, slowAt = 0;
    float smooth = 0.3f, f1 = 0.0f, f2 = 0.0f, f3 = 0.0f; std::vector<float> line, low, flat, like; std::array<Step, kSteps> steps {}; int newest = 0, count = 0;
};
} // namespace msg::vocal
