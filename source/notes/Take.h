#pragma once
#include "fx/Parts.h"

// A recording of one voice, and the notes found in it. Used by Note Surgeon.
namespace msg::notes
{
constexpr double kFrame = 0.005;     // seconds between two looks at the pitch

struct Range { double from = 0.0, to = 0.0; };       // seconds

// The recording. It never changes once it is made.
struct Take
{
    double rate = 48000.0;
    std::vector<float> audio[2];
    std::vector<Range> ranges;       // the parts that were recorded
    std::vector<float> pitch;        // one MIDI note per frame, 0 where there is no clear note
    std::vector<float> loud;         // 0 to 1, one per frame
    std::vector<double> marks;       // where each cycle of the voice starts, in samples

    int length() const { return (int) audio[0].size(); }
    double seconds() const { return length() / rate; }
    int frames() const { return (int) pitch.size(); }
    int frameAt (double s) const { return juce::jlimit (0, std::max (0, frames() - 1), (int) std::lround (s / kFrame)); }
    // The cycle closest to a place in the recording, or -1 when there is none nearby.
    int markNear (double sample, double within) const
    {
        const auto it = std::lower_bound (marks.begin(), marks.end(), sample);
        int k = (int) (it - marks.begin());
        if (k > 0 && (k == (int) marks.size() || sample - marks[(size_t) k - 1] < marks[(size_t) k] - sample)) --k;
        return k < (int) marks.size() && std::abs (marks[(size_t) k] - sample) <= within ? k : -1;
    }
};

// A knob that was never touched has exactly its first value.
inline bool isExactly (double a, double b) { return ! (a < b) && ! (a > b); }

// One note. The first group is what was sung, the rest is what you changed.
struct Note
{
    double s0 = 0.0, s1 = 0.0;       // where it is in the recording, seconds
    float found = 60.0f;             // the pitch that was sung

    double o0 = 0.0, o1 = 0.0;       // where it plays
    float pitch = 0.0f;              // the pitch you gave it. 0 means Fix decides.
    float wobble = 1.0f, drift = 1.0f;
    float size = 0.0f, gain = 0.0f;  // semitones, dB
    float bendIn = 0.0f, bendOut = 0.0f;
    int stutter = 1;
    bool mute = false;

    void reset() { const auto a = s0, b = s1; const float f = found; *this = {}; s0 = o0 = a; s1 = o1 = b; found = f; }
    bool changed() const { return pitch > 0.0f || ! isExactly (wobble, 1) || ! isExactly (drift, 1) || ! isExactly (size, 0) || ! isExactly (gain, 0) || ! isExactly (bendIn, 0) || ! isExactly (bendOut, 0) || stutter > 1 || mute || std::abs (o0 - s0) > 1.0e-6 || std::abs (o1 - s1) > 1.0e-6; }
};

inline float smoothStep (float x) { x = juce::jlimit (0.0f, 1.0f, x); return x * x * (3.0f - 2.0f * x); }
constexpr double kTouching = 0.025;         // notes closer than this are sung in one breath
constexpr double kNaturalGlide = 0.03;      // half of a normal slide between two notes

//==============================================================================
// Follows the pitch of a whole recording. It looks at every moment more than once, so it is steadier than a live tuner.
class PitchTrack
{
public:
    static std::vector<float> follow (const std::vector<float>& mono, double rate)      // mono at about 24 kHz
    {
        constexpr int kSize = 2048, kOrder = 11; const int longest = (int) (rate / 62.0), shortest = std::max (4, (int) (rate / 1150.0)), window = (int) (rate * 0.030);
        const int frames = (int) (mono.size() / rate / kFrame) + 1;
        juce::dsp::FFT fft (kOrder);
        std::vector<juce::dsp::Complex<float>> a (kSize), b (kSize), A (kSize), B (kSize);
        std::vector<float> d ((size_t) longest + 2), e ((size_t) longest + 2);
        struct Option { float lag, cost; };
        constexpr int kBest = 7;
        std::vector<std::array<Option, kBest>> options ((size_t) frames); std::vector<std::array<int, kBest>> from ((size_t) frames);
        std::array<float, kBest> before {}; bool first = true;
        auto at = [&] (int i) { return i >= 0 && i < (int) mono.size() ? mono[(size_t) i] : 0.0f; };
        for (int f = 0; f < frames; ++f)
        {
            const int start = (int) std::lround (f * kFrame * rate) - (window + (int) (rate / 250.0)) / 2;
            double power = 0.0;
            for (int i = 0; i < kSize; ++i) { const float x = i < window + longest + 2 ? at (start + i) : 0.0f; b[(size_t) i] = { x, 0.0f }; a[(size_t) i] = { i < window ? x : 0.0f, 0.0f }; if (i < window) power += x * x; }
            auto& opt = options[(size_t) f]; for (auto& o : opt) o = { 0.0f, 9.0f };
            opt[0] = { 0.0f, 0.5f };         // the first choice is always "no note"
            int count = 1;
            if (power / window > 2.0e-6)
            {
                fft.perform (a.data(), A.data(), false); fft.perform (b.data(), B.data(), false);
                for (int i = 0; i < kSize; ++i) A[(size_t) i] = std::conj (A[(size_t) i]) * B[(size_t) i];
                fft.perform (A.data(), a.data(), true);
                double energy = power, sum = 0.0; d[0] = 1.0f;
                for (int k = 1; k <= longest + 1; ++k)
                {
                    const float out = at (start + k - 1), in = at (start + k + window - 1); energy += in * in - out * out;
                    const double diff = std::max (0.0, power + energy - 2.0 * a[(size_t) k].real()); sum += diff; d[(size_t) k] = (float) (sum > 1.0e-12 ? diff * k / sum : 1.0);
                }
                for (int k = shortest; k <= longest; ++k)
                    if (d[(size_t) k] < 0.8f && d[(size_t) k] <= d[(size_t) k - 1] && d[(size_t) k] < d[(size_t) k + 1])
                    {
                        const float l = d[(size_t) k - 1], m = d[(size_t) k], r = d[(size_t) k + 1], bend = l - 2.0f * m + r, off = bend > 1.0e-9f ? juce::jlimit (-0.5f, 0.5f, 0.5f * (l - r) / bend) : 0.0f;
                        // The root makes small faults count, so a loud overtone does not win over the real note.
                        const Option o { (float) k + off, 0.6f * std::sqrt (std::max (0.0f, m - 0.25f * (l - r) * off) + 0.01f) + 0.02f * std::log2 ((float) k / (float) shortest) };
                        if (count < kBest) opt[(size_t) count++] = o;
                        else { int worst = 1; for (int q = 2; q < kBest; ++q) if (opt[(size_t) q].cost > opt[(size_t) worst].cost) worst = q; if (o.cost < opt[(size_t) worst].cost) opt[(size_t) worst] = o; }
                    }
            }
            else opt[0].cost = 0.0f;
            // Pick the smoothest road through all the choices.
            std::array<float, kBest> total {};
            for (int q = 0; q < kBest; ++q)
            {
                float best = 1.0e9f; int who = 0;
                for (int p = 0; p < kBest && ! first; ++p)
                {
                    const auto& was = options[(size_t) f - 1][(size_t) p]; const float jump = (q == 0) != (p == 0) ? 0.25f : q == 0 ? 0.0f : was.lag > 0.0f && opt[(size_t) q].lag > 0.0f ? 1.6f * std::abs (std::log2 (opt[(size_t) q].lag / was.lag)) : 9.0f;
                    if (before[(size_t) p] + jump < best) { best = before[(size_t) p] + jump; who = p; }
                }
                total[(size_t) q] = (first ? 0.0f : best) + opt[(size_t) q].cost; from[(size_t) f][(size_t) q] = who;
            }
            const float low = *std::min_element (total.begin(), total.end()); for (auto& t : total) t -= low;
            before = total; first = false;
        }
        std::vector<float> out ((size_t) frames, 0.0f);
        int q = (int) (std::min_element (before.begin(), before.end()) - before.begin());
        for (int f = frames - 1; f >= 0; --f) { const float lag = options[(size_t) f][(size_t) q].lag; if (q > 0 && lag > 0.0f) out[(size_t) f] = 69.0f + 12.0f * std::log2 ((float) rate / lag / 440.0f); q = from[(size_t) f][(size_t) q]; }
        // Very short blips are not notes, and very short holes are not gaps.
        auto runs = [&] (bool sung, int shorterThan, auto&& act) { for (int s = 0; s < frames;) { int e2 = s; while (e2 < frames && (out[(size_t) e2] > 0.0f) == sung) ++e2; if (e2 == s) { ++s; continue; } if (e2 - s < shorterThan) act (s, e2); s = e2; } };
        runs (false, 4, [&] (int s, int t) { if (s > 0 && t < frames && std::abs (out[(size_t) s - 1] - out[(size_t) t]) < 2.0f) for (int k = s; k < t; ++k) out[(size_t) k] = lerpF (out[(size_t) s - 1], out[(size_t) t], (float) (k - s + 1) / (float) (t - s + 1)); });
        runs (true, 6, [&] (int s, int t) { std::fill (out.begin() + s, out.begin() + t, 0.0f); });
        return out;
    }

    // Marks one spot in every cycle, always at the same place in the wave.
    static std::vector<double> cycles (const std::vector<float>& mono, double rate, const std::vector<float>& pitch, double scale)
    {
        std::vector<double> out; const int frames = (int) pitch.size(), size = (int) mono.size();
        auto at = [&] (int i) { return i >= 0 && i < size ? mono[(size_t) i] : 0.0f; };
        auto period = [&] (double s) { const float p = pitch[(size_t) juce::jlimit (0, frames - 1, (int) std::lround (s / rate / kFrame))]; return p > 0.0f ? rate / msg::fx::noteToHz (p) : 0.0; };
        for (int s = 0; s < frames;)
        {
            if (pitch[(size_t) s] <= 0.0f) { ++s; continue; }
            int e = s; while (e < frames && pitch[(size_t) e] > 0.0f) ++e;
            const double first = s * kFrame * rate, last = std::min ((double) size, e * kFrame * rate);
            // Start at the tallest peak and walk both ways.
            int top = (int) first; float tall = 0.0f; for (int i = (int) first; i < (int) last; ++i) if (std::abs (at (i)) > tall) { tall = std::abs (at (i)); top = i; }
            std::vector<double> left, right;
            for (int way : { 1, -1 })
            {
                double m = top;
                for (;;)
                {
                    const double p = period (m); if (p < 3.0) break;
                    const double guess = m + way * p; if (guess < first - p * 0.3 || guess > last + p * 0.3) break;
                    const int reach = std::max (1, (int) (p * 0.18)), half = (int) (p * 0.75), c = (int) std::lround (m), g = (int) std::lround (guess);
                    float best = -2.0f; int off = 0; std::array<float, 256> score {};
                    for (int o = -std::min (reach, 126); o <= std::min (reach, 126); ++o)
                    {
                        float xy = 0.0f, yy = 1.0e-9f; for (int i = -half; i <= half; ++i) { const float y = at (g + o + i); xy += at (c + i) * y; yy += y * y; }
                        const float q = xy / std::sqrt (yy); score[(size_t) (o + 127)] = q; if (q > best || o == -std::min (reach, 126)) { best = q; off = o; }
                    }
                    double fine = off; if (std::abs (off) < std::min (reach, 126)) { const float a = score[(size_t) (off + 126)], b = score[(size_t) (off + 127)], d = score[(size_t) (off + 128)], bend = a - 2.0f * b + d; if (bend < -1.0e-9f) fine += 0.5 * (a - d) / bend; }
                    // The next mark keeps the part of a step that rounding threw away.
                    m = g + fine + (m - c); (way > 0 ? right : left).push_back (m);
                }
            }
            for (auto it = left.rbegin(); it != left.rend(); ++it) out.push_back (*it * scale);
            out.push_back (top * scale); for (auto m : right) out.push_back (m * scale);
            s = e;
        }
        std::sort (out.begin(), out.end()); return out;
    }
private:
    static float lerpF (float a, float b, float t) { return a + (b - a) * t; }
};

// Listens to the recording: pitch, loudness and cycles. Slow, so call it away from the sound thread.
inline void study (Take& t)
{
    const int every = std::max (1, (int) std::lround (t.rate / 24000.0)), n = t.length(); const double inner = t.rate / every;
    std::vector<float> mono ((size_t) (n / every + 1), 0.0f);
    // The filter runs forwards and backwards, so nothing moves in time.
    std::vector<float> full ((size_t) n); for (int i = 0; i < n; ++i) full[(size_t) i] = 0.5f * (t.audio[0][(size_t) i] + t.audio[1][(size_t) i]);
    const int frames = (int) (n / t.rate / kFrame) + 1; t.loud.assign ((size_t) frames, 0.0f); const int span = (int) (t.rate * kFrame);
    for (int f = 0; f < frames; ++f) { double s = 1.0e-12; int c = 0; for (int i = std::max (0, f * span - span); i < std::min (n, f * span + span); ++i) { s += full[(size_t) i] * full[(size_t) i]; ++c; } t.loud[(size_t) f] = (float) std::sqrt (s / std::max (1, c)); }
    for (int pass = 0; pass < 2; ++pass) { msg::fx::Filter lp, hp; lp.set (t.rate, 3500.0f); hp.set (t.rate, 45.0f); for (int i = 0; i < n; ++i) { auto& x = full[(size_t) (pass == 0 ? i : n - 1 - i)]; x = hp.highpass (lp.lowpass (x)); } }
    for (int i = 0; i < n; i += every) mono[(size_t) (i / every)] = full[(size_t) i];
    t.pitch = PitchTrack::follow (mono, inner); t.pitch.resize ((size_t) frames, 0.0f);
    t.marks = PitchTrack::cycles (mono, inner, t.pitch, (double) every);
}

//==============================================================================
inline float middlePitch (const Take& t, int a, int b)        // the pitch you hear as the note
{
    std::vector<std::pair<float, float>> p; float all = 0.0f; const int skip = std::min (6, (b - a) / 5);
    for (int f = a + skip; f < b - skip; ++f) if (t.pitch[(size_t) f] > 0.0f) { p.push_back ({ t.pitch[(size_t) f], t.loud[(size_t) f] + 1.0e-6f }); all += p.back().second; }
    if (p.empty()) return 0.0f;
    std::sort (p.begin(), p.end()); float low = 0.0f, sum = 0.0f, weight = 0.0f;
    // The average of the middle part, so slides at the ends do not count.
    for (auto& [note, w] : p) { const float mid = (low + 0.5f * w) / all; low += w; if (mid > 0.2f && mid < 0.8f) { sum += note * w; weight += w; } }
    return weight > 0.0f ? sum / weight : p[p.size() / 2].first;
}

// Cuts the recording into notes.
inline std::vector<Note> findNotes (const Take& t, double from = 0.0, double to = 1.0e9)
{
    std::vector<Note> out; const int frames = t.frames();
    std::vector<float> level ((size_t) frames); for (int f = 0; f < frames; ++f) { float s = 0.0f; int c = 0; for (int k = std::max (0, f - 2); k <= std::min (frames - 1, f + 2); ++k, ++c) s += t.loud[(size_t) k]; level[(size_t) f] = 20.0f * std::log10 (s / (float) c + 1.0e-6f); }
    for (int s = 0; s < frames;)
    {
        if (t.pitch[(size_t) s] <= 0.0f) { ++s; continue; }
        int e = s; float lo = 200.0f, hi = 0.0f; while (e < frames && t.pitch[(size_t) e] > 0.0f) { lo = std::min (lo, t.pitch[(size_t) e]); hi = std::max (hi, t.pitch[(size_t) e]); ++e; }
        // The steadiest line of half steps through this breath. Vibrato stays one note, a real step becomes two.
        const int n = e - s, base = (int) std::floor (lo * 2.0f), states = (int) std::ceil (hi * 2.0f) - base + 1; constexpr float kStep = 16.0f;
        std::vector<float> cost ((size_t) states, 0.0f); std::vector<int> back ((size_t) (n * states));
        for (int f = 0; f < n; ++f)
        {
            const int low = (int) (std::min_element (cost.begin(), cost.end()) - cost.begin()); const float jump = cost[(size_t) low] + kStep, p = t.pitch[(size_t) (s + f)];
            for (int q = 0; q < states; ++q) { const bool stay = f == 0 || cost[(size_t) q] <= jump; back[(size_t) (f * states + q)] = stay ? q : low; cost[(size_t) q] = (stay ? cost[(size_t) q] : jump) + std::min (2.0f, std::abs (p - 0.5f * (float) (base + q))); }
        }
        std::vector<int> line ((size_t) n); int q = (int) (std::min_element (cost.begin(), cost.end()) - cost.begin()); for (int f = n - 1; f >= 0; --f) { line[(size_t) f] = q; q = back[(size_t) (f * states + q)]; }
        std::vector<std::pair<int, int>> parts; for (int f = 0; f < n;) { int g = f; while (g < n && line[(size_t) g] == line[(size_t) f]) ++g; parts.push_back ({ s + f, s + g }); f = g; }
        // A dip in loudness is a new word on the same note.
        std::vector<std::pair<int, int>> cut;
        for (auto [a, b] : parts)
        {
            int start = a;
            for (int f = a + 10; f < b - 10; ++f)
            {
                bool lowest = true; for (int k = -8; k <= 8 && lowest; ++k) lowest = level[(size_t) (f + k)] >= level[(size_t) f]; if (! lowest || f - start < 12) continue;
                float l = -200.0f, r = -200.0f; for (int k = std::max (start, f - 30); k < f; ++k) l = std::max (l, level[(size_t) k]); for (int k = f; k < std::min (b, f + 30); ++k) r = std::max (r, level[(size_t) k]);
                if (std::min (l, r) > level[(size_t) f] + 7.0f) { cut.push_back ({ start, f }); start = f; }
            }
            cut.push_back ({ start, b });
        }
        // Tiny pieces join the neighbour that is closest in pitch.
        for (bool again = true; again && cut.size() > 1;)
        {
            again = false;
            for (size_t k = 0; k < cut.size() && ! again; ++k)
            {
                const float me = middlePitch (t, cut[k].first, cut[k].second); auto gap = [&] (size_t o) { return std::abs (middlePitch (t, cut[o].first, cut[o].second) - me); };
                const bool tiny = cut[k].second - cut[k].first < 11; const float before = k > 0 ? gap (k - 1) : 99.0f, after = k + 1 < cut.size() ? gap (k + 1) : 99.0f;
                bool same = false; if (! tiny && after < 0.45f) { const int m = cut[k].second; float l = -200.0f, r = -200.0f; for (int i = std::max (cut[k].first, m - 30); i < m; ++i) l = std::max (l, level[(size_t) i]); for (int i = m; i < std::min (cut[k + 1].second, m + 30); ++i) r = std::max (r, level[(size_t) i]); same = std::min (l, r) < level[(size_t) m] + 7.0f; }
                if (tiny || same) { if (same || after <= before) { cut[k + 1].first = cut[k].first; cut.erase (cut.begin() + (long) k); } else { cut[k - 1].second = cut[k].second; cut.erase (cut.begin() + (long) k); } again = true; }
            }
        }
        for (auto [a, b] : cut) if (b - a >= 8) { Note x; x.s0 = x.o0 = a * kFrame; x.s1 = x.o1 = std::min (t.seconds(), b * kFrame); x.found = middlePitch (t, a, b); if (x.found > 0.0f && x.s0 >= from - 1.0e-9 && x.s0 < to) out.push_back (x); }
        s = e;
    }
    return out;
}

// How the voice moves around the middle of each note: slow drift and fast wobble. Two numbers for every frame.
struct Curves { std::vector<float> drift, wobble, sung; };

inline std::shared_ptr<const Curves> makeCurves (const Take& t, const std::vector<Note>& notes)
{
    auto c = std::make_shared<Curves>(); const auto n = (size_t) t.frames(); c->drift.assign (n, 0.0f); c->wobble.assign (n, 0.0f); c->sung.assign (n, 0.0f);
    for (size_t k = 0; k < notes.size(); ++k)
    {
        const auto& x = notes[k]; const int a = t.frameAt (x.s0), b = std::max (a + 1, t.frameAt (x.s1));
        std::vector<float> dev ((size_t) (b - a + 1)); float last = 0.0f;
        for (int f = a; f <= b; ++f) { if (f < (int) n && t.pitch[(size_t) f] > 0.0f) { last = t.pitch[(size_t) f]; } dev[(size_t) (f - a)] = last; }
        for (int f = b - a; f >= 0; --f) { if (dev[(size_t) f] > 0.0f) last = dev[(size_t) f]; else dev[(size_t) f] = last > 0.0f ? last : x.found; }
        for (int f = a; f <= std::min (b, (int) n - 1); ++f) c->sung[(size_t) f] = dev[(size_t) (f - a)];
        for (int f = a; f <= b; ++f)
        {
            const double s = f * kFrame; float line = x.found; const double w = std::min (kNaturalGlide, 0.45 * (x.s1 - x.s0));
            if (k > 0 && x.s0 - notes[k - 1].s1 < kTouching && s - x.s0 < w) line = msg::fx::lerp (notes[k - 1].found, x.found, smoothStep (0.5f + 0.5f * (float) ((s - x.s0) / w)));
            if (k + 1 < notes.size() && notes[k + 1].s0 - x.s1 < kTouching && x.s1 - s < w) line = msg::fx::lerp (notes[k + 1].found, x.found, smoothStep (0.5f + 0.5f * (float) ((x.s1 - s) / w)));
            dev[(size_t) (f - a)] -= line;
        }
        const int half = 18;       // one slow vibrato cycle
        for (int f = 0; f <= b - a; ++f)
        {
            const int h = std::min ({ half, f, b - a - f }); float sum = 0.0f; for (int q = f - h; q <= f + h; ++q) sum += dev[(size_t) q];
            // Near the ends there is less to look at, so the last full answer is used.
            const float slow = sum / (float) (2 * h + 1); if (a + f < (int) n) { c->drift[(size_t) (a + f)] = slow; c->wobble[(size_t) (a + f)] = dev[(size_t) f] - slow; }
        }
    }
    return c;
}

// The key that fits the notes best: 0 to 11 is C to B, plus 12 for minor. -1 when there is too little to go on.
inline int guessKey (const std::vector<Note>& notes)
{
    static const float major[] = { 6.35f, 2.23f, 3.48f, 2.33f, 4.38f, 4.09f, 2.52f, 5.19f, 2.39f, 3.66f, 2.29f, 2.88f }, minor[] = { 6.33f, 2.68f, 3.52f, 5.38f, 2.60f, 3.53f, 2.54f, 4.75f, 3.98f, 2.69f, 3.34f, 3.17f };
    float held[12] {}, total = 0.0f; for (auto& n : notes) { const float len = (float) std::min (1.0, n.s1 - n.s0); held[(((int) std::lround (n.found)) % 12 + 12) % 12] += len; total += len; }
    if (notes.size() < 4) return -1;
    int best = -1; float top = -9.0f; for (int k = 0; k < 24; ++k) { const float* p = k < 12 ? major : minor; float mp = 0, mh = total / 12.0f, xy = 0, xx = 1.0e-9f, yy = 1.0e-9f; for (int i = 0; i < 12; ++i) mp += p[i] / 12.0f; for (int i = 0; i < 12; ++i) { const float a = p[i] - mp, b = held[(i + k) % 12] - mh; xy += a * b; xx += a * a; yy += b * b; } const float s = xy / std::sqrt (xx * yy); if (s > top) { top = s; best = k; } }
    return best;
}
} // namespace msg::notes
