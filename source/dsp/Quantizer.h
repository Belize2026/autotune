#pragma once

#include <cmath>
#include <cstdlib>

namespace hardtune
{

enum class Scale
{
    chromatic = 0,
    major,
    minor,
    minorPentatonic,
    majorPentatonic,
    harmonicMinor,
    dorian,
    phrygian,
    numScales
};

// Hard pitch quantiser: snaps any frequency to the nearest note of the
// selected key/scale. Zero tolerance, zero "close enough" band — the target
// is always exactly an allowed note.
class Quantizer
{
public:
    // rootNote: 0 = C, 1 = C#, ... 11 = B
    void set (int rootNote, Scale scale) noexcept
    {
        static constexpr int majorIntervals[]  = { 0, 2, 4, 5, 7, 9, 11 };
        static constexpr int minorIntervals[]  = { 0, 2, 3, 5, 7, 8, 10 };
        static constexpr int minorPentIntervals[] = { 0, 3, 5, 7, 10 };
        static constexpr int majorPentIntervals[] = { 0, 2, 4, 7, 9 };
        static constexpr int harmonicMinorIntervals[] = { 0, 2, 3, 5, 7, 8, 11 };
        static constexpr int dorianIntervals[]   = { 0, 2, 3, 5, 7, 9, 10 };
        static constexpr int phrygianIntervals[] = { 0, 1, 3, 5, 7, 8, 10 };

        for (bool& a : allowed)
            a = false;

        auto enable = [this, rootNote] (const int* intervals, int count)
        {
            for (int i = 0; i < count; ++i)
                allowed[(rootNote + intervals[i]) % 12] = true;
        };

        switch (scale)
        {
            case Scale::major:           enable (majorIntervals, 7);     break;
            case Scale::minor:           enable (minorIntervals, 7);     break;
            case Scale::minorPentatonic: enable (minorPentIntervals, 5); break;
            case Scale::majorPentatonic: enable (majorPentIntervals, 5); break;
            case Scale::harmonicMinor:   enable (harmonicMinorIntervals, 7); break;
            case Scale::dorian:          enable (dorianIntervals, 7); break;
            case Scale::phrygian:        enable (phrygianIntervals, 7); break;
            case Scale::chromatic:
            case Scale::numScales:
            default:
                for (bool& a : allowed)
                    a = true;
                break;
        }
    }

    // Nearest allowed MIDI note to a fractional MIDI pitch.
    int snapMidi (float midiPitch) const noexcept
    {
        const int base = (int) std::lround (midiPitch);
        int bestNote = base;
        float bestDistance = 1.0e9f;

        // The widest gap in any supported scale is 3 semitones, so +/- 6
        // around the rounded pitch always contains an allowed note.
        for (int note = base - 6; note <= base + 6; ++note)
        {
            if (! allowed[((note % 12) + 12) % 12])
                continue;

            const float distance = std::abs ((float) note - midiPitch);
            if (distance < bestDistance)
            {
                bestDistance = distance;
                bestNote = note;
            }
        }
        return bestNote;
    }

    // Walks `degrees` scale steps up (positive) or down (negative) from a
    // note that is already in the scale — used for diatonic harmonies.
    int stepInScale (int midiNote, int degrees) const noexcept
    {
        int note = midiNote;
        const int direction = degrees >= 0 ? 1 : -1;
        for (int taken = 0; taken != degrees; taken += direction)
        {
            do
                note += direction;
            while (! allowed[((note % 12) + 12) % 12]);
        }
        return note;
    }

    bool isAllowed (int midiNote) const noexcept { return allowed[((midiNote % 12) + 12) % 12]; }

    float snapFrequencyHz (float frequencyHz) const noexcept
    {
        const float midi = frequencyToMidi (frequencyHz);
        return midiToFrequency ((float) snapMidi (midi));
    }

    static float frequencyToMidi (float hz) noexcept
    {
        return 69.0f + 12.0f * std::log2 (hz / 440.0f);
    }

    static float midiToFrequency (float midi) noexcept
    {
        return 440.0f * std::exp2 ((midi - 69.0f) / 12.0f);
    }

private:
    bool allowed[12] = { true, true, true, true, true, true,
                         true, true, true, true, true, true };
};

} // namespace hardtune
