#pragma once
#include <atomic>
#include <array>
#include <cmath>

// Link: lets every Master Enhancer in your project talk to each other.
//
// Each copy of the plugin takes a slot on a shared board. It writes down what it is on
// (vocals, drums, full mix...), its genre, its loudness and how loud its input is right now.
// Other copies read the board:
//   - stems copy the genre from the copy on the master track,
//   - Make room on the music listens to the vocals, and the 808 listens to the drums,
//     without any sidechain routing in the DAW,
//   - the master track copy can balance the stems against each other.
//
// This only works for copies running in the same program (the DAW), in the same plugin format.
// Everything is lock free: the audio threads never wait for each other.
namespace msg::link
{
inline constexpr int kSlots = 32;
inline constexpr int kGroups = 4;           // Group 1 to 4. 0 means not linked.
inline constexpr int kRing = 8192;          // about 0.17 seconds of input level history at 48 kHz

struct Slot
{
    std::atomic<int> used { 0 };
    std::atomic<int> group { 0 }, track { 0 }, genre { 0 };
    std::atomic<float> shortTerm { -70.0f }, integrated { -70.0f }, trimDb { 0.0f };

    // A change of input trim asked for by the master copy ("Balance my stems").
    std::atomic<float> trimRequest { 0.0f };
    std::atomic<int> trimPending { 0 };

    // Input level right now, and a history of it lined up with the song position.
    std::atomic<float> levelNow { 0.0f }, lowNow { 0.0f };
    std::atomic<long long> writtenUpTo { -1 };   // song position (in samples) written so far, or -1
    std::array<std::atomic<float>, kRing> level {}, low {};
};

inline std::array<Slot, kSlots>& board()
{
    static std::array<Slot, kSlots> slots;
    return slots;
}

// Takes a free slot. Returns -1 if all 32 are taken.
inline int acquire()
{
    auto& b = board();
    for (int i = 0; i < kSlots; ++i)
    {
        int expected = 0;
        if (b[(size_t) i].used.compare_exchange_strong (expected, 1))
        {
            auto& s = b[(size_t) i];
            s.group.store (0); s.track.store (0); s.genre.store (0);
            s.shortTerm.store (-70.0f); s.integrated.store (-70.0f); s.trimDb.store (0.0f);
            s.trimPending.store (0); s.trimRequest.store (0.0f);
            s.levelNow.store (0.0f); s.lowNow.store (0.0f);
            s.writtenUpTo.store (-1);
            return i;
        }
    }
    return -1;
}

inline void release (int slot)
{
    if (slot < 0 || slot >= kSlots) return;
    auto& s = board()[(size_t) slot];
    s.group.store (0);
    s.writtenUpTo.store (-1);
    s.used.store (0);
}

// Reads the input level of every linked copy on a given kind of track, at a song position.
// Uses the history when that copy has already played this moment, otherwise its latest level.
// Returns -1 when no copy of that kind is linked.
inline float levelOf (int group, int trackType, int self, long long position, bool lowOnly)
{
    if (group <= 0) return -1.0f;
    auto& b = board();
    float best = -1.0f;
    for (int i = 0; i < kSlots; ++i)
    {
        if (i == self) continue;
        auto& s = b[(size_t) i];
        if (s.used.load (std::memory_order_relaxed) == 0 || s.group.load (std::memory_order_relaxed) != group
            || s.track.load (std::memory_order_relaxed) != trackType)
            continue;
        float v;
        const long long written = s.writtenUpTo.load (std::memory_order_acquire);
        if (position >= 0 && written > position && position >= written - kRing + 512)
            v = (lowOnly ? s.low : s.level)[(size_t) (position & (kRing - 1))].load (std::memory_order_relaxed);
        else
            v = (lowOnly ? s.lowNow : s.levelNow).load (std::memory_order_relaxed);
        best = std::max (best, v);
    }
    return best;
}

// Which kind of track Make room listens to, for each track type (-1 = nothing).
// Music and Adlibs make room for the Vocals. The 808 makes room for the Drums (their low end).
inline int roomSourceFor (int trackType)
{
    switch (trackType)
    {
        case 4: case 5: return 1; // Music, Adlibs -> Vocals
        case 3:         return 2; // 808 / Bass -> Drums
        default:        return -1;
    }
}
inline bool roomSourceIsLow (int trackType) { return trackType == 3; }

// The first master copy (Full mix) in a group, or -1.
inline int findMaster (int group, int self = -1)
{
    if (group <= 0) return -1;
    auto& b = board();
    for (int i = 0; i < kSlots; ++i)
        if (i != self && b[(size_t) i].used.load() != 0 && b[(size_t) i].group.load() == group && b[(size_t) i].track.load() == 0)
            return i;
    return -1;
}

// How loud each stem should be compared with the vocals, in LU, for "Balance my stems".
inline float balanceOffset (int trackType)
{
    switch (trackType)
    {
        case 1: return 0.0f;   // Vocals
        case 2: return -3.0f;  // Drums
        case 3: return -3.0f;  // 808 / Bass
        case 4: return -5.0f;  // Music
        case 5: return -7.0f;  // Adlibs
        default: return 0.0f;
    }
}
} // namespace msg::link
