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
    void prepare (double rate) { perMs = rate * 0.001; frames.fill ({}); newest = 0; count = 0; note = pending = -1; lastPitch = 60.0f; quiet = 1000; pendingFrames = 0; lastChange = -1.0e9; holding = 0; lastStep = 0; sinceStart = 1000; slips = run = murky = 0; top = -100.0f; startedAt = 0.0; slid = look = false; }

    // How the voice sounds at a reading: clear 0 to 1 (how sure the ear is), hiss 0 to 1 (how much of it is "s" or
    // breath), and how loud, in dB.
    struct Sound { float clear = 1.0f, hiss = 0.0f, loud = 0.0f; };

    // One reading. "at" is the moment it is about, in samples. "boost" is Melody boost, 0 to 1.
    void heard (double at, bool voiced, float midi, float transpose, const hardtune::Quantizer& q, bool newScale, float boost) { heard (at, voiced, midi, transpose, q, newScale, boost, {}); }
    void heard (double at, bool voiced, float midi, float transpose, const hardtune::Quantizer& q, bool newScale, float boost, Sound how)
    {
        if (count > 0) at = std::max (at, back (0).at + 1.0);
        // The ear sometimes hears a note an octave wrong for a moment. Wait a little before believing it.
        if (voiced && quiet == 0 && count > 0)
        {
            const float leap = midi - lastPitch, octaves = std::round (leap / 12.0f);
            if (octaves != 0.0f && std::abs (leap - 12.0f * octaves) < 0.8f && ++slips <= 8) midi -= 12.0f * octaves; else slips = 0;
        }
        top = std::max (how.loud, top - 0.02f);
        const bool wasSinging = run >= kSure, clear = voiced && how.clear >= (wasSinging ? 0.80f : 0.88f) && how.hiss < 0.4f;
        if (clear) { murky = 0; run = std::min (run + 1, 1000); }
        else
        {
            // A rough spot in the middle of a note is still the note. Hiss, or a voice that fades away, is not.
            ++murky; const bool goesOn = wasSinging && murky <= (voiced ? 40 : kPatch) && how.hiss < 0.22f && how.loud > top - 24.0f;
            if (! goesOn) { run = 0; if (murky <= 2 && wasSinging) run = kSure; }
            else if (! voiced) { voiced = true; midi = lastPitch; }
        }
        newest = (newest + 1) % kSize; count = std::min (count + 1, kSize);
        if (! voiced) { ++quiet; pending = -1; pendingFrames = 0; slips = 0; frames[(size_t) newest] = { at, lastPitch, note, false, run >= kSure }; return; }

        // After a very short gap it may be the same slide going on, so Melody boost looks for a moment first.
        const bool starts = quiet >= 3, brief = starts && quiet < 14; quiet = 0; lastPitch = midi;
        if (starts) { startedAt = at; sinceStart = 0; slid = false; look = brief; } else ++sinceStart;
        // A few clear readings in a row make it singing. Then the ones before belong to it too.
        frames[(size_t) newest] = { at, midi, note, true, run >= kSure };
        if (run == kSure && ! wasSinging) for (int k = 1; k < std::min (count, kSure); ++k) back (k).sung = true;
        // The very start of a word already gets the right pitch.
        if (starts) for (int k = 1; k < std::min (count, 6) && ! back (k).voiced; ++k) back (k).midi = midi;

        const float m = midi + transpose; int want = q.snapMidi (m);
        // Stick with the note until the voice is clearly nearer another one. Without this, a pitch right between two notes wobbles.
        if (note >= 0 && want != note && q.isAllowed (note) && std::abs (m - (float) note) < std::abs (m - (float) want) + 0.3f) want = note;
        if (note < 0) { choose (want, at); return; }
        if (want == note) { pending = -1; pendingFrames = 0; holding = 0; return; }

        // A tiny step straight back after a change is a wobble in the voice, not a new note.
        if (! newScale && at - lastChange < 60.0 * perMs && std::abs (m - (float) note) < kNear && lastStep != 0 && (want > note) != (lastStep > 0)) { pending = -1; pendingFrames = 0; return; }

        // Melody boost: while the voice is still sliding, stay on the note, then go straight to where it lands.
        if (boost > 0.001f && ! newScale && look && sinceStart < 2) { pending = -1; pendingFrames = 0; return; }
        if (boost > 0.001f && ! newScale && ! starts)
        {
            // Up to 70 it stays close to your voice. Above that it waits longer and longer on big slides.
            const float far = kFar + 30.0f * std::max (0.0f, boost - 0.7f);
            float slope = 0.0f; if (count > 3 && back (2).voiced) slope = std::abs (midi - back (2).midi) / (float) std::max (1.0, (at - back (2).at) / perMs);
            const bool sliding = slope > 0.018f / boost && holding < (int) (45.0f * boost) && std::abs (m - (float) note) < far;
            // A tiny step back right after a jump is a wobble. A step further the same way is the voice still on its way up or down.
            const bool tooSoon = at - lastChange < 80.0 * boost * perMs && std::abs (m - (float) note) < far && (want > note) != (lastStep > 0);
            if (sliding || tooSoon) { if (holding == 0) leftAt = at; slid = true; ++holding; pending = -1; pendingFrames = 0; return; }
        }
        // Three readings in a row confirm a change. It counts from the first one, which has not been played yet.
        if (want == pending) ++pendingFrames; else { pending = want; pendingFrames = 1; }
        if (pendingFrames >= 3 || (look && ! slid && sinceStart == 2)) choose (want, look && ! slid && sinceStart < 5 ? startedAt : holding > 0 ? std::min (leftAt, back (2).at) : back (2).at);
    }

    // The furthest a voice may be bent with a slow Retune speed, in semitones, on top of Transpose.
    static constexpr float kReach = 2.0f;

    // How far the sound of moment t must move to be on this note. If the note is out of reach (the ear misheard for a
    // moment, or the voice already jumped), that moment goes to its own nearest note instead.
    float bend (double t, int toNote, float transpose, const hardtune::Quantizer& q) const
    {
        const float m = pitchAt (t) + transpose, far = (float) toNote - m;
        return transpose + (std::abs (far) <= kReach ? far : std::clamp ((float) q.snapMidi (m) - m, -kReach, kReach));
    }

    struct Moment { float midi = 60.0f; int note = -1; bool voiced = false, sung = false; };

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
            const auto& near = k > 0 && back (k - 1).at - t < t - a.at ? back (k - 1) : a; return { pitchAt (t), near.note, near.voiced, near.sung };
        }
        return {};
    }

private:
    static constexpr int kSure = 5, kPatch = 5;
    // How far the voice may be from the note it is held on, in semitones: for a wobble, and with Melody boost.
    static constexpr float kNear = 1.1f, kFar = 1.6f;
    float top = -100.0f;
    struct Frame { double at = 0.0; float midi = 60.0f; int note = -1; bool voiced = false, sung = false; };
    static constexpr int kSize = 64;
    Frame& back (int k) { return frames[(size_t) ((newest - k + kSize) % kSize)]; }
    const Frame& back (int k) const { return frames[(size_t) ((newest - k + kSize) % kSize)]; }

    void choose (int to, double from)
    {
        const int was = note; lastStep = was >= 0 ? to - was : 0; note = to; pending = -1; pendingFrames = 0; holding = 0; lastChange = from;
        for (int k = 0; k < count; ++k) { auto& f = back (k); if (f.at < from && f.voiced && was >= 0) break; if (f.at < from - 15.0 * perMs) break; f.note = to; }
    }

    std::array<Frame, kSize> frames {};
    double perMs = 48.0, lastChange = -1.0e9;
    float lastPitch = 60.0f;
    int newest = 0, count = 0, note = -1, pending = -1, pendingFrames = 0, quiet = 1000, holding = 0, lastStep = 0, sinceStart = 1000, slips = 0, run = 0, murky = 0;
    double startedAt = 0.0, leftAt = 0.0;
    bool slid = false, look = false;
};
} // namespace msg::vocal
