#pragma once
#include <juce_core/juce_core.h>
#include <array>
#include <atomic>
#include <cmath>
#include <memory>

// Strings: how one MSG plugin moves the knobs of another.
// A plugin that pulls a string does not send single values. It sends the recipe of its movement, and every plugin
// works out the value from the song position by itself. So a saved song moves exactly like the one you heard.
// The eight strings live in a small file that all MSG plugins on this computer can see at the same time.
namespace msg::fx::strings
{
constexpr int kStrings = 8, kLine = 64, kRing = 1024;
constexpr double kSlots = 32.0;                       // remembered values for each beat
enum Kind : juce::uint32 { none, drawing, steps, wander, jumps, fits, live };

struct Cord
{
    std::atomic<juce::uint32> owner { 0 }, beat { 0 }, who { 0 }, kind { 0 }, seed { 0 };
    std::atomic<float> length { 4.0f }, later { 0.0f }, smooth { 0.0f }, often { 1.0f }, loop { 0.0f }, pull { 1.0f }, now { 0.0f };
    std::array<std::atomic<float>, kLine> line {};
    std::array<std::atomic<juce::uint32>, kRing> tag {};
    std::array<std::atomic<float>, kRing> past {};
};
static_assert (std::atomic<float>::is_always_lock_free && std::atomic<juce::uint32>::is_always_lock_free);

inline const char* nameOf (int k) { static const char* n[] = { "Pink", "Yellow", "Teal", "Purple", "Orange", "Blue", "Green", "Red" }; return n[juce::jlimit (0, kStrings - 1, k)]; }
inline juce::uint32 colourOf (int k) { static const juce::uint32 c[] = { 0xffff3d9a, 0xffe8c400, 0xff17b8a2, 0xff8a4dff, 0xffff8a1f, 0xff2f7bff, 0xff4fb52f, 0xffd8203a }; return c[juce::jlimit (0, kStrings - 1, k)]; }
inline const char* pullerOf (juce::uint32 who) { static const char* n[] = { "", "Puppet Strings", "Copycat", "Chaos Goblin", "One Finger" }; return n[who < 5 ? who : 0]; }

//==============================================================================
// The shared file. If the computer does not allow it, the strings still work inside one plugin.
class Board
{
public:
    explicit Board (const juce::File& f)
    {
        constexpr auto size = (juce::int64) (sizeof (Cord) * kStrings);
        f.getParentDirectory().createDirectory();
        // Only ever makes the file longer, so it is safe when two plugins open it at the same moment.
        if (f.getSize() < size) { juce::FileOutputStream s (f); if (s.openedOk()) { s.writeRepeatedByte (0, (size_t) (size - f.getSize())); s.flush(); } }
        if (f.getSize() >= size) map = std::make_unique<juce::MemoryMappedFile> (f, juce::Range<juce::int64> (0, size), juce::MemoryMappedFile::readWrite);
        if (map != nullptr && map->getData() != nullptr && map->getSize() >= (size_t) size) cords = static_cast<Cord*> (map->getData());
        else { map.reset(); makeOwn(); }
    }
    Board() { makeOwn(); }
    Cord& operator[] (int k) { return cords[juce::jlimit (0, kStrings - 1, k)]; }
    bool shared() const { return map != nullptr; }
private:
    void makeOwn() { own = std::make_unique<std::array<Cord, kStrings>>(); cords = own->data(); }
    std::unique_ptr<juce::MemoryMappedFile> map;
    std::unique_ptr<std::array<Cord, kStrings>> own;
    Cord* cords = nullptr;
};
inline bool keepPrivate = false;       // the tests do not touch the shared file
inline Board& board()
{
    static Board b = [] { return keepPrivate ? Board() : Board (juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("AutismIdol").getChildFile ("strings 1.bin")); }();
    return b;
}
inline juce::uint32 clockNow() { return (juce::uint32) juce::Time::currentTimeMillis(); }
// A plugin says goodbye when it closes. After a crash the string counts as free again by itself.
inline bool pulled (const Cord& c, juce::uint32 time, juce::uint32 patience = 600000u) { return c.owner.load (std::memory_order_relaxed) != 0 && time - c.beat.load (std::memory_order_relaxed) < patience; }

//==============================================================================
inline float safe (float x, float lo, float hi, float otherwise) { return std::isfinite (x) ? juce::jlimit (lo, hi, x) : otherwise; }
inline float load (const std::atomic<float>& a, float lo, float hi, float otherwise) { return safe (a.load (std::memory_order_relaxed), lo, hi, otherwise); }
inline float dice (juce::uint32 seed, juce::int64 step, juce::uint32 lane = 0)
{
    auto x = (juce::uint32) step * 2654435761u + seed * 40503u + lane * 97u + 1u; x ^= x >> 15; x *= 2246822519u; x ^= x >> 13; x *= 3266489917u; x ^= x >> 16; return (float) (x >> 8) / 16777216.0f;
}
inline float soften (float x) { return x * x * (3.0f - 2.0f * x); }

// Where the string is at this moment in the song, from 0 to 1.
inline float valueAt (const Cord& c, double ppq, bool playing)
{
    const auto kind = c.kind.load (std::memory_order_relaxed); const float pull = load (c.pull, 0, 1, 0), smooth = load (c.smooth, 0, 1, 0); const double len = load (c.length, 0.03125f, 256, 4); float y = 0;
    if (! std::isfinite (ppq)) ppq = 0;
    if (kind == drawing)
    {
        double x = ppq / len - load (c.later, 0, 1, 0); x = (x - std::floor (x)) * kLine; auto at = [&] (double p) { p = std::fmod (p + 2.0 * kLine, (double) kLine); const int a = std::min (kLine - 1, (int) p); const float f = (float) (p - a); return load (c.line[(size_t) a], 0, 1, 0) * (1 - f) + load (c.line[(size_t) ((a + 1) % kLine)], 0, 1, 0) * f; };
        if (smooth < 0.01f) y = load (c.line[(size_t) std::min (kLine - 1, (int) x)], 0, 1, 0); else { float sum = 0, all = 0; for (int k = -4; k <= 4; ++k) { const float w = 5.0f - (float) std::abs (k); sum += w * at (x + k * smooth * 2.2); all += w; } y = sum / all; }
    }
    else if (kind == live)
    {
        y = load (c.now, 0, 1, 0);
        if (playing) { const auto s = (juce::int64) std::floor (ppq * kSlots); for (juce::int64 k = s; k > s - 9; --k) { const auto q = (size_t) ((juce::uint32) k % (juce::uint32) kRing); if (c.tag[q].load (std::memory_order_acquire) == (juce::uint32) k + 1u) { y = load (c.past[q], 0, 1, 0); break; } } }
    }
    else if (kind != none)
    {
        const auto seed = c.seed.load (std::memory_order_relaxed); const double pos = ppq / len; auto step = (juce::int64) std::floor (pos); const float f = (float) (pos - (double) step), often = load (c.often, 0, 1, 1); const auto round = (juce::int64) std::llround (load (c.loop, 0, 256, 0) / len);
        auto turn = [round] (juce::int64 k) { return round > 0 ? ((k % round) + round) % round : k; };
        // A step that does not happen keeps the last one.
        auto held = [&] (juce::int64 k) { for (int back = 0; back < 48; ++back) { const auto q = turn (k - back); if (dice (seed, q, 1) < 0.02f + 0.98f * often) { const float v = dice (seed, q); return kind == jumps ? (v < 0.5f ? 0.0f : 1.0f) : v; } } return dice (seed, 0, 5); };
        if (kind == fits)
        {
            // It rests, then has a fit of quick steps.
            const auto group = (juce::int64) std::floor (pos / 8.0); const auto gq = round >= 8 ? ((group % (round / 8)) + round / 8) % (round / 8) : group; const bool fit = dice (seed, gq, 2) < 0.1f + 0.9f * often; y = fit ? dice (seed, turn (step), 3) * (1.0f - smooth * f) : 0.0f;
        }
        else { const float s = kind == wander ? 1.0f : smooth, a = held (step - 1), b = held (step); y = s < 0.01f ? b : a + (b - a) * soften (std::min (1.0f, f / s)); }
    }
    return juce::jlimit (0.0f, 1.0f, y) * pull;
}

//==============================================================================
// Holds one string. Lives in the plugin that pulls.
class Grip
{
public:
    Grip() : me ((juce::uint32) juce::Random::getSystemRandom().nextInt (0x7ffffffe) + 1u) { board(); }
    ~Grip() { letGo(); }
    Cord mine;                                        // the recipe. Fill this in, then call pull().
    std::atomic<bool> taken { false };                // somebody else has this string
    void letGo() { if (held >= 0) { auto no = me; board()[held].owner.compare_exchange_strong (no, 0u); held = -1; } }
    void pull (int want, juce::uint32 who)            // -1 lets go
    {
        if (want != held) { letGo(); wait = 0; }
        if (want < 0) { taken = false; return; }
        if (wait-- > 0) return;
        wait = 12; auto& c = board()[want]; const auto time = clockNow(); auto old = c.owner.load();
        if (old != me) { if (pulled (c, time, 60000u) || ! c.owner.compare_exchange_strong (old, me)) { taken = true; return; } c.kind = none; for (auto& t : c.tag) t.store (0, std::memory_order_relaxed); }
        held = want; taken = false; c.beat.store (time, std::memory_order_relaxed); auto copy = [] (auto& to, const auto& from) { to.store (from.load (std::memory_order_relaxed), std::memory_order_relaxed); };
        copy (c.seed, mine.seed); copy (c.length, mine.length); copy (c.later, mine.later); copy (c.smooth, mine.smooth); copy (c.often, mine.often); copy (c.loop, mine.loop); copy (c.pull, mine.pull); for (size_t k = 0; k < kLine; ++k) copy (c.line[k], mine.line[k]); c.who = who; copy (c.kind, mine.kind);
    }
    // For movements that nobody can work out in advance, such as following your voice.
    void say (float v, double ppq, bool playing) { put (mine, v, ppq, playing); if (held >= 0) put (board()[held], v, ppq, playing); }
    void soon() { wait = 0; }
private:
    static void put (Cord& c, float v, double ppq, bool playing)
    {
        c.now.store (v, std::memory_order_relaxed); if (! playing) return; const auto s = (juce::int64) std::floor (ppq * kSlots); const auto q = (size_t) ((juce::uint32) s % (juce::uint32) kRing); c.past[q].store (v, std::memory_order_relaxed); c.tag[q].store ((juce::uint32) s + 1u, std::memory_order_release);
    }
    juce::uint32 me; int held = -1, wait = 0;
};
} // namespace msg::fx::strings
