#include "lab/SongFacts.h"
#include <juce_dsp/juce_dsp.h>

namespace msg::lab
{
namespace
{
constexpr double kRate = 44100.0;
constexpr int kHop = 256, kOrder = 10, kFrame = 1 << kOrder;

float mono (const juce::AudioBuffer<float>& b, int i)
{
    float s = 0.0f;
    for (int c = 0; c < b.getNumChannels(); ++c) s += b.getSample (c, i);
    return s / (float) std::max (1, b.getNumChannels());
}

// How much new sound starts in each frame.
void newSound (const juce::AudioBuffer<float>& b, std::vector<float>& all, std::vector<float>& low)
{
    const int n = b.getNumSamples(), frames = std::max (0, (n - kFrame) / kHop + 1);
    all.assign ((size_t) frames, 0.0f); low.assign ((size_t) frames, 0.0f);
    juce::dsp::FFT fft (kOrder);
    std::vector<float> work ((size_t) kFrame * 2), last ((size_t) kFrame / 2, 0.0f);
    juce::dsp::WindowingFunction<float> window ((size_t) kFrame, juce::dsp::WindowingFunction<float>::hann, false);
    for (int f = 0; f < frames; ++f)
    {
        for (int i = 0; i < kFrame; ++i) work[(size_t) i] = mono (b, f * kHop + i);
        std::fill (work.begin() + kFrame, work.end(), 0.0f);
        window.multiplyWithWindowingTable (work.data(), (size_t) kFrame);
        fft.performFrequencyOnlyForwardTransform (work.data(), true);
        for (int k = 1; k < kFrame / 2; ++k)
        {
            const float v = std::log1p (work[(size_t) k] * 2.0f), up = std::max (0.0f, v - last[(size_t) k]);
            last[(size_t) k] = v;
            all[(size_t) f] += up / std::sqrt ((float) k);
            if (k <= 4) low[(size_t) f] += up;
        }
    }
}
// Compares 12 notes with all 24 keys. Time spent outside the key (from share) is a minus.
void judge (const std::array<double, 12>& chroma, double outside, const std::array<double, 12>& share, KeyGuess& out)
{
    static const double maj[12] = { 6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88 }, mn[12] = { 6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17 };
    double mean = 0.0;
    for (double c : chroma) mean += c / 12.0;
    std::array<double, 24> score {};
    for (int m = 0; m < 2; ++m)
        for (int k = 0; k < 12; ++k)
        {
            const double* p = m ? mn : maj;
            double pm = 0.0, dot = 0.0, a = 0.0, c = 0.0;
            for (int i = 0; i < 12; ++i) pm += p[i] / 12.0;
            for (int i = 0; i < 12; ++i) { const double x = chroma[(size_t) ((i + k) % 12)] - mean, y = p[i] - pm; dot += x * y; a += x * x; c += y * y; }
            double wrong = 0.0;
            if (outside > 0.0) for (int i : { 1, 3, 6, 8, 10 }) wrong += share[(size_t) ((i + k + (m ? 3 : 0)) % 12)];
            score[(size_t) (m * 12 + k)] = dot / std::sqrt (a * c + 1.0e-12) - outside * wrong;
        }
    const int best = (int) (std::max_element (score.begin(), score.end()) - score.begin());
    out.ok = true; out.key = best % 12; out.minor = best >= 12;
    // The relative key has the same seven notes, so it is not a wrong answer for an autotune.
    const int twin = out.minor ? (out.key + 3) % 12 : 12 + (out.key + 9) % 12;
    int next = -1;
    for (int k = 0; k < 24; ++k) if (k != best && k != twin && (next < 0 || score[(size_t) k] > score[(size_t) next])) next = k;
    out.nextKey = next % 12; out.nextMinor = next >= 12;
    out.lead = (float) (score[(size_t) best] - score[(size_t) next]);
    out.fit = (float) score[(size_t) best];
}
} // namespace

KeyGuess guessKey (const juce::AudioBuffer<float>& b, double rate)
{
    KeyGuess out;
    static constexpr int order = 13, size = 1 << order;
    const int n = b.getNumSamples();
    if (n < size) return out;
    juce::dsp::FFT fft (order);
    std::vector<float> work ((size_t) size * 2);
    juce::dsp::WindowingFunction<float> window ((size_t) size, juce::dsp::WindowingFunction<float>::hann, false);
    struct Peak { float note, weight; };
    std::vector<Peak> peaks;
    std::complex<double> lean;
    const int hop = std::max (size / 2, n / 1500);
    for (int at = 0; at + size <= n; at += hop)
    {
        for (int i = 0; i < size; ++i) work[(size_t) i] = mono (b, at + i);
        std::fill (work.begin() + size, work.end(), 0.0f);
        window.multiplyWithWindowingTable (work.data(), (size_t) size);
        fft.performFrequencyOnlyForwardTransform (work.data(), true);
        for (int k = (int) (60.0 * size / rate); k < (int) (2000.0 * size / rate); ++k)
        {
            const float m = work[(size_t) k], l = work[(size_t) k - 1], r = work[(size_t) k + 1];
            if (m < l || m < r || m < 0.5f) continue;
            const double exact = k + 0.5 * (l - r) / (l - 2.0 * m + r + 1.0e-9), note = 69.0 + 12.0 * std::log2 (exact * rate / size / 440.0);
            peaks.push_back ({ (float) note, std::sqrt (m) });
            // Low notes are too blurry to say how the song is tuned.
            if (note > 57.0) lean += std::polar (std::sqrt ((double) m), 2.0 * juce::MathConstants<double>::pi * note);
        }
    }
    if (peaks.empty()) return out;
    // Sped up songs often sit between two piano notes. Move the grid to where the song is.
    const double off = std::arg (lean) / (2.0 * juce::MathConstants<double>::pi);
    out.cents = (float) (off * 100.0);
    std::array<double, 12> chroma {};
    for (const auto& p : peaks) chroma[(size_t) (((int) std::lround (p.note - off) % 12) + 12) % 12] += p.weight;

    judge (chroma, 0.0, chroma, out);
    return out;
}

KeyGuess guessKey (const std::array<float, 12>& notes)
{
    KeyGuess out;
    double all = 0.0;
    std::array<double, 12> soft {}, share {};
    for (float n : notes) all += n;
    if (all <= 0.0) return out;
    // A few long notes must not decide everything, so the time counts less and less.
    for (size_t i = 0; i < 12; ++i) { share[i] = notes[i] / all; soft[i] = std::sqrt (share[i]); }
    // Singing notes outside the key counts against it.
    judge (soft, 3.0, share, out);
    return out;
}

void findKey (const juce::AudioBuffer<float>& b, int& key, bool& minor)
{
    const auto g = guessKey (b, kRate);
    if (g.ok) { key = g.key; minor = g.minor; }
}

juce::String keyName (int key, bool minor)
{
    static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    return juce::String (names[((key % 12) + 12) % 12]) + (minor ? " minor" : " major");
}

SongFacts findFacts (const juce::AudioBuffer<float>& b)
{
    SongFacts out;
    std::vector<float> all, low;
    newSound (b, all, low);
    const int frames = (int) all.size();
    findKey (b, out.key, out.minor);
    if (frames < 64) return out;

    // Take away the slow changes, so quiet and loud parts count the same.
    std::vector<float> flat ((size_t) frames);
    {
        const int w = 40; double sum = 0.0;
        std::vector<double> run ((size_t) frames + 1, 0.0);
        for (int i = 0; i < frames; ++i) { sum += all[(size_t) i]; run[(size_t) i + 1] = sum; }
        for (int i = 0; i < frames; ++i)
        {
            const int a = std::max (0, i - w), z = std::min (frames, i + w + 1);
            flat[(size_t) i] = std::max (0.0f, all[(size_t) i] - (float) ((run[(size_t) z] - run[(size_t) a]) / (z - a)));
        }
    }

    // Hits: peaks that stand out from their neighbours.
    {
        std::vector<float> sorted (flat); const auto at = (size_t) ((double) frames * 0.97);
        std::nth_element (sorted.begin(), sorted.begin() + (long) at, sorted.end());
        const float line = std::max (0.25f, sorted[at] * 0.28f);
        int lastHit = -10000;
        for (int i = 1; i + 1 < frames; ++i)
        {
            if (flat[(size_t) i] < line || flat[(size_t) i] < flat[(size_t) i - 1] || flat[(size_t) i] < flat[(size_t) i + 1]) continue;
            bool top = true;
            for (int k = std::max (0, i - 5); k <= std::min (frames - 1, i + 5); ++k) top = top && flat[(size_t) k] <= flat[(size_t) i];
            if (! top) continue;
            // Find the exact start: the first place that is clearly louder than just before.
            const int from = std::max (0, i * kHop + kFrame / 2 - 512), to = std::min (b.getNumSamples(), from + 1400);
            float before = 0.0f, most = 0.0f;
            for (int s = std::max (0, from - 300); s < from; ++s) before = std::max (before, std::abs (mono (b, s)));
            for (int s = from; s < to; ++s) most = std::max (most, std::abs (mono (b, s)));
            int start = from + 512;
            for (int s = from; s < to; ++s) if (std::abs (mono (b, s)) > before + (most - before) * 0.18f) { start = s; break; }
            start = std::max (0, start - 40);
            if (start - lastHit < 2600) continue;
            out.hits.push_back (start); lastHit = start;
        }
    }

    // Speed: which gap between hits keeps coming back?
    const double perSecond = kRate / kHop;
    const int use = std::min (frames, (int) (perSecond * 150.0)), begin = (frames - use) / 2;
    std::vector<float> e ((size_t) use);
    double mean = 0.0;
    for (int i = 0; i < use; ++i) { e[(size_t) i] = flat[(size_t) (begin + i)] + 0.6f * low[(size_t) (begin + i)]; mean += e[(size_t) i] / use; }
    const int maxLag = std::min (use - 2, 1460);
    std::vector<double> ac ((size_t) maxLag + 1, 0.0);
    for (int l = 30; l <= maxLag; ++l) { double s = 0.0; for (int i = 0; i + l < use; ++i) s += (e[(size_t) i] - mean) * (e[(size_t) (i + l)] - mean); ac[(size_t) l] = s / (use - l); }
    double best = -1.0e18, guess = 120.0;
    for (double bpm = 62.0; bpm < 200.0; bpm += 0.25)
    {
        const double lag = perSecond * 60.0 / bpm; double s = 0.0, w = 0.0;
        for (int k = 1; k <= 8; ++k)
        {
            const double x = lag * k; const int i = (int) x;
            if (i + 1 > maxLag) break;
            const double weight = k == 4 || k == 8 ? 1.4 : 1.0;
            s += weight * (ac[(size_t) i] + (ac[(size_t) i + 1] - ac[(size_t) i]) * (x - i)); w += weight;
        }
        if (w <= 0.0) continue;
        const double o = std::log2 (bpm / 138.0);
        s = s / w * std::exp (-0.5 * o * o / 0.3);
        if (s > best) { best = s; guess = bpm; }
    }
    // Then line a row of clicks up with the whole song to get it exact.
    static constexpr int bins = 96;
    auto fold = [&] (double bpm, double& phase)
    {
        const double lag = perSecond * 60.0 / bpm;
        std::array<double, bins> h {};
        for (int i = 0; i < use; ++i)
        {
            const double p = std::fmod ((double) i / lag, 1.0) * bins; const int k = (int) p; const double f = p - k;
            h[(size_t) k % bins] += e[(size_t) i] * (1.0 - f); h[(size_t) (k + 1) % bins] += e[(size_t) i] * f;
        }
        double top = 0.0; int where = 0;
        for (int k = 0; k < bins; ++k) { const double s = h[(size_t) k] + 0.7 * (h[(size_t) ((k + 1) % bins)] + h[(size_t) ((k + bins - 1) % bins)]); if (s > top) { top = s; where = k; } }
        const double a = h[(size_t) ((where + bins - 1) % bins)], c = h[(size_t) ((where + 1) % bins)], m = h[(size_t) where];
        phase = (where + (c - a) / (a + c + m + 1.0e-9)) / bins;
        return top;
    };
    double phase = 0.0, top = -1.0;
    const double middle = guess;
    for (double bpm = middle * 0.985; bpm < middle * 1.015; bpm += 0.02) { double p; const double s = fold (bpm, p); if (s > top) { top = s; guess = bpm; phase = p; } }
    // Most songs use a whole number.
    { double p; const double whole = std::round (guess); const double near = std::abs (whole - guess); if (near < 0.35 && fold (whole, p) > top * (near < 0.12 ? 0.9 : 0.965)) { guess = whole; phase = p; } }
    out.bpm = std::round (guess * 100.0) / 100.0;

    // Which of the four beats starts the bar? Bass drums and new chords give it away.
    const double beat = perSecond * 60.0 / out.bpm;
    double first = begin + phase * beat;
    first -= std::floor (first / beat) * beat;
    std::array<double, 4> weight {};
    for (int k = 0; first + k * beat < frames - 3; ++k)
    {
        const int at = (int) std::lround (first + k * beat); double m = 0.0;
        for (int i = std::max (0, at - 2); i <= at + 2; ++i) m = std::max (m, (double) (flat[(size_t) i] + 2.0f * low[(size_t) i]));
        weight[(size_t) k % 4] += m;
    }
    const int down = (int) (std::max_element (weight.begin(), weight.end()) - weight.begin());
    // A frame reacts when a hit reaches its middle, so move from the frame to the sound itself.
    double secs = (first + down * beat) / perSecond + (kFrame * 0.5 + 140.0) / kRate;
    const double bar = 240.0 / out.bpm;
    while (secs - bar > -0.02) secs -= bar;
    // Pull it onto the nearest real hit when there is one close by.
    double pull = 0.0; int count = 0;
    for (int h : out.hits) { const double t = h / kRate, d = t - secs, off = d - std::round (d * out.bpm / 60.0) * 60.0 / out.bpm; if (std::abs (off) < 0.03) { pull += off; ++count; } }
    if (count > 3) secs += pull / count;
    out.firstBeat = std::max (0.0, secs);
    return out;
}
} // namespace msg::lab
