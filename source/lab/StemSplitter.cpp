#include "lab/StemSplitter.h"
#include "lab/NeuralNet.h"
#include <thread>

namespace msg::lab
{
namespace
{
constexpr int kFrames = 512, kBins = 1024, kFft = 4096, kHop = 1024, kAllBins = kFft / 2 + 1;

// A U-Net: six steps down, six steps up, with shortcuts between them.
class StemModel
{
public:
    bool load (const juce::File& file)
    {
        juce::FileInputStream raw (file);
        if (! raw.openedOk()) return false;
        juce::BufferedInputStream in (raw, 1 << 18);
        t = loadTensors (in);
        if (t.size() != 50) return false;
        for (int i = 0; i < 6; ++i)
        {
            // Turn the "up" kernels round once, ready for fast maths.
            auto& k = t[(size_t) (24 + i * 4)];
            const int inC = k.size (3), rest = (int) k.data.size() / inC;
            upKernel[i] = ConstMatrixMap (k.data.data(), rest, inC).transpose();
            upShape[i] = { k.size (0), k.size (1), k.size (2) };
            k.data = {};
        }
        return true;
    }

    // mix: 512 x 1024 x 2 loudness values. Returns the loudness of this stem.
    Image run (const Image& mix, const std::atomic<bool>& cancel) const
    {
        std::array<Image, 6> down;
        Image h;
        for (int i = 0; i < 6; ++i)
        {
            if (cancel) return {};
            const auto* p = &t[(size_t) (i * 4)];
            const Image& src = i == 0 ? mix : h;
            down[(size_t) i] = conv (src, p[0], p[1], { 2, 2, 1, 1, src.h / 2, src.w / 2, 1 });
            if (i < 5) { h = down[(size_t) i]; scaleShift (h, p[2], p[3]); elu (h); }
        }
        h = std::move (down[5]);
        for (int i = 0; i < 6; ++i)
        {
            if (cancel) return {};
            const auto* p = &t[(size_t) (24 + i * 4)];
            h = convUp (h, upKernel[i], upShape[i][0], upShape[i][1], upShape[i][2], p[1]);
            elu (h);
            scaleShift (h, p[2], p[3]);
            if (i < 5) h = joinChannels (down[(size_t) (4 - i)], h);
        }
        Image mask = conv (h, t[48], t[49], { 1, 1, 3, 3, h.h, h.w, 2 });
        sigmoid (mask);
        for (size_t i = 0; i < mask.data.size(); ++i) mask.data[i] *= mix.data[i];
        return mask;
    }

private:
    std::vector<Tensor> t;
    Matrix upKernel[6];
    std::array<int, 3> upShape[6] {};
};
} // namespace

juce::File findModelFolder()
{
    // .../Sample Lab.vst3/Contents/<platform>/binary -> .../Contents/Resources/models
    auto here = juce::File::getSpecialLocation (juce::File::currentExecutableFile);
    for (int up = 0; up < 4; ++up)
    {
        here = here.getParentDirectory();
        for (auto* sub : { "Resources/models", "models" })
            if (here.getChildFile (sub).getChildFile ("vocals.msgw").existsAsFile()) return here.getChildFile (sub);
    }
   #ifdef MSG_MODEL_DIR
    return juce::File (MSG_MODEL_DIR);
   #else
    return {};
   #endif
}

std::vector<float> runStemModel (const juce::File& file, const std::vector<float>& input)
{
    StemModel m;
    if (! m.load (file) || input.size() != (size_t) (kFrames * kBins * 2)) return {};
    Image in (kFrames, kBins, 2);
    in.data = input;
    return m.run (in, std::atomic<bool> { false }).data;
}

SplitResult splitSong (const juce::AudioBuffer<float>& song, const juce::File& folder,
                       std::atomic<bool>& cancel, std::function<void (float)> progress)
{
    SplitResult result;
    const int n = song.getNumSamples();
    if (n < kHop || song.getNumChannels() < 2) { result.error = "The song is too short to split."; return result; }

    // Turn the song into a picture of how loud each frequency is over time.
    const int frames = (n + kFft - 1) / kHop + 1;
    juce::dsp::FFT fft (12);
    std::vector<float> window ((size_t) kFft);
    for (int i = 0; i < kFft; ++i) window[(size_t) i] = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) kFft);
    std::vector<std::complex<float>> spec ((size_t) (frames * kAllBins * 2));
    std::vector<float> work ((size_t) (kFft * 2));
    auto at = [&] (int f, int c) { return spec.data() + ((size_t) f * 2 + (size_t) c) * (size_t) kAllBins; };
    for (int c = 0; c < 2; ++c)
        for (int f = 0; f < frames; ++f)
        {
            if (cancel) return result;
            const int start = f * kHop - kFft + kHop;   // the first frames begin before the song
            for (int i = 0; i < kFft; ++i)
            {
                const int s = start + i;
                work[(size_t) i] = s >= 0 && s < n ? song.getSample (c, s) * window[(size_t) i] : 0.0f;
            }
            std::fill (work.begin() + kFft, work.end(), 0.0f);
            fft.performRealOnlyForwardTransform (work.data(), true);
            std::copy_n (reinterpret_cast<std::complex<float>*> (work.data()), kAllBins, at (f, c));
        }

    // Run the four models over 12 second pieces. Pieces overlap, so there are no joins to hear.
    const int step = kFrames - 64;
    const int pieces = frames <= kFrames ? 1 : 1 + (frames - kFrames + step - 1) / step;
    std::array<std::vector<float>, kNumStems> level;
    std::atomic<int> nextStem { 0 }, done { 0 };
    std::atomic<bool> bad { false };
    juce::CriticalSection progressLock;
    auto worker = [&]
    {
        juce::ScopedNoDenormals noDenormals;
        for (int s; (s = nextStem++) < kNumStems && ! cancel && ! bad;)
        {
            StemModel model;
            if (! model.load (folder.getChildFile (juce::String (kStemNames[s]).toLowerCase() + ".msgw"))) { bad = true; return; }
            auto& out = level[(size_t) s];
            out.assign ((size_t) (frames * kBins * 2), 0.0f);
            for (int p = 0; p < pieces && ! cancel; ++p)
            {
                Image mix (kFrames, kBins, 2);
                const int from = p * step;
                for (int f = 0; f < kFrames && from + f < frames; ++f)
                    for (int c = 0; c < 2; ++c)
                    {
                        const auto* src = at (from + f, c);
                        float* dst = mix.row (f) + c;
                        for (int b = 0; b < kBins; ++b) dst[b * 2] = std::abs (src[b]);
                    }
                const Image y = model.run (mix, cancel);
                if (y.data.empty()) return;
                for (int f = 0; f < kFrames && from + f < frames; ++f)
                {
                    // Fade between pieces over the 64 frames they share.
                    const float in = p == 0 ? 1.0f : juce::jmin (1.0f, ((float) f + 0.5f) / 64.0f);
                    const float fadeOut = p == pieces - 1 ? 1.0f : juce::jmin (1.0f, ((float) (kFrames - f) - 0.5f) / 64.0f);
                    const float g = in * fadeOut;
                    float* dst = out.data() + (size_t) (from + f) * (size_t) (kBins * 2);
                    const float* src = y.row (f);
                    for (int b = 0; b < kBins * 2; ++b) dst[b] += g * src[b];
                }
                const int d = ++done;
                if (progress) { const juce::ScopedLock sl (progressLock); progress (0.95f * (float) d / (float) (pieces * kNumStems)); }
            }
        }
    };
    // Leave one core free so the DAW keeps running smoothly.
    const int numThreads = juce::jlimit (1, kNumStems, juce::SystemStats::getNumCpus() - 1);
    std::vector<std::thread> threads;
    for (int i = 1; i < numThreads; ++i) threads.emplace_back (worker);
    worker();
    for (auto& th : threads) th.join();
    if (cancel) return result;
    if (bad) { result.error = "The splitting files are missing. Install Sample Lab again."; return result; }

    // Share each frequency out between the stems, then turn the pictures back into sound.
    std::array<std::vector<float>, kNumStems> sum;
    for (int s = 0; s < kNumStems; ++s) { result.stems[(size_t) s].setSize (2, n); result.stems[(size_t) s].clear(); }
    std::vector<float> share ((size_t) kAllBins);
    std::array<std::vector<float>, kNumStems> masks;
    for (auto& m : masks) m.resize ((size_t) kAllBins);
    const float scale = 2.0f / 3.0f;   // four overlapping squared windows add up to 1.5
    for (int c = 0; c < 2; ++c)
        for (int f = 0; f < frames; ++f)
        {
            if (cancel) return result;
            std::array<float, kNumStems> top {};
            for (int b = 0; b < kBins; ++b)
            {
                float total = 1.0e-10f;
                for (int s = 0; s < kNumStems; ++s)
                {
                    const float v = level[(size_t) s][((size_t) f * kBins + (size_t) b) * 2 + (size_t) c];
                    masks[(size_t) s][(size_t) b] = v * v + 0.25e-10f;
                    total += v * v;
                }
                for (int s = 0; s < kNumStems; ++s)
                {
                    masks[(size_t) s][(size_t) b] /= total;
                    if (b >= kBins - 256) top[(size_t) s] += masks[(size_t) s][(size_t) b] / 256.0f;
                }
            }
            // The model stops at 11 kHz. Above that, carry on with the average of the part just below,
            // so the stems keep their sparkle.
            const int start = f * kHop - kFft + kHop;
            for (int s = 0; s < kNumStems; ++s)
            {
                auto& m = masks[(size_t) s];
                std::fill (m.begin() + kBins, m.end(), top[(size_t) s]);
                auto* z = reinterpret_cast<std::complex<float>*> (work.data());
                const auto* src = at (f, c);
                for (int b = 0; b < kAllBins; ++b) z[b] = src[b] * m[(size_t) b];
                for (int b = kAllBins; b < kFft; ++b) z[b] = std::conj (z[kFft - b]);
                fft.performRealOnlyInverseTransform (work.data());
                float* dst = result.stems[(size_t) s].getWritePointer (c);
                for (int i = std::max (0, -start); i < kFft && start + i < n; ++i)
                    dst[start + i] += work[(size_t) i] * window[(size_t) i] * scale;
            }
        }
    if (progress) progress (1.0f);
    return result;
}
} // namespace msg::lab
