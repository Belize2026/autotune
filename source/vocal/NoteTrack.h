#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include "dsp/Quantizer.h"

namespace msg::vocal
{
// Remembers which pitch you sang and which note was picked, and when. The voice is played a little later than it is
// heard, so by the time a moment is played its pitch and its note are already known exactly. That is what makes the
// jump from one note to the next instant and clean.
class NoteTrack
{
public:
    void prepare (double rate) { perMs = rate * 0.001; frames.fill ({}); newest = 0; count = 0; note = pending = -1; lastPitch = 60.0f; quiet = 1000; pendingFrames = 0; lastChange = -1.0e9; holding = 0; }

    // One reading. "at" is the moment it is about, in samples. "boost" is Melody boost, 0 to 1.
    void heard (double at, bool voiced, float midi, float transpose, const hardtune::Quantizer& q, bool newScale, float boost)
    {
        if (count > 0) at = std::max (at, back (0).at + 1.0);
        newest = (newest + 1) % kSize; count = std::min (count + 1, kSize);
        if (! voiced) { ++quiet; pending = -1; pendingFrames = 0; frames[(size_t) newest] = { at, lastPitch, note, false }; return; }

        const bool starts = quiet >= 3; quiet = 0; lastPitch = midi;
        frames[(size_t) newest] = { at, midi, note, true };
        // The very start of a word already gets the right pitch.
        if (starts) for (int k = 1; k < std::min (count, 6) && ! back (k).voiced; ++k) back (k).midi = midi;

        const float m = midi + transpose; int want = q.snapMidi (m);
        // Stick with the note until the voice is clearly nearer another one. Without this, a pitch right between two notes wobbles.
        if (note >= 0 && want != note && q.isAllowed (note) && std::abs (m - (float) note) < std::abs (m - (float) want) + 0.3f) want = note;
        if (note < 0) { choose (want, at); return; }
        if (want == note) { pending = -1; pendingFrames = 0; holding = 0; return; }

        // Melody boost: while the voice is still sliding, stay on the note, then go straight to where it lands.
        if (boost > 0.001f && ! newScale && ! starts)
        {
            float slope = 0.0f; if (count > 3 && back (2).voiced) slope = std::abs (midi - back (2).midi) / (float) std::max (1.0, (at - back (2).at) / perMs);
            const bool sliding = slope > 0.018f / boost && holding < (int) (45.0f * boost);
            const bool tooSoon = at - lastChange < 80.0 * boost * perMs && std::abs (want - note) <= 2;
            if (sliding || tooSoon) { ++holding; pending = -1; pendingFrames = 0; return; }
        }
        // Two readings in a row confirm a change. It counts from the first one, which has not been played yet.
        if (want == pending) ++pendingFrames; else { pending = want; pendingFrames = 1; }
        if (pendingFrames >= 2) choose (want, back (1).at);
    }

    struct Moment { float midi = 60.0f; int note = -1; bool voiced = false; };

    float pitchAt (double t) const
    {
        for (int k = 0; k < count; ++k)
        {
            const auto& a = back (k); if (a.at > t) continue;
            if (k == 0) return a.midi;
            const auto& b = back (k - 1); const float f = (float) ((t - a.at) / (b.at - a.at)); const float gap = b.midi - a.midi;
            return std::abs (gap) > 2.5f ? (f < 0.5f ? a.midi : b.midi) : a.midi + gap * f;
        }
        return count > 0 ? back (count - 1).midi : lastPitch;
    }

    Moment at (double t) const
    {
        for (int k = 0; k < count; ++k)
        {
            const auto& a = back (k); if (a.at > t) continue;
            const auto& near = k > 0 && back (k - 1).at - t < t - a.at ? back (k - 1) : a; return { pitchAt (t), near.note, near.voiced };
        }
        return {};
    }

private:
    struct Frame { double at = 0.0; float midi = 60.0f; int note = -1; bool voiced = false; };
    static constexpr int kSize = 64;
    Frame& back (int k) { return frames[(size_t) ((newest - k + kSize) % kSize)]; }
    const Frame& back (int k) const { return frames[(size_t) ((newest - k + kSize) % kSize)]; }

    void choose (int to, double from)
    {
        const int was = note; note = to; pending = -1; pendingFrames = 0; holding = 0; lastChange = from;
        for (int k = 0; k < count; ++k) { auto& f = back (k); if (f.at < from && f.voiced && was >= 0) break; if (f.at < from - 15.0 * perMs) break; f.note = to; }
    }

    std::array<Frame, kSize> frames {};
    double perMs = 48.0, lastChange = -1.0e9;
    float lastPitch = 60.0f;
    int newest = 0, count = 0, note = -1, pending = -1, pendingFrames = 0, quiet = 1000, holding = 0;
};
} // namespace msg::vocal
