#pragma once
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include "master/MasterParams.h"
#include "msg/MsgDSP.h"

namespace msg::master
{
//==============================================================================
// Listens to the song, compares its tone with the genre target, and works out
// gentle EQ moves. The analysis happens on the input, so it never chases its own changes.
class AutoEQ
{
public:
    static constexpr int fftOrder = 12, fftSize = 1 << fftOrder, hop = fftSize / 2;

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        window.resize (fftSize);
        for (int i = 0; i < fftSize; ++i)
            window[(size_t) i] = 0.5f - 0.5f * std::cos (2.0f * juce::MathConstants<float>::pi * (float) i / (float) fftSize);
        fifo.assign (fftSize, 0.0f);
        work.assign (fftSize * 2, 0.0f);
        for (int b = 0; b < kNumBands; ++b)
        {
            const float lo = kBandHz[(size_t) b] / std::sqrt (2.0f), hi = kBandHz[(size_t) b] * std::sqrt (2.0f);
            binLo[(size_t) b] = std::max (1, (int) std::floor (lo * fftSize / sr));
            binHi[(size_t) b] = std::min (fftSize / 2 - 1, (int) std::ceil (hi * fftSize / sr));
        }
        reset();
    }

    void reset()
    {
        std::fill (fifo.begin(), fifo.end(), 0.0f);
        fifoPos = 0; sinceHop = 0;
        avg.fill (0.0); learnedSeconds = 0.0;
        gains.fill (0.0f);
        for (auto& a : uiMeasured) a.store (0.0f);
        for (auto& a : uiGain) a.store (0.0f);
        uiLearned.store (0.0f);
    }

    void push (float x)
    {
        fifo[(size_t) fifoPos] = x;
        fifoPos = (fifoPos + 1) % fftSize;
        if (++sinceHop >= hop) { sinceHop = 0; analyse(); }
    }

    // Moves the EQ a little toward the genre target. Call once per block.
    void update (int genre, float depth, bool hold, int numSamples)
    {
        const auto& target = kGenres[(size_t) juce::jlimit (0, (int) kGenres.size() - 1, genre)].target;
        std::array<float, kNumBands> measured {};
        for (int b = 0; b < kNumBands; ++b)
            measured[(size_t) b] = 10.0f * (float) std::log10 (avg[(size_t) b] + 1.0e-20);

        // Compare shapes, not volume: line both up on their 250 Hz to 4 kHz average.
        float mMid = 0.0f, tMid = 0.0f;
        for (int b = 3; b <= 7; ++b) { mMid += measured[(size_t) b]; tMid += target[(size_t) b]; }
        mMid /= 5.0f; tMid /= 5.0f;

        const float confidence = (float) juce::jlimit (0.0, 1.0, (learnedSeconds - 1.0) / 4.0);
        const float maxStep = 2.0f * (float) numSamples / (float) sr; // 2 dB per second
        for (int b = 0; b < kNumBands; ++b)
        {
            const float shape = measured[(size_t) b] - mMid;
            uiMeasured[(size_t) b].store (shape, std::memory_order_relaxed);
            float want = juce::jlimit (-8.0f, 6.0f, (target[(size_t) b] - tMid) - shape);
            if (b == 0 || b == kNumBands - 1) want *= 0.6f; // be gentle at the very edges
            want *= depth * confidence;
            if (! hold)
                gains[(size_t) b] += juce::jlimit (-maxStep, maxStep, want - gains[(size_t) b]);
            uiGain[(size_t) b].store (gains[(size_t) b], std::memory_order_relaxed);
        }
        uiLearned.store ((float) learnedSeconds, std::memory_order_relaxed);
    }

    float gain (int band) const { return gains[(size_t) band]; }

    std::array<std::atomic<float>, kNumBands> uiMeasured {}, uiGain {};
    std::atomic<float> uiLearned { 0.0f };

private:
    void analyse()
    {
        double energy = 0.0;
        for (int i = 0; i < fftSize; ++i)
        {
            const float s = fifo[(size_t) ((fifoPos + i) % fftSize)];
            energy += (double) s * s;
            work[(size_t) i] = s * window[(size_t) i];
        }
        std::fill (work.begin() + fftSize, work.end(), 0.0f);
        const double rms = std::sqrt (energy / fftSize);
        if (rms < 0.003) return; // ignore silence and very quiet parts (about -50 dB)

        fft.performFrequencyOnlyForwardTransform (work.data(), true);
        const double alpha = std::min (1.0, (double) hop / (3.0 * sr)); // about 3 second memory
        for (int b = 0; b < kNumBands; ++b)
        {
            double p = 0.0;
            for (int k = binLo[(size_t) b]; k <= binHi[(size_t) b]; ++k)
                p += (double) work[(size_t) k] * work[(size_t) k];
            avg[(size_t) b] = learnedSeconds <= 0.0 ? p : avg[(size_t) b] + alpha * (p - avg[(size_t) b]);
        }
        learnedSeconds += (double) hop / sr;
    }

    juce::dsp::FFT fft { fftOrder };
    double sr = 44100.0;
    std::vector<float> window, fifo, work;
    int fifoPos = 0, sinceHop = 0;
    std::array<int, kNumBands> binLo {}, binHi {};
    std::array<double, kNumBands> avg {};
    std::array<float, kNumBands> gains {};
    double learnedSeconds = 0.0;
};

//==============================================================================
// Loudness in LUFS (ITU-R BS.1770): "now" (last 3 seconds) and "whole song" (gated).
class LoudnessMeter
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        using C = juce::dsp::IIR::Coefficients<float>;
        for (int c = 0; c < 2; ++c)
        {
            shelf[c].coefficients = C::makeHighShelf (sr, 1681.97f, 0.7071f, msg::dbToGain (4.0f));
            hp[c].coefficients = C::makeHighPass (sr, 38.13f, 0.5003f);
            shelf[c].reset(); hp[c].reset();
        }
        blockLen = std::max (1, (int) (sr * 0.1));
        reset();
    }

    void reset()
    {
        blockSum = 0.0; blockCount = 0;
        blocks.fill (0.0); blockIndex = 0; blocksSeen = 0;
        hist.fill (0); histE.fill (0.0);
        shortTerm.store (-70.0f); integrated.store (-70.0f);
    }

    void process (float l, float r)
    {
        const float kl = hp[0].processSample (shelf[0].processSample (l));
        const float kr = hp[1].processSample (shelf[1].processSample (r));
        blockSum += (double) kl * kl + (double) kr * kr;
        if (++blockCount < blockLen) return;

        blocks[(size_t) blockIndex] = blockSum / blockLen;
        blockIndex = (blockIndex + 1) % (int) blocks.size();
        ++blocksSeen;
        blockSum = 0.0; blockCount = 0;

        auto meanOf = [this] (int count)
        {
            double s = 0.0;
            const int n = std::min (count, blocksSeen);
            for (int i = 1; i <= n; ++i) s += blocks[(size_t) ((blockIndex - i + (int) blocks.size()) % (int) blocks.size())];
            return n > 0 ? s / n : 0.0;
        };
        shortTerm.store (toLufs (meanOf (30)), std::memory_order_relaxed);

        // Whole song: 400 ms blocks, absolute gate -70, relative gate -10 LU.
        if (blocksSeen >= 4)
        {
            const double e = meanOf (4);
            const float l400 = toLufs (e);
            if (l400 > -70.0f)
            {
                const int bin = juce::jlimit (0, (int) hist.size() - 1, (int) ((l400 + 70.0f) * 10.0f));
                hist[(size_t) bin] += 1; histE[(size_t) bin] += e;
            }
            double sumE = 0.0; long long cnt = 0;
            for (size_t i = 0; i < hist.size(); ++i) { sumE += histE[i]; cnt += hist[i]; }
            if (cnt > 0)
            {
                const float gate = toLufs (sumE / (double) cnt) - 10.0f;
                const int gateBin = juce::jlimit (0, (int) hist.size() - 1, (int) ((gate + 70.0f) * 10.0f));
                double s2 = 0.0; long long c2 = 0;
                for (size_t i = (size_t) gateBin; i < hist.size(); ++i) { s2 += histE[i]; c2 += hist[i]; }
                if (c2 > 0) integrated.store (toLufs (s2 / (double) c2), std::memory_order_relaxed);
            }
        }
    }

    std::atomic<float> shortTerm { -70.0f }, integrated { -70.0f };

private:
    static float toLufs (double meanSquare) { return meanSquare > 1.0e-12 ? (float) (-0.691 + 10.0 * std::log10 (meanSquare)) : -70.0f; }

    double sr = 44100.0;
    juce::dsp::IIR::Filter<float> shelf[2], hp[2];
    int blockLen = 4410, blockCount = 0, blockIndex = 0, blocksSeen = 0;
    double blockSum = 0.0;
    std::array<double, 30> blocks {};
    std::array<long long, 750> hist {};
    std::array<double, 750> histE {};
};
} // namespace msg::master
