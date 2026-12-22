#pragma once
#include "notes/Take.h"

// Plays a recording back with every note where you put it. Used by Note Surgeon.
namespace msg::notes
{
struct Sheet
{
    std::shared_ptr<const Take> take;
    std::vector<Note> notes;                 // in order, and never on top of each other
    std::shared_ptr<const Curves> curves;
};

// The knobs that work on every note at once.
struct Live
{
    float fix = 1.0f, robot = 0.0f;
    double glide = kNaturalGlide;            // half of the slide between notes, seconds
    float size = 0.0f, shift = 0.0f;         // semitones
    int key = 9, scale = 1;                  // 0 major, 1 minor, 2 all notes
    int steps = 0;                           // harmony: steps up the scale
    float jump = 0.0f, hiss = 1.0f;          // harmony: plain semitones, and how much breath it keeps
};

inline float nearestInKey (float p, int key, int scale)
{
    if (scale > 1) return std::round (p);
    return (float) (key + msg::fx::scaleStep (scale == 1, msg::fx::nearestDegree (key, scale == 1, p)));
}
// The note you will hear, before slides and wobble.
inline float heardPitch (const Note& n, const Live& v)
{
    float p = n.pitch > 0.0f ? n.pitch : msg::fx::lerp (n.found, nearestInKey (n.found, v.key, v.scale), v.fix);
    if (v.steps != 0) { const bool minor = v.scale == 1; const int d = msg::fx::nearestDegree (v.key, minor, p); p += (float) (msg::fx::scaleStep (minor, d + v.steps) - msg::fx::scaleStep (minor, d)); }
    return p + v.jump + v.shift;
}

//==============================================================================
struct Grid { float tight = 0.0f; double step = 0.25, bpm = 120.0, zero = 0.0; };      // step in beats, zero is the time of beat 0
struct Place { double from = 0.0, to = 0.0; };
inline double nearestLine (double s, const Grid& g) { const double beat = (s - g.zero) * g.bpm / 60.0; return std::round (beat / g.step) * g.step * 60.0 / g.bpm + g.zero; }

// Where each note plays once Tight timing has pulled it. Safe on the sound thread when out is already big enough.
inline void placeNotes (const std::vector<Note>& notes, const Grid& g, std::vector<Place>& out)
{
    out.resize (notes.size()); double wall = -1.0e9;
    auto pulled = [&] (size_t k) { const double s = notes[k].o0; return g.tight > 0.001f ? s + (nearestLine (s, g) - s) * g.tight : s; };
    for (size_t k = 0; k < notes.size(); ++k)
    {
        const auto& n = notes[k]; const double least = std::min (0.03, n.o1 - n.o0); double a = pulled (k), b = n.o1 + a - n.o0;
        if (k + 1 < notes.size()) { const double next = pulled (k + 1); if (notes[k + 1].o0 - n.o1 < 1.0e-4 || b > next) b = next; }
        a = std::max (a, wall); b = std::max (b, a + least); out[k] = { a, b }; wall = b;
    }
}

// A stretch of the song and the stretch of the recording it comes from.
struct Span { double o0, o1, s0, s1; int note; bool sung; };

inline void makeSpans (const Sheet& sheet, const std::vector<Place>& at, std::vector<Span>& out)
{
    out.clear(); if (sheet.take == nullptr) return; size_t k = 0;
    auto add = [&] (double a, double b, double s, double t, int note, bool sung) { if (b - a > 1.0e-7) out.push_back ({ a, b, s, t, note, sung }); };
    for (auto& r : sheet.take->ranges)
    {
        double o = r.from, s = r.from; int before = -1; while (k < sheet.notes.size() && sheet.notes[k].s0 < r.from - 1.0e-9) ++k;
        auto gap = [&] (double oTo, double sTo, int next)
        {
            // Breath and letters close to a note move together with it. Only the quiet middle is stretched.
            const double len = sTo - s, room = oTo - o, tail = next >= 0 ? std::min (0.12, len * 0.5) : 0.0, head = before >= 0 ? std::min (0.06, len * 0.25) : 0.0;
            if (room < 1.0e-7 || (len < 0.02 && room > len + 1.0e-7)) return;       // nothing was sung here, so it stays quiet
            if (std::abs (room - len) < 1.0e-7) { add (o, o + head, s, s + head, before, false); add (o + head, oTo - tail, s + head, sTo - tail, -1, false); add (oTo - tail, oTo, sTo - tail, sTo, next, false); }
            else if (room > head + tail + 0.02) { add (o, o + head, s, s + head, before, false); add (o + head, oTo - tail, s + head, sTo - tail, -1, false); add (oTo - tail, oTo, sTo - tail, sTo, next, false); }
            else add (o, oTo, sTo - std::min (len, room), sTo, next, false);
        };
        for (; k < sheet.notes.size() && sheet.notes[k].s0 < r.to; ++k) { const auto& n = sheet.notes[k]; gap (at[k].from, n.s0, (int) k); add (at[k].from, at[k].to, n.s0, n.s1, (int) k, true); o = at[k].to; s = n.s1; before = (int) k; }
        gap (r.to, r.to, -1);
    }
}

//==============================================================================
// Rebuilds the voice one cycle at a time. Parts you did not change come out exactly as they were recorded.
class Singer
{
public:
    void prepare (double rate) { sr = rate; for (auto& r : ring) r.assign (kRing, 0.0f); reset(); }
    void reset() { going = false; for (auto& r : ring) std::fill (r.begin(), r.end(), 0.0f); }

    // Adds n samples that start at sample `at` of the song.
    void sing (float* l, float* r, int n, juce::int64 at, const Sheet& sheet, const std::vector<Span>& spans, const Live& v)
    {
        if (sheet.take == nullptr || spans.empty()) { going = false; return; }
        if (! going || at != next) { reset(); going = true; slip = 0.0; was = {}; now = pick (sheet, spans, v, (double) at, false); now.at = (double) at; }
        begin = at; next = at + n; const double far = (double) (at + n) + kReach * sr;
        while (now.at < far) { const auto after = follow (sheet, spans, v); write (*sheet.take, after); was = now; now = after; }
        for (int i = 0; i < n; ++i) { const auto k = (size_t) ((at + i) & (kRing - 1)); l[i] += ring[0][k]; r[i] += ring[1][k]; ring[0][k] = ring[1][k] = 0.0f; }
    }

    // What should play at one moment. Also used to draw the line on the screen.
    struct Moment { bool on = false, voiced = false, same = true; int note = -1; double from = 0.0; float pitch = 0.0f, sung = 0.0f, size = 0.0f, gain = 1.0f; };
    static Moment look (const Sheet& sheet, const std::vector<Span>& spans, const Live& v, double t, int& hint)
    {
        Moment m; const int count = (int) spans.size();
        if (hint < 0 || hint >= count || t < spans[(size_t) hint].o0 || t >= spans[(size_t) hint].o1)
        {
            const auto it = std::upper_bound (spans.begin(), spans.end(), t, [] (double x, const Span& s) { return x < s.o0; });
            hint = (int) (it - spans.begin()) - 1; if (hint < 0 || t >= spans[(size_t) hint].o1) { hint = std::max (0, hint); return m; }
        }
        const auto& s = spans[(size_t) hint]; const auto& take = *sheet.take; m.on = true; m.note = s.note;
        const double slope = (s.s1 - s.s0) / (s.o1 - s.o0); m.same = std::abs (slope - 1.0) < 1.0e-6; m.from = m.same ? t + (s.s0 - s.o0) : s.s0 + (t - s.o0) * slope;
        if (s.note >= 0) { const auto& n = sheet.notes[(size_t) s.note]; m.gain = n.mute ? 0.0f : isExactly (n.gain, 0) ? 1.0f : msg::dbToGain (n.gain); }
        if (! s.sung) return m;
        const auto& n = sheet.notes[(size_t) s.note]; const double len = s.o1 - s.o0; const float x = (float) ((t - s.o0) / len);
        if (n.stutter > 1) { const double part = (n.s1 - n.s0) / n.stutter; m.from = n.s0 + msg::fx::wrap1 ((double) x * n.stutter) * part; }
        const double fp = m.from / kFrame; const int f = juce::jlimit (0, std::max (0, take.frames() - 2), (int) fp); const float w = juce::jlimit (0.0f, 1.0f, (float) (fp - f));
        m.voiced = take.pitch[(size_t) juce::jlimit (0, take.frames() - 1, (int) std::lround (fp))] > 0.0f;
        auto read = [&] (const std::vector<float>& c) { return msg::fx::lerp (c[(size_t) f], c[(size_t) f + 1], w); };
        // Do not blend across the edge of a note.
        const bool edge = f + 1 >= take.frameAt (n.s1) || m.from < f * kFrame; const auto& cv = *sheet.curves; const float drift = edge ? cv.drift[(size_t) f] : read (cv.drift), wobble = edge ? cv.wobble[(size_t) f] : read (cv.wobble); m.sung = edge ? cv.sung[(size_t) f] : read (cv.sung);
        const float mine = heardPitch (n, v); float line = mine; const double half = std::min (std::max (0.0005, v.glide), 0.45 * len), a = t - s.o0, b = s.o1 - t;
        auto joined = [&] (int p, int q) { return p >= 0 && q < (int) sheet.notes.size() && sheet.notes[(size_t) q].s0 - sheet.notes[(size_t) p].s1 < kTouching; };
        // The slide into and out of a note, when they touch. "was" is the same slide in the recording.
        if (a < half && joined (s.note - 1, s.note)) line = msg::fx::lerp (heardPitch (sheet.notes[(size_t) s.note - 1], v), mine, smoothStep (0.5f + 0.5f * (float) (a / half)));
        else if (b < half && joined (s.note, s.note + 1)) line = msg::fx::lerp (heardPitch (sheet.notes[(size_t) s.note + 1], v), mine, smoothStep (0.5f + 0.5f * (float) (b / half)));
        float was = n.found; const double sHalf = std::min (kNaturalGlide, 0.45 * (n.s1 - n.s0)), sa = m.from - n.s0, sb = n.s1 - m.from;
        if (sa < sHalf && joined (s.note - 1, s.note)) was = msg::fx::lerp (sheet.notes[(size_t) s.note - 1].found, was, smoothStep (0.5f + 0.5f * (float) (sa / sHalf)));
        else if (sb < sHalf && joined (s.note, s.note + 1)) was = msg::fx::lerp (sheet.notes[(size_t) s.note + 1].found, was, smoothStep (0.5f + 0.5f * (float) (sb / sHalf)));
        const float keep = 1.0f - v.robot; m.pitch = line + keep * (drift * n.drift + wobble * n.wobble);
        m.pitch += n.bendIn * (1.0f - smoothStep (x / 0.4f));
        m.pitch += n.bendOut * smoothStep ((x - 0.45f) / 0.55f);
        m.size = v.size + n.size;
        m.same = m.same && n.stutter <= 1 && std::abs (line - was) < 0.004f && keep > 0.999f && isExactly (n.drift, 1) && isExactly (n.wobble, 1) && isExactly (n.bendIn, 0) && isExactly (n.bendOut, 0) && std::abs (m.size) < 0.01f;
        return m;
    }

private:
    static constexpr int kRing = 1 << 15; static constexpr double kReach = 0.04;
    struct Grain { double at = 0.0, from = 0.0, half = 0.0, gap = 0.0; float gain = 0.0f, speed = 1.0f; bool voiced = false, alive = false; };

    // The next bit of sound at song sample `at`.
    Grain pick (const Sheet& sheet, const std::vector<Span>& spans, const Live& v, double at, bool allowSlip)
    {
        Grain g; g.at = at; g.alive = true; const auto& take = *sheet.take; const double ratio = take.rate / sr; const auto m = look (sheet, spans, v, at / sr, hint); if (! m.on) { slip = 0.0; return g; }
        const double from = m.from * take.rate; g.gain = m.gain;
        if (m.voiced && ! m.same)
        {
            const double cycle = take.rate / msg::fx::noteToHz (m.sung); const int k = take.markNear (from, 1.6 * cycle);
            if (k >= 0)
            {
                const auto& mk = take.marks; double p = cycle; if (k + 1 < (int) mk.size() && mk[(size_t) k + 1] - mk[(size_t) k] < 1.5 * cycle && mk[(size_t) k + 1] - mk[(size_t) k] > 0.6 * cycle) p = mk[(size_t) k + 1] - mk[(size_t) k];
                g.voiced = true; g.from = mk[(size_t) k]; g.speed = std::exp2 (juce::jlimit (-24.0f, 24.0f, m.size) / 12.0f); g.half = std::min (p / ratio / g.speed, kReach * sr * 0.95);
                g.gap = juce::jlimit (sr / 4000.0, kReach * sr * 0.95, sr / (double) msg::fx::noteToHz (juce::jlimit (12.0f, 115.0f, m.pitch)));
                g.gain *= (float) std::sqrt (g.gap / g.half); return g;
            }
        }
        g.gain *= m.voiced ? 1.0f : v.hiss;
        if (allowSlip) { if (! m.voiced) slip = std::abs (slip) < 0.02 ? 0.0 : slip * 0.8; } else slip = 0.0;
        // Stretched breath: never read the same place twice, or it starts to buzz.
        double shake = 0.0; if (! m.same && ! m.voiced) { auto h = (juce::uint64) (juce::int64) at * 0x9E3779B97F4A7C15ull; h ^= h >> 29; shake = ((double) (h & 0xffff) / 65535.0 - 0.5) * 0.008 * take.rate; }
        g.from = from + slip + shake; return g;
    }
    Grain follow (const Sheet& sheet, const std::vector<Span>& spans, const Live& v)
    {
        const double hop = std::round (sr * 0.005), ratio = sheet.take->rate / sr;
        if (now.voiced)
        {
            auto g = pick (sheet, spans, v, now.at + now.gap, true); if (g.voiced) return g;
            // Back to the recording. Line it up with the last cycle, so there is no bump.
            g = pick (sheet, spans, v, std::ceil (now.at + now.gap), false); if (g.voiced) return g;
            if (g.gain > 0.0f) { const double smooth = now.from + (g.at - now.at) * ratio, cycle = now.half * now.speed * ratio, off = smooth - g.from; slip = std::abs (off) < 2.0 * cycle ? off - cycle * std::round (off / cycle) : 0.0; g.from += slip; }
            return g;
        }
        auto g = pick (sheet, spans, v, std::round (now.at) + hop, true);
        if (g.voiced && now.gain > 0.0f)
        {
            // Into the first changed cycle, without breaking the wave.
            const auto& mk = sheet.take->marks; const auto it = std::lower_bound (mk.begin(), mk.end(), now.from + 0.35 * hop * ratio); const double off = it != mk.end() ? (*it - now.from) / ratio : -1.0;
            if (off > 0.0 && off < kReach * sr * 0.5) { auto better = pick (sheet, spans, v, now.at + off, true); if (better.voiced) return better; }
        }
        return g;
    }
    // Adds `now` to the sound. Its fades meet the ones of its neighbours.
    void write (const Take& take, const Grain& after)
    {
        if (now.gain <= 0.0f || ! now.alive) return;
        const double left = ! was.alive ? 0.0 : was.voiced && now.voiced ? now.half : now.at - was.at, right = now.voiced && after.voiced ? now.half : after.at - now.at, speed = (now.voiced ? now.speed : 1.0f) * take.rate / sr;
        const juce::int64 from = (juce::int64) std::ceil (now.at - left), to = (juce::int64) std::floor (now.at + right); const int len = take.length();
        for (juce::int64 i = std::max (from, begin); i <= to; ++i)
        {
            const double d = (double) i - now.at, reach = d < 0.0 ? left : right; const float w = (reach > 0.0 ? 0.5f + 0.5f * (float) std::cos (juce::MathConstants<double>::pi * d / reach) : 1.0f) * now.gain;
            double p = now.from + d * speed; const double whole = std::floor (p + 1.0e-6); const int a = (int) whole; const float f = std::max (0.0f, (float) (p - whole)); if (a < 1 || a + 2 >= len) { if (a < 0 || a >= len) continue; for (int c = 0; c < 2; ++c) ring[c][(size_t) (i & (kRing - 1))] += take.audio[c][(size_t) a] * w; continue; }
            for (int c = 0; c < 2; ++c)
            {
                const float* x = take.audio[c].data() + a; const float y = f < 1.0e-4f ? x[0] : x[0] + 0.5f * f * (x[1] - x[-1] + f * (2 * x[-1] - 5 * x[0] + 4 * x[1] - x[2] + f * (3 * (x[0] - x[1]) + x[2] - x[-1])));
                ring[c][(size_t) (i & (kRing - 1))] += y * w;
            }
        }
    }
    double sr = 48000.0, slip = 0.0; juce::int64 begin = 0, next = 0; int hint = 0; bool going = false; Grain was, now; std::vector<float> ring[2];
};
} // namespace msg::notes
