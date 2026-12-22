#pragma once
#include <juce_audio_basics/juce_audio_basics.h>

// Plays a piece of a song at any speed and any pitch, separately.
// It copies short pieces of the sound and picks the spots where they join smoothly. Drum hits are always placed exactly.
namespace msg::lab
{
// The song as the sound thread sees it: up to four stems, stored small.
struct StemAudio
{
    int length = 0, count = 1;                               // count is 1 before the split, 4 after
    std::array<std::array<std::vector<juce::int16>, 2>, 4> data;
    std::vector<int> hits;

    void read (double at, const float* gains, float& l, float& r) const
    {
        const int i = (int) std::floor (at);
        l = r = 0.0f;
        if (i < 1 || i + 2 >= length) return;
        const float f = (float) (at - i);
        const float w0 = ((-0.5f * f + 1.0f) * f - 0.5f) * f, w1 = (1.5f * f - 2.5f) * f * f + 1.0f, w2 = ((-1.5f * f + 2.0f) * f + 0.5f) * f, w3 = (0.5f * f - 0.5f) * f * f;
        for (int s = 0; s < count; ++s)
        {
            const float g = gains[s] * (1.0f / 32767.0f);
            if (g < 1.0e-8f) continue;
            const auto* a = data[(size_t) s][0].data() + i; const auto* b = data[(size_t) s][1].data() + i;
            l += g * (w0 * a[-1] + w1 * a[0] + w2 * a[1] + w3 * a[2]);
            r += g * (w0 * b[-1] + w1 * b[0] + w2 * b[1] + w3 * b[2]);
        }
    }
    float mono (int i, const float* gains) const
    {
        if (i < 0 || i >= length) return 0.0f;
        float v = 0.0f;
        for (int s = 0; s < count; ++s) if (gains[s] > 0.0001f) v += gains[s] * ((float) data[(size_t) s][0][(size_t) i] + (float) data[(size_t) s][1][(size_t) i]);
        return v;
    }
};

class StretchReader
{
public:
    void start (double at, int direction)
    {
        want = a = b = at; dir = direction; fade = fadeLen = 0; sinceJump = 0; nextHit = -1;
    }
    double position() const { return want; }
    // Tells it where it should be now. A big change makes a clean cut.
    void moveTo (double at) { if (std::abs (at - want) > 600.0) { want = at; jump (at, 130); } else want = at; }

    // speed and pitch are in song samples for each sample out.
    void next (const StemAudio& s, const float* gains, double speed, double pitch, bool keepHits, float& l, float& r)
    {
        if (sinceJump >= kPiece)
        {
            if (std::abs (a - want) > 420.0) search (s, gains, pitch);
            sinceJump = 0;
        }
        if (keepHits && std::abs (speed - pitch) > 1.0e-9)
        {
            if (nextHit < 0 || nextHit >= (int) s.hits.size() || lastWant > want + 1.0) nextHit = (int) (std::lower_bound (s.hits.begin(), s.hits.end(), (int) want + 1) - s.hits.begin());
            // Land exactly on each drum hit.
            if (dir > 0 && nextHit < (int) s.hits.size() && want >= s.hits[(size_t) nextHit])
            {
                if (std::abs (a - want) > 20.0) jump (want, 90);
                ++nextHit;
            }
        }
        s.read (a, gains, l, r);
        if (fade > 0)
        {
            float x, y; s.read (b, gains, x, y);
            const float t = (float) fade / (float) fadeLen, w = 0.5f - 0.5f * std::cos (3.14159265f * t);
            l += (x - l) * w; r += (y - r) * w;
            b += pitch * dir; --fade;
        }
        lastWant = want;
        a += pitch * dir; want += speed * dir; ++sinceJump;
    }

private:
    static constexpr int kPiece = 1500, kReach = 560, kMatch = 480;

    void jump (double to, int length) { b = a; a = to; fade = fadeLen = length; sinceJump = 0; }

    void search (const StemAudio& s, const float* gains, double pitch)
    {
        // What would come next if we did nothing, and what is around the place we should be.
        std::array<float, kMatch / 4> now {};
        const int size = kMatch / 4;
        for (int i = 0; i < size; ++i) now[(size_t) i] = s.mono ((int) a + i * 4 * dir, gains);
        std::array<float, (2 * kReach + kMatch) + 8> near {};
        const int from = (int) want - kReach * dir;
        for (int i = 0; i < 2 * kReach + kMatch; ++i) near[(size_t) i] = s.mono (from + i * dir, gains);
        auto score = [&] (int o)
        {
            float dot = 0.0f, power = 1.0e3f;
            for (int i = 0; i < size; ++i) { const float y = near[(size_t) (o + i * 4)]; dot += now[(size_t) i] * y; power += y * y; }
            return dot / std::sqrt (power);
        };
        float best = -1.0e30f; int at = kReach;
        for (int o = 0; o <= 2 * kReach; o += 6) { const float v = score (o) * (1.0f - 0.12f * std::abs ((float) (o - kReach)) / (float) kReach); if (v > best) { best = v; at = o; } }
        const int middle = at;
        best = -1.0e30f;
        for (int o = std::max (0, middle - 6); o <= std::min (2 * kReach, middle + 6); ++o) { const float v = score (o); if (v > best) { best = v; at = o; } }
        jump (from + at * dir + (a - (int) a), (int) (420.0 / std::max (0.5, pitch)));
    }

    double want = 0.0, a = 0.0, b = 0.0, lastWant = 0.0;
    int dir = 1, fade = 0, fadeLen = 1, sinceJump = 0, nextHit = -1;
};
} // namespace msg::lab
