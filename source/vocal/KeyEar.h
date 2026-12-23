#pragma once
#include <array>
#include <atomic>
#include <cmath>

namespace msg::vocal
{
// Counts how long you sing each of the 12 notes. The sound thread writes, the screen reads.
class KeyEar
{
public:
    static constexpr double kFirst = 6.0, kEnough = 15.0;      // seconds of singing

    void start() { for (auto& t : time) t.store (0.0f); on.store (true); }
    void stop()  { on.store (false); }
    bool listening() const { return on.load (std::memory_order_relaxed); }

    // Called by the autotune each time it reads your pitch.
    void heard (bool voiced, float midi, double seconds)
    {
        if (! listening()) { last = -100.0f; return; }
        if (! voiced) { last = -100.0f; return; }
        // Slides between notes do not count.
        const bool steady = std::abs (midi - last) < 0.4f;
        last = midi;
        if (! steady) return;
        auto& t = time[(size_t) (((int) std::lround (midi) % 12 + 12) % 12)];
        t.store (t.load (std::memory_order_relaxed) + (float) seconds, std::memory_order_relaxed);
    }

    std::array<float, 12> notes() const { std::array<float, 12> n {}; for (size_t i = 0; i < 12; ++i) n[i] = time[i].load (std::memory_order_relaxed); return n; }
    double seconds() const { double s = 0.0; for (auto& t : time) s += t.load (std::memory_order_relaxed); return s; }

private:
    std::array<std::atomic<float>, 12> time {};
    std::atomic<bool> on { false };
    float last = -100.0f;
};
} // namespace msg::vocal
