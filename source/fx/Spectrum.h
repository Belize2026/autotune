#pragma once
#include "fx/Tools.h"
#include <complex>

namespace msg::fx
{
// Takes stereo sound apart into frequencies, lets you change them, and puts it back together.
class SpectrumBox
{
public:
    using Bins = std::vector<std::complex<float>>;

    void prepare (double sampleRate, int overlapFactor)
    {
        const int order = sampleRate > 100000.0 ? 13 : sampleRate > 50000.0 ? 12 : 11;
        fft = std::make_unique<juce::dsp::FFT> (order);
        size = 1 << order; hop = size / overlapFactor; pos = 0; filled = 0;
        window.resize ((size_t) size);
        for (int i = 0; i < size; ++i) window[(size_t) i] = 0.5f - 0.5f * std::cos (kTau * (float) i / (float) size);
        scale = 1.0f / (0.375f * (float) overlapFactor);
        for (int c = 0; c < 2; ++c)
        {
            in[c].assign ((size_t) size, 0.0f); out[c].assign ((size_t) size, 0.0f);
            work[c].assign ((size_t) size * 2, 0.0f); bins[c].assign ((size_t) size / 2 + 1, {});
        }
    }
    int latency() const { return size; }

    // change (left, right) is called once per hop with both spectra.
    template <typename Change> void process (float* l, float* r, int n, Change&& change)
    {
        float* io[2] = { l, r };
        for (int i = 0; i < n; ++i)
        {
            for (int c = 0; c < 2; ++c)
            {
                in[c][(size_t) pos] = io[c][i];
                io[c][i] = out[c][(size_t) pos];
                out[c][(size_t) pos] = 0.0f;
            }
            pos = (pos + 1) & (size - 1);
            if (++filled >= hop) { filled = 0; frame (change); }
        }
    }

    int size = 2048, hop = 512;

private:
    template <typename Change> void frame (Change& change)
    {
        for (int c = 0; c < 2; ++c)
        {
            for (int i = 0; i < size; ++i) work[c][(size_t) i] = in[c][(size_t) ((pos + i) & (size - 1))] * window[(size_t) i];
            std::fill (work[c].begin() + size, work[c].end(), 0.0f);
            fft->performRealOnlyForwardTransform (work[c].data(), true);
            std::copy_n (reinterpret_cast<std::complex<float>*> (work[c].data()), bins[c].size(), bins[c].begin());
        }
        change (bins[0], bins[1]);
        for (int c = 0; c < 2; ++c)
        {
            auto* z = reinterpret_cast<std::complex<float>*> (work[c].data());
            std::copy (bins[c].begin(), bins[c].end(), z);
            z[0] = z[0].real(); z[size / 2] = z[size / 2].real();
            for (int b = size / 2 + 1; b < size; ++b) z[b] = std::conj (z[size - b]);
            fft->performRealOnlyInverseTransform (work[c].data());
            for (int i = 0; i < size; ++i) out[c][(size_t) ((pos + i) & (size - 1))] += work[c][(size_t) i] * window[(size_t) i] * scale;
        }
    }

    std::unique_ptr<juce::dsp::FFT> fft;
    std::vector<float> window, in[2], out[2], work[2];
    Bins bins[2];
    int pos = 0, filled = 0;
    float scale = 1.0f;
};

// Changes the pitch of a whole song or chord, keeping left and right lined up.
// It moves each peak in the spectrum as one piece, so chords stay clean.
class SongShifter
{
public:
    void prepare (const SpectrumBox& box)
    {
        const auto n = (size_t) box.size / 2 + 1;
        for (auto* v : { &lastPhase, &outPhase, &nextPhase, &env, &level, &lastLevel, &owner }) v->assign (n, 0.0f);
        for (auto& t : temp) t.assign (n, {});
        peaks.reserve (n);
    }

    // ratio changes the pitch. size changes how big the voice or instrument sounds (1 keeps it natural).
    void process (SpectrumBox::Bins& l, SpectrumBox::Bins& r, const SpectrumBox& box, float ratio, float bodySize, bool keepBody)
    {
        const int n = (int) l.size();
        const float perBin = kTau * (float) box.hop / (float) box.size;
        float rise = 0.0f, total = 1.0e-9f;
        for (int b = 0; b < n; ++b)
        {
            const float m = std::sqrt (std::norm (l[(size_t) b]) + std::norm (r[(size_t) b]));
            rise += std::max (0.0f, m - lastLevel[(size_t) b]); total += m;
            lastLevel[(size_t) b] = level[(size_t) b] = m;
        }
        const bool hit = rise > total * 0.62f;   // a drum or a new note: start the phases afresh so it stays sharp

        if (keepBody)
        {
            // A smooth outline of the spectrum: the "body" of the sound.
            const int w = std::max (3, box.size / 160);
            float sum = 0.0f;
            for (int b = 0; b < w; ++b) sum += level[(size_t) b];
            for (int b = 0; b < n; ++b)
            {
                env[(size_t) b] = sum / (float) (std::min (n, b + w) - std::max (0, b - w)) + 1.0e-6f;
                if (b + w < n) sum += level[(size_t) (b + w)];
                if (b - w >= 0) sum -= level[(size_t) (b - w)];
            }
        }

        peaks.clear();
        for (int b = 1; b < n - 1; ++b)
        {
            const float m = level[(size_t) b];
            if (m >= level[(size_t) (b - 1)] && m > level[(size_t) (b + 1)]
                && (b < 2 || m >= level[(size_t) (b - 2)]) && (b > n - 3 || m >= level[(size_t) (b + 2)])) peaks.push_back (b);
        }
        for (auto& t : temp) std::fill (t.begin(), t.end(), std::complex<float>{});
        std::fill (nextPhase.begin(), nextPhase.end(), 0.0f);
        std::fill (owner.begin(), owner.end(), 0.0f);
        for (size_t p = 0; p < peaks.size(); ++p)
        {
            const int k = peaks[p];
            const int from = p == 0 ? 0 : (peaks[p - 1] + k) / 2 + 1, to = p + 1 == peaks.size() ? n - 1 : (k + peaks[p + 1]) / 2;
            const auto both = l[(size_t) k] + r[(size_t) k];
            const float phase = std::arg (std::norm (both) > 0.01f * std::norm (l[(size_t) k]) ? both : l[(size_t) k]);
            const float expected = perBin * (float) k;
            float d = phase - lastPhase[(size_t) k] - expected;
            d -= kTau * std::round (d / kTau);
            const float speed = expected + d;                  // how far this peak really turns in one hop
            const int target = juce::roundToInt ((float) k * ratio);
            if (target < 1 || target >= n - 1) continue;
            const float turned = hit ? phase : outPhase[(size_t) target] + speed * ratio;
            const auto rot = std::polar (1.0f, turned - phase);
            for (int b = from; b <= to; ++b)
            {
                const int t = b + target - k;
                if (t < 0 || t >= n) continue;
                float g = 1.0f;
                if (keepBody)
                {
                    const int src = juce::jlimit (0, n - 1, juce::roundToInt ((float) t / bodySize));
                    g = juce::jlimit (0.05f, 12.0f, env[(size_t) src] / env[(size_t) b]);
                }
                temp[0][(size_t) t] += l[(size_t) b] * rot * g;
                temp[1][(size_t) t] += r[(size_t) b] * rot * g;
                // Where two peaks land on the same spot, the louder one decides how it carries on.
                if (level[(size_t) k] > owner[(size_t) t]) { owner[(size_t) t] = level[(size_t) k]; nextPhase[(size_t) t] = turned; }
            }
        }
        for (int b = 0; b < n; ++b)
        {
            const auto s = l[(size_t) b] + r[(size_t) b];
            lastPhase[(size_t) b] = std::arg (std::norm (s) > 0.01f * std::norm (l[(size_t) b]) ? s : l[(size_t) b]);
        }
        for (auto& x : nextPhase) x -= kTau * std::round (x / kTau);
        std::swap (outPhase, nextPhase);
        l.swap (temp[0]); r.swap (temp[1]);
    }

private:
    std::vector<float> lastPhase, outPhase, nextPhase, env, level, lastLevel, owner;
    SpectrumBox::Bins temp[2];
    std::vector<int> peaks;
};
} // namespace msg::fx
