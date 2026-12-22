#pragma once
#include "fx/Parts.h"

namespace msg::fx
{
// Puts your sound in a real place.
class WhereAmI : public Engine
{
public:
    enum { amount, place, far_, size, life, moving };

    static const Info& info()
    {
        static const Info i {
            "Where Am I", "Puts your sound in a real place: a bathroom, a car, under water, or the club next door. Great for intros and breakdowns.",
            {
                { "amount", "There", "0 is your normal sound. 100 is completely in that place. Move it to walk in or out.", 0, 100, 85, "%" },
                choice ("place", "Place", "Where the sound is.", { "Bathroom", "Hallway", "Club next door", "Under water", "Inside a car", "Church", "Big cave", "In a cupboard", "Stadium", "Down a well", "Shop speaker", "Behind a wall" }, 2),
                { "far", "Far away", "Moves you further from the sound.", 0, 100, 30 },
                { "size", "Place size", "Makes the place smaller or bigger.", 0, 100, 50 },
                { "life", "Life", "Adds the noise of the place, like water, people or an engine.", 0, 100, 0 },
                { "moving", "Moving", "You walk around a little while you listen.", 0, 100, 15 },
            },
            {
                { "Club Next Door", "The party you were not invited to.", {} },
                { "Singing In The Bathroom", "Hard shiny tiles.", { { "place", 0 }, { "far", 15 } } },
                { "Under The Pool", "Dark and floating.", { { "place", 3 }, { "life", 35 }, { "moving", 60 }, { "amount", 100 } } },
                { "Car Park", "Someone plays your song very loudly.", { { "place", 4 }, { "life", 25 }, { "far", 40 } } },
                { "Empty Church", "Long and holy.", { { "place", 5 }, { "far", 55 } } },
                { "Shopping Trip", "Your song over the shop speakers.", { { "place", 10 }, { "life", 45 }, { "far", 50 } } },
                { "Stadium Tour", "You made it.", { { "place", 8 }, { "life", 30 }, { "far", 60 }, { "size", 80 } } },
            } };
        return i;
    }

    void prepare (double rate) override { rm.prepare (rate); for (int c = 0; c < 2; ++c) { hp[c].reset(); lp[c].reset(); lp2[c].reset(); hum[c].reset(); hum2[c].reset(); tone[c].reset(); slap[c].prepare ((int) (rate * 0.6)); low[c] = 0.0f; } walk = 0.0f; noise = {}; bubble = 0.0f; bubbleHz = 400.0f; bubbleEnv = 0.0f; engine = 0.0f; open = 0.0f; env.setup (rate, 20.0f, 900.0f); env.reset(); }

    void process (float* l, float* r, int n, const float* v, const Transport&) override
    {
        // lows cut, highs cut, a ring at, how strong, room time, room size, room brightness, room level, first bounce ms, bounce level, narrow, loudness
        struct Place { float lo, hi, ring, peak, time, size, tone, wet, slapMs, slapG, mono, gain; };
        static const Place places[] = {
            { 170, 15000, 950, 2.2f, 1.1f, 0.12f, 1.0f, 1.5f, 9, 0.5f, 0.3f, 0.8f }, { 220, 9000, 520, 2.0f, 2.4f, 0.6f, 0.65f, 1.5f, 31, 0.55f, 0.5f, 0.75f }, { 32, 210, 70, 2.6f, 0.5f, 0.4f, 0.2f, 0.6f, 14, 0.2f, 0.9f, 1.0f }, { 40, 520, 260, 3.2f, 1.6f, 0.5f, 0.15f, 0.9f, 24, 0.3f, 0.7f, 0.9f },
            { 45, 5200, 135, 2.8f, 0.18f, 0.05f, 0.45f, 0.7f, 4, 0.45f, 0.4f, 0.8f }, { 130, 7000, 330, 1.3f, 6.0f, 1.0f, 0.5f, 1.7f, 62, 0.25f, 0.2f, 0.75f }, { 90, 4200, 210, 1.8f, 7.5f, 1.0f, 0.3f, 2.0f, 110, 0.5f, 0.3f, 0.8f }, { 150, 2300, 420, 2.6f, 0.12f, 0.03f, 0.3f, 0.8f, 3, 0.5f, 0.9f, 1.1f },
            { 100, 6000, 180, 1.4f, 3.6f, 1.0f, 0.4f, 1.1f, 290, 0.5f, 0.1f, 0.8f }, { 200, 3200, 640, 4.0f, 3.4f, 0.25f, 0.5f, 1.6f, 47, 0.8f, 0.9f, 0.7f }, { 380, 4300, 1500, 2.6f, 1.5f, 0.7f, 0.5f, 0.7f, 38, 0.45f, 1.0f, 1.3f }, { 60, 750, 190, 1.8f, 0.4f, 0.2f, 0.25f, 0.5f, 7, 0.2f, 0.8f, 1.5f } };
        const auto& p = places[(size_t) v[place]]; const float d = v[far_] / 100.0f, sz = std::exp2 ((v[size] - 50.0f) / 50.0f * 1.2f), a = v[amount] / 100.0f, alive = v[life] / 100.0f, mv = v[moving] / 100.0f;
        const float sway = std::sin (kTau * walk), hi = p.hi * std::pow (0.45f, d) * std::exp2 (mv * 0.6f * sway); for (int c = 0; c < 2; ++c) { hp[c].set (sr, p.lo * (1.0f + 0.4f * d)); lp[c].set (sr, hi, 0.8f); lp2[c].set (sr, hi * 1.3f); tone[c].set (sr, p.ring / std::sqrt (sz), 1.6f); }
        const float early = (float) sr * 0.001f * std::min (560.0f, p.slapMs * sz), direct = 1.0f - 0.65f * d, wet = p.wet * (0.45f + 0.75f * d); const int kind = (int) v[place];
        for (int i = 0; i < n; ++i)
        {
            walk = wrapF (walk + 0.11f / (float) sr); const float x[2] = { l[i], r[i] }; const float m = 0.5f * (x[0] + x[1]); float y[2];
            const float e = env.process (std::abs (m)); open += ((e > 0.002f ? 1.0f : 0.0f) - open) * (e > 0.002f ? 0.0005f : 0.00002f);
            for (int c = 0; c < 2; ++c) { float s = lerp (x[c], m, p.mono); s = lp2[c].lowpass (lp[c].lowpass (hp[c].highpass (s))); s = tone[c].bell (s, p.peak); const float b = slap[c].read (early * (c == 0 ? 1.0f : 1.17f)); slap[c].push (s + b * 0.25f); y[c] = s * direct + b * p.slapG; }
            float ra, rb; rm.process (y[0] * wet, y[1] * wet, juce::jlimit (0.08f, 9.0f, p.time * sz), clamp01 (p.size * sz), p.tone, ra, rb); y[0] += ra; y[1] += rb; const float pan = mv * 0.35f * std::sin (kTau * walk * 2.0f + 1.0f); y[0] *= 1.0f - std::max (0.0f, pan); y[1] *= 1.0f + std::min (0.0f, pan);
            if (alive > 0.003f) { float na, nb; ambience (kind, na, nb); y[0] += na * alive * open; y[1] += nb * alive * open; }
            l[i] = lerp (x[0], softCeiling (y[0] * p.gain), a); r[i] = lerp (x[1], softCeiling (y[1] * p.gain), a);
        }
    }
private:
    void ambience (int kind, float& a, float& b)
    {
        const float w[2] = { noise.next(), noise.next() }; float o[2];
        const bool wet = kind == 0 || kind == 3 || kind == 9 || kind == 6, people = kind == 2 || kind == 8 || kind == 10, car = kind == 4;
        engine = wrapF (engine + (43.0f + 3.0f * std::sin (kTau * walk * 3.0f)) / (float) sr); const float motor = std::sin (kTau * engine) + 0.5f * std::sin (kTau * engine * 2.0f + 0.4f);
        if (wet && noise.next01() > 1.0f - 5.0f / (float) sr) { bubbleEnv = 0.4f + 0.6f * noise.next01(); bubbleHz = 350.0f + 900.0f * noise.next01(); } bubbleEnv *= fallFor (sr, 0.05); bubble = wrapF (bubble + bubbleHz * (1.4f - 0.4f * bubbleEnv) / (float) sr);
        for (int c = 0; c < 2; ++c)
        {
            hum[c].set (sr, people ? 520.0f : car ? 160.0f : wet ? 420.0f : 240.0f, people ? 0.8f : 0.6f); hum2[c].set (sr, 1300.0f, 0.9f); low[c] += (w[c] - low[c]) * 0.00025f * 44100.0f / (float) sr;
            float s = hum[c].bandpass (w[c]) * 0.12f; if (people) s = (s + hum2[c].bandpass (w[c]) * 0.05f) * (0.75f + 14.0f * std::abs (low[c])); if (car) s = s * 0.8f + motor * 0.07f; if (wet) s = s * 0.45f + std::sin (kTau * bubble) * bubbleEnv * 0.09f * (c == 0 ? 1.0f : 0.7f); o[c] = s;
        }
        a = o[0]; b = o[1];
    }
    Room rm; Filter hp[2], lp[2], lp2[2], tone[2], hum[2], hum2[2]; Delay slap[2]; Envelope env; Noise noise; float walk = 0.0f, low[2] {}, bubble = 0.0f, bubbleHz = 400.0f, bubbleEnv = 0.0f, engine = 0.0f, open = 0.0f;
};
} // namespace msg::fx
