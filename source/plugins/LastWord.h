#pragma once
#include "fx/Parts.h"

namespace msg::fx
{
// Waits for you to stop singing, then throws only your last word into an echo.
class LastWord : public Engine
{
public:
    enum { amount, word, time, repeats, gap, often, pitch, backwards, space, tone, sides };

    static const Info& info()
    {
        static const Info i {
            "Last Word", "Listens for the end of each line and echoes only the last word. The trick you hear on every big song, with no automation.",
            {
                { "amount", "Throw", "How loud the thrown word is.", 0, 100, 65, "%" },
                choice ("word", "Word length", "How much of the end gets thrown.", { "1/4 beat", "1/2 beat", "1 beat", "2 beats" }, 1),
                choice ("time", "Echo time", "The gap between echoes.", { "1/16", "1/8", "1/8 dotted", "1/4", "1/2" }, 2),
                { "repeats", "Repeats", "How many echoes you hear.", 0, 100, 55 },
                { "gap", "Pause", "How long you must stop before it counts as the end of a line.", 40, 800, 130, "ms" },
                choice ("often", "How often", "Throw every line, or only some of them.", { "Every line", "Every 2nd line", "Every 4th line" }, 0),
                { "pitch", "Climb", "Each echo moves this many notes.", -12, 12, 0, "st" },
                onOff ("backwards", "Backwards", "The thrown word plays backwards."),
                { "space", "Space", "Sends the thrown word into a big hall.", 0, 100, 35 },
                { "tone", "Tone", "Low is dark and far away. High is bright.", 0, 100, 55 },
                { "sides", "Side to side", "The echoes jump between your ears.", 0, 100, 80 },
            },
            {
                { "Classic Throw", "The last word bounces away.", {} },
                { "Pop Star", "Long, wide and washed out.", { { "word", 2 }, { "time", 3 }, { "repeats", 70 }, { "space", 65 } } },
                { "Climbing Away", "Flies up an octave.", { { "pitch", 12 }, { "repeats", 60 }, { "time", 1 } } },
                { "Ghost Reply", "Your word comes back wrong.", { { "backwards", 1 }, { "word", 2 }, { "space", 60 }, { "tone", 35 } } },
                { "Tight Stutter", "Fast little repeats.", { { "word", 0 }, { "time", 0 }, { "repeats", 75 }, { "space", 10 } } },
                { "Now And Then", "Only every fourth line.", { { "often", 2 }, { "word", 2 }, { "repeats", 65 }, { "space", 45 } } },
            }, { "Controls" }, false, 0 };
        return i;
    }

    void prepare (double rate) override
    {
        for (int c = 0; c < 2; ++c) { past[c].prepare ((int) (rate * 6.5)); echo[c].prepare ((int) (rate * 3.2)); lp[c].reset(); hp[c].reset(); sh[c].prepare (rate, 50.0f); }
        lev.setup (rate, 1.0f, 28.0f); lev.reset(); loud.setup (rate, 20.0f, 1200.0f); loud.reset(); room.prepare (rate);
        quiet = sung = 0; armed = false; lines = 0; wait = -1; left = begin = 0; len = 1;
    }

    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        static const float words[] = { 0.25f, 0.5f, 1.0f, 2.0f }, times[] = { 0.25f, 0.5f, 0.75f, 1.0f, 2.0f };
        const float beat = (float) (1.0 / t.beatsPerSample), gapLen = std::min (times[(int) v[time]] * beat, (float) sr * 3.0f);
        const int stop = (int) (v[gap] * 0.001f * (float) sr); const bool rev = v[backwards] > 0.5f;
        const bool climbing = std::abs (v[pitch]) > 0.01f; const float ratio = std::exp2 (v[pitch] / 12.0f), read = std::max (16.0f, gapLen - (climbing ? (float) sh[0].middle() : 0.0f));
        const float fb = v[repeats] / 100.0f * 0.93f, cross = v[sides] / 100.0f, wet = v[space] / 100.0f;
        for (int c = 0; c < 2; ++c) { lp[c].set (sr, 900.0f * std::pow (18.0f, v[tone] / 100.0f)); hp[c].set (sr, 180.0f); }
        for (int i = 0; i < n; ++i)
        {
            past[0].push (l[i]); past[1].push (r[i]);
            const float x = std::max (std::abs (l[i]), std::abs (r[i])), e = lev.process (x), big = loud.process (e);
            const bool singing = e > std::max (0.004f, big * 0.13f);
            if (singing) { quiet = 0; if (++sung > (int) (sr * 0.09)) armed = true; }
            else if (++quiet == stop && armed)
            {
                armed = false; sung = 0;
                static const int each[] = { 1, 2, 4 };
                if (++lines % each[(int) v[often]] == 0)
                {
                    // The word ended a pause ago. Its first echo lands a whole number of gaps after it.
                    len = (int) std::min ((float) sr * 3.0f, words[(int) v[word]] * beat);
                    const int since = stop + len; const int steps = std::max (1, (int) std::ceil ((float) since / gapLen));
                    wait = (int) ((float) steps * gapLen) - since; left = 0; begin = since;
                }
            }
            else if (quiet > stop) sung = 0;
            if (wait >= 0 && wait-- == 0) { left = len; }
            begin += wait >= 0 || left > 0 ? 1 : 0;
            float y[2] {};
            if (left > 0)
            {
                const int at = len - left;
                const float edge = std::min (1.0f, std::min ((float) at, (float) left) / (float) (sr * 0.006));
                const int ago = rev ? begin - (len - at) : begin - at;       // how long ago that piece was sung
                for (int c = 0; c < 2; ++c) y[c] = past[c].at (juce::jlimit (0, past[c].size - 1, ago)) * edge;
                --left;
            }
            float back[2];
            for (int c = 0; c < 2; ++c)
            {
                back[c] = echo[c].read (read);
                if (climbing) back[c] = sh[c].process (back[c], ratio);
                back[c] = hp[c].highpass (lp[c].lowpass (back[c]));
            }
            const float mid = 0.5f * (y[0] + y[1]);
            echo[0].push (std::tanh (lerp (y[0], mid * 1.25f, cross) + lerp (back[0], back[1], cross) * fb));
            echo[1].push (std::tanh (lerp (y[1], 0.0f, cross) + lerp (back[1], back[0], cross) * fb));
            const float a = y[0] + back[0] * std::min (1.0f, fb * 8.0f), b = y[1] + back[1] * std::min (1.0f, fb * 8.0f);
            float ra, rb; room.process (a * wet, b * wet, 3.2f, 0.9f, 0.55f, ra, rb);
            const float g = v[amount] / 100.0f * 1.2f;
            l[i] += (a * (1.0f - 0.35f * wet) + ra * 1.6f) * g; r[i] += (b * (1.0f - 0.35f * wet) + rb * 1.6f) * g;
        }
    }

private:
    Delay past[2], echo[2]; Filter lp[2], hp[2]; QuickShifter sh[2]; Envelope lev, loud; Room room;
    int quiet = 0, sung = 0, lines = 0, wait = -1, left = 0, len = 1, begin = 0;
    bool armed = false;
};
} // namespace msg::fx
