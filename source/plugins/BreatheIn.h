#pragma once
#include "fx/More.h"

namespace msg::fx
{
// Reverse reverb: a ghost of the word swells up before you sing it.
class BreatheIn : public Engine
{
public:
    enum { ghost, length, shape, tone, thin, first, wide, duck, me };

    static const Info& info()
    {
        static const Info i {
            "Breathe In", "A ghost of every word swells up before you sing it. It has to look one second ahead, so use it on recorded sound, not while you record.",
            {
                { "ghost", "Ghost", "How loud the swell is.", 0, 100, 60, "%" },
                { "length", "Length", "How long before the word it starts.", 10, 100, 70 },
                { "shape", "Rush", "Left grows slowly and evenly. Right rushes in at the end.", 0, 100, 45 },
                { "tone", "Bright", "Dark smoke or bright air.", 0, 100, 60 },
                { "thin", "Remove low", "Takes the mud out of the swell.", 20, 1000, 220, "Hz" },
                { "first", "Only first bit", "Only the start of each word makes a ghost, so long words stay clean.", 0, 100, 50 },
                { "wide", "Wide", "Middle, or all around you.", 0, 100, 85 },
                { "duck", "Vanish", "The ghost disappears when the word starts.", 0, 100, 60 },
                { "me", "Your sound", "How loud the normal sound is.", 0, 100, 100, "%" },
            },
            {
                { "Ghost Intro", "A soft swell before every word.", {} },
                { "Horror Film", "Dark and long.", { { "ghost", 90 }, { "length", 100 }, { "tone", 15 }, { "shape", 20 }, { "thin", 60 } } },
                { "Quick Gasp", "Short and bright.", { { "length", 28 }, { "tone", 95 }, { "shape", 60 }, { "thin", 500 } } },
                { "Only Ghosts", "The words are gone.", { { "me", 0 }, { "ghost", 100 }, { "first", 0 }, { "duck", 0 } } },
                { "Snare Suck", "Put this on drums.", { { "length", 45 }, { "shape", 80 }, { "ghost", 85 }, { "duck", 100 }, { "first", 90 }, { "thin", 300 } } },
            }, { "Controls" }, false, 0 };
        return i;
    }

    void prepare (double rate) override
    {
        order = rate > 120000.0 ? 13 : rate > 60000.0 ? 12 : 11; size = 1 << order; hop = size / 2; parts = (int) std::ceil (rate * kSeconds / hop); fft = std::make_unique<juce::dsp::FFT> (order);
        for (int c = 0; c < 2; ++c) { past[c].assign ((size_t) parts, std::vector<Cplx> ((size_t) hop + 1)); shape_[c].assign ((size_t) parts, std::vector<Cplx> ((size_t) hop + 1)); in[c].assign ((size_t) size, 0.0f); out[c].assign ((size_t) hop, 0.0f); dry[c].prepare (latency() + 64); hp[c].reset(); }
        work.assign ((size_t) size * 2, 0.0f); sum.assign ((size_t) hop + 1, {}); pos = 0; head = 0; next = 0; for (auto& m : made) m = -1.0f; fresh = 0; finder.prepare (rate); gate = 0; loud.setup (rate, 3.0f, 160.0f); loud.reset(); low = true; since = 0;
    }
    int latency() const override { return parts * hop + hop; }

    void process (float* l, float* r, int n, const float* v, const Transport&) override
    {
        const float want[4] = { v[length], v[shape], v[tone], v[thin] }; for (int k = 0; k < 4; ++k) if (std::abs (want[k] - made[k]) > 0.05f) { std::copy (want, want + 4, made); fresh = 0; break; }
        const float g = v[ghost] / 100.0f, w = v[wide] / 100.0f, only = v[first] / 100.0f, dk = v[duck] / 100.0f, mine = v[me] / 100.0f; const int late = latency(); const float fade = fallFor (sr, 0.11);
        for (int i = 0; i < n; ++i)
        {
            const float x = 0.5f * (l[i] + r[i]); if (finder.process (x, 0.6f, 120.0f)) gate = 1.0f; const float e0 = std::abs (x); if (low && e0 > 0.02f) { gate = 1.0f; low = false; since = 0; } if (e0 < 0.004f) { if (++since > (int) (sr * 0.08)) low = true; } else since = 0;
            gate *= fade; const float feed = lerp (1.0f, std::min (1.0f, gate * 1.6f), only); in[0][(size_t) (hop + pos)] = l[i] * feed; in[1][(size_t) (hop + pos)] = r[i] * feed;
            dry[0].push (l[i]); dry[1].push (r[i]); const float a = dry[0].at (late), b = dry[1].at (late); hp[0].set (sr, 20.0f); const float hush = 1.0f - dk * std::min (1.0f, loud.process (std::max (std::abs (a), std::abs (b))) * 9.0f);
            float p = out[0][(size_t) pos], q = out[1][(size_t) pos]; const float m = 0.5f * (p + q), s = 0.5f * (p - q) * w; p = m + s; q = m - s; l[i] = softCeiling (a * mine + p * g * hush); r[i] = softCeiling (b * mine + q * g * hush);
            if (++pos >= hop) { pos = 0; turn(); }
        }
    }
private:
    using Cplx = std::complex<float>; static constexpr double kSeconds = 1.0;
    void forward (const float* x, std::vector<Cplx>& to) { std::copy (x, x + size, work.begin()); std::fill (work.begin() + size, work.end(), 0.0f); fft->performRealOnlyForwardTransform (work.data(), true); std::copy_n (reinterpret_cast<Cplx*> (work.data()), to.size(), to.begin()); }
    // The swell itself: noise that grows until the word starts. One piece is made each time, so turning a knob never stalls.
    void makePart (int k)
    {
        const float secs = (float) kSeconds * made[0] / 100.0f, dark = std::pow (made[2] / 100.0f, 0.8f), rush = 1.5f + 7.0f * made[1] / 100.0f; float norm = 0.55f / std::sqrt ((float) sr * secs / (2.0f * rush)); norm *= 1.0f + 0.9f * (1.0f - dark);
        std::vector<Cplx>* to[2] = { &shape_[0][(size_t) k], &shape_[1][(size_t) k] };
        for (int c = 0; c < 2; ++c)
        {
            Noise z; z.seed = (juce::uint32) (k * 7919 + c * 104729 + 77); for (int q = 0; q < 8; ++q) z.next(); Filter lp, hi; lp.set (sr, 700.0f * std::pow (22.0f, dark), 0.6f); hi.set (sr, made[3]);
            std::array<float, 8192>& t = temp; std::fill (t.begin(), t.begin() + size, 0.0f); const int all = parts * hop;
            for (int i = -256; i < hop; ++i) { const float ago = (float) (all - (k * hop + i)) / (float) sr, u = 1.0f - ago / secs; const float x = lp.lowpass (hi.highpass (z.next())); if (i >= 0 && u > 0.0f) t[(size_t) i] = x * std::exp (rush * (u - 1.0f)) * clamp01 (u * 8.0f) * clamp01 (ago * 250.0f) * norm; }
            forward (t.data(), *to[c]);
        }
    }
    void turn()
    {
        for (int q = 0; q < (primed ? 3 : parts) && fresh < parts; ++q) makePart (fresh++);
        primed = true; head = (head + parts - 1) % parts;
        for (int c = 0; c < 2; ++c)
        {
            forward (in[c].data(), past[c][(size_t) head]); std::copy (in[c].begin() + hop, in[c].end(), in[c].begin()); std::fill (sum.begin(), sum.end(), Cplx {});
            for (int k = 0; k < parts; ++k) { const auto *a = past[c][(size_t) ((head + k) % parts)].data(), *b = shape_[c][(size_t) k].data(); auto* s = sum.data(); for (int f = 0; f <= hop; ++f) s[f] += a[f] * b[f]; }
            auto* z = reinterpret_cast<Cplx*> (work.data()); std::copy (sum.begin(), sum.end(), z); for (int f = hop + 1; f < size; ++f) z[f] = std::conj (z[size - f]); fft->performRealOnlyInverseTransform (work.data()); std::copy (work.begin() + hop, work.begin() + size, out[c].begin());
        }
    }
    std::unique_ptr<juce::dsp::FFT> fft; std::vector<std::vector<Cplx>> past[2], shape_[2]; std::vector<Cplx> sum; std::vector<float> in[2], out[2], work; std::array<float, 8192> temp {}; Delay dry[2]; Filter hp[2]; HitFinder finder; Envelope loud; int order = 11, size = 2048, hop = 1024, parts = 47, pos = 0, head = 0, next = 0, fresh = 0, since = 0; float made[4] {}, gate = 0; bool low = true, primed = false;
};
} // namespace msg::fx
