#pragma once
#include "fx/More.h"

namespace msg::fx
{
// Reads an old sound at any speed without changing its note. You say how long ago to listen, and it moves there in small steps that fit together.
class Stretcher
{
public:
    void prepare (double rate) { half = (int) (rate * 0.022); reach = (int) (rate * 0.011); step = std::max (1, (int) (rate / 11025.0)); at = 0; first = true; }
    void restart() { first = true; }
    // ago: samples back in time. pitch: 1 keeps the note, 2 is an octave up.
    void read (const Delay& l, const Delay& r, double ago, float pitch, float& outL, float& outR)
    {
        const double least = 8.0 + std::max (0.0, (double) pitch - 1.0) * 2.0 * half;
        if (first) { first = false; tap[0] = tap[1] = std::max (least, ago); at = 0; }
        if (at == 0) { tap[0] = tap[1]; tap[1] = match (l, std::max (least, ago), tap[0], least); }
        const float s = 0.5f - 0.5f * std::cos (kPi * (float) at / (float) half); outL = l.read ((float) tap[0]) * (1.0f - s) + l.read ((float) tap[1]) * s; outR = r.read ((float) tap[0]) * (1.0f - s) + r.read ((float) tap[1]) * s;
        for (auto& t : tap) t = std::max (2.0, t + 1.0 - pitch);
        if (++at >= half) at = 0;
    }
private:
    double match (const Delay& d, double goal, double now, double least) const
    {
        if (std::abs (goal - now) < 0.5) return now;
        float best = -1.0e9f; double where = goal; const int room = d.size - 60 * step - 8; if (goal + reach > room || now > room) return std::min (goal, (double) d.size - 8.0);
        for (int c = -reach; c <= reach; c += step)
        {
            const double from = goal + c; if (from < least) continue; float dot = 0, power = 1.0e-6f; for (int i = 0; i < 48; ++i) { const float a = d.at ((int) now + i * step), b = d.at ((int) from + i * step); dot += a * b; power += b * b; }
            const float score = dot / std::sqrt (power) * (1.0f - 0.1f * (float) std::abs (c) / (float) reach); if (score > best) { best = score; where = from; }
        }
        return where;
    }
    double tap[2] { 100, 100 }; int half = 1000, reach = 500, step = 4, at = 0; bool first = true;
};
} // namespace msg::fx
