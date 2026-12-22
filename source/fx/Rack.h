#pragma once
#include "fx/More.h"

// One effect that can be any of ten effects. Used by the plugins that mix and match.
namespace msg::fx
{
// A soft clip without the harsh extra tones that digital distortion adds.
struct SoftClip
{
    double was = 0, sum = 0;
    static double area (double x) { const double a = std::abs (x); return a + std::log1p (std::exp (-2.0 * a)) - 0.6931471805599453; }
    float process (float in) { const double x = in, f = area (x), d = x - was, y = std::abs (d) < 1.0e-4 ? std::tanh (0.5 * (x + was)) : (f - sum) / d; was = x; sum = f; return (float) y; }
    void reset() { was = sum = 0; }
};

class AnyEffect
{
public:
    enum Kind { nothing, muffle, thin, dirt, crush, chorus, echo, space, shake, robot, stutter };
    static std::vector<const char*> names() { return { "Nothing", "Muffle", "Thin", "Dirt", "Crush", "Chorus", "Echo", "Space", "Shake", "Robot", "Stutter" }; }
    void prepare (double rate) { sr = rate; for (auto& d : line) d.prepare ((int) (rate * 2.1)); rm.prepare (rate); clear(); now = nothing; fade = 0; a = 0; fresh = true; }
    // amount: 0 to 1. At 0 it changes nothing.
    void process (float* l, float* r, int n, int kind, float amount, const Transport& t)
    {
        if (fresh) { fresh = false; now = kind; fade = 1; a = amount; } if (now == nothing && kind == nothing) return; const float dt = 1.0f / (float) sr, goA = glideFor (sr, 12.0), goF = 1.0f / (float) (sr * 0.006);
        auto tune = [this] { const float x0 = a; if (now == muffle) for (auto& f : flt) f.set (sr, 18000.0f * std::pow (0.0095f, x0), 0.7f + 1.3f * x0); if (now == thin) for (auto& f : flt) f.set (sr, 25.0f * std::pow (200.0f, x0), 0.7f + 0.9f * x0); }; tune();
        const float beat = (float) (1.0 / t.beatsPerSample), gap = std::min ((float) sr * 2.0f, beat * 0.75f);
        for (int i = 0; i < n; ++i)
        {
            if (kind != now) { fade -= goF; if (fade <= 0) { fade = 0; now = kind; clear(); a = amount; tune(); } } else fade = std::min (1.0f, fade + goF); a += (amount - a) * goA; const float in[2] = { l[i], r[i] }; float o[2] = { in[0], in[1] }; const double b = t.ppq + t.beatsPerSample * i;
            switch (now)
            {
                case muffle: case thin: { const float m = std::min (1.0f, a * 25.0f); for (int c = 0; c < 2; ++c) o[c] = lerp (in[c], now == muffle ? flt[c].lowpass (in[c]) : flt[c].highpass (in[c]), m); break; }
                case dirt: { const float d = 1.0f + 34.0f * a * a, g = std::pow (d, -0.55f), m = std::min (1.0f, a * 20.0f); for (int c = 0; c < 2; ++c) o[c] = lerp (in[c], clip[c].process (in[c] * d) * g, m); break; }
                case crush: { const float steps = std::exp2 (10.0f - 7.0f * a), m = std::min (1.0f, a * 25.0f); tick += std::min (1.0f, (float) (44100.0 / sr) * std::pow (0.04f, a)); const bool take = tick >= 1.0f; if (take) tick -= 1.0f; for (int c = 0; c < 2; ++c) { if (take) held[c] = std::round (in[c] * steps) / steps; o[c] = lerp (in[c], held[c], m); } break; }
                case chorus: { turn = wrapF (turn + 0.8f * dt); for (int c = 0; c < 2; ++c) { line[c].push (in[c]); const float w = (float) sr * (0.012f + 0.0035f * std::sin (kTau * wrapF (turn + 0.3f * (float) c))), w2 = (float) sr * (0.019f + 0.004f * std::sin (kTau * wrapF (turn * 1.0f + 0.5f + 0.3f * (float) c))); o[c] = in[c] * (1.0f - 0.3f * a) + (line[c].read (w) + line[c].read (w2)) * 0.6f * a; } break; }
                case echo: { const float x = line[0].read (gap), y = line[1].read (gap); const float fb = 0.3f + 0.4f * a; line[0].push (in[0] * a + y * fb); line[1].push (in[1] * a + x * fb); o[0] += x * 0.75f; o[1] += y * 0.75f; break; }
                case space: { float x, y; rm.process (in[0] * a, in[1] * a, 1.0f + 3.5f * a, 0.8f, 0.55f, x, y); o[0] = in[0] * (1.0f - 0.35f * a) + x * 1.5f; o[1] = in[1] * (1.0f - 0.35f * a) + y * 1.5f; break; }
                case shake: { const float p = (float) wrap1 (b * 4.0), up = clamp01 (std::min (p * 14.0f, (0.55f - p) * 14.0f)); lvl += (up - lvl) * 0.02f; for (auto& x : o) x *= 1.0f - a * (1.0f - lvl); break; }
                case robot: { turn = wrapF (turn + (70.0f + 420.0f * a * a) * dt); const float s = std::sin (kTau * turn), m = std::min (1.0f, a * 1.6f); for (int c = 0; c < 2; ++c) o[c] = lerp (in[c], in[c] * s * 1.3f, m); break; }
                case stutter:
                {
                    static const int cuts[] = { 1, 2, 3, 4, 6, 8, 12 }; const double p = wrap1 (b); if (p < last || first) { cut = cuts[juce::jlimit (0, 6, (int) std::round (a * 6.0f))]; first = false; } last = p; const double len = beat / cut, at = p * beat; const int k = std::min (cut - 1, (int) (at / len)); const float in0 = (float) (at - k * len), edge = std::min (1.0f, std::min (in0, (float) len - in0) / (float) (sr * 0.0015));
                    for (int c = 0; c < 2; ++c) { line[c].push (in[c]); o[c] = k == 0 ? in[c] * (cut > 1 ? std::min (1.0f, ((float) len - in0) / (float) (sr * 0.0015)) : 1.0f) : line[c].read (std::min ((float) sr * 2.0f, (float) (k * len))) * edge; } break;
                }
                default: break;
            }
            l[i] = lerp (in[0], o[0], fade); r[i] = lerp (in[1], o[1], fade);
        }
    }
private:
    void clear() { for (auto& f : flt) f.reset(); for (auto& c : clip) c.reset(); for (auto& d : line) d.reset(); rm.prepare (sr); held[0] = held[1] = 0; tick = 1; turn = 0; lvl = 1; first = true; last = 0; cut = 1; }
    double sr = 44100, last = 0; Filter flt[2]; SoftClip clip[2]; Delay line[2]; Room rm; float held[2] {}, tick = 1, turn = 0, lvl = 1, fade = 0, a = 0; int now = 0, cut = 1; bool first = true, fresh = true;
};
} // namespace msg::fx
