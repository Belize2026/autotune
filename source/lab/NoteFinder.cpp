#include "lab/NoteFinder.h"
#include "lab/NeuralNet.h"

namespace msg::lab
{
namespace
{
constexpr int kWindow = 43844, kWinFrames = 172, kKeys = 88, kContour = 264, kCqtBins = 309, kPerOctave = 36, kOverlapFrames = 30;

// The model stores its kernels as out, in, height, width. Ours are height, width, in, out.
Tensor turnKernel (const Tensor& k)
{
    Tensor r;
    const int o = k.size (0), i = k.size (1), h = k.size (2), w = k.size (3);
    r.shape = { h, w, i, o };
    r.data.resize (k.data.size());
    for (int a = 0; a < o; ++a) for (int b = 0; b < i; ++b) for (int c = 0; c < h; ++c) for (int d = 0; d < w; ++d)
        r.data[(size_t) (((c * w + d) * i + b) * o + a)] = k.data[(size_t) (((a * i + b) * h + c) * w + d)];
    return r;
}
} // namespace

struct NoteFinder::Model { std::vector<Tensor> t; };

NoteFinder::NoteFinder() = default;
NoteFinder::~NoteFinder() = default;

bool NoteFinder::load (const juce::File& folder)
{
    juce::FileInputStream raw (folder.getChildFile ("notes.msgw"));
    if (! raw.openedOk()) return false;
    juce::BufferedInputStream in (raw, 1 << 16);
    auto m = std::make_unique<Model>();
    m->t = loadTensors (in);
    if (m->t.size() != 18) return false;
    for (size_t i = 6; i < 18; i += 2) m->t[i] = turnKernel (m->t[i]);
    model = std::move (m);
    return true;
}

bool NoteFinder::runWindow (const float* audio, std::vector<float>& notes, std::vector<float>& onsets, std::vector<float>& contours) const
{
    if (model == nullptr) return false;
    const auto& t = model->t;

    // How loud each note is over time, one octave at a time from the top down. Each octave halves the sample rate.
    std::vector<float> x (audio, audio + kWindow);
    Image cqt (kWinFrames, kCqtBins, 1);
    int hop = 256;
    for (int oct = 0; oct < 9; ++oct)
    {
        const int len = (int) x.size();
        std::vector<float> padded ((size_t) (len + 256));
        for (int i = -128; i < len + 128; ++i)
            padded[(size_t) (i + 128)] = x[(size_t) (i < 0 ? -i : i >= len ? 2 * len - 2 - i : i)];
        const int frames = std::min (kWinFrames, len / hop + 1);
        const int base = kCqtBins - kPerOctave * (oct + 1);
        for (int f = 0; f < frames; ++f)
            for (int b = 0; b < kPerOctave; ++b)
            {
                const int bin = base + b;
                if (bin < 0) continue;
                const Eigen::Map<const Eigen::VectorXf> s (padded.data() + f * hop, 256);
                const float re = s.dot (Eigen::Map<const Eigen::VectorXf> (t[0].data.data() + b * 256, 256));
                const float im = s.dot (Eigen::Map<const Eigen::VectorXf> (t[1].data.data() + b * 256, 256));
                const float g = t[3].data[(size_t) bin];
                cqt.data[(size_t) (f * kCqtBins + bin)] = (re * re + im * im) * g * g;
            }
        if (oct == 8) break;
        std::vector<float> zero ((size_t) (len + 254), 0.0f);
        std::copy (x.begin(), x.end(), zero.begin() + 127);
        std::vector<float> half ((size_t) ((len + 254 - 256) / 2 + 1));
        const Eigen::Map<const Eigen::VectorXf> lp (t[2].data.data(), 256);
        for (size_t i = 0; i < half.size(); ++i) half[i] = Eigen::Map<const Eigen::VectorXf> (zero.data() + i * 2, 256).dot (lp);
        x = std::move (half);
        hop /= 2;
    }
    float lo = 1.0e9f, hi = -1.0e9f;
    for (auto& v : cqt.data) { v = 10.0f * std::log10 (v + 1.0e-10f); lo = std::min (lo, v); }
    for (auto& v : cqt.data) { v -= lo; hi = std::max (hi, v); }
    for (auto& v : cqt.data) v = (hi > 0.0f ? v / hi : 0.0f) * t[4].data[0] + t[5].data[0];

    // Line up each note with its overtones, so the model can tell notes from overtones.
    static constexpr int shifts[] = { -36, 0, 36, 57, 72, 84, 93, 101 };
    Image h (kWinFrames, kContour, 8);
    for (int f = 0; f < kWinFrames; ++f)
        for (int b = 0; b < kContour; ++b)
            for (int s = 0; s < 8; ++s)
            {
                const int from = b + shifts[s];
                if (from >= 0 && from < kCqtBins) h.data[(size_t) ((f * kContour + b) * 8 + s)] = cqt.data[(size_t) (f * kCqtBins + from)];
            }

    Image c = conv (h, t[6], t[7], { 1, 1, 1, 19, kWinFrames, kContour, 1 });
    relu (c);
    c = conv (c, t[8], t[9], { 1, 1, 2, 2, kWinFrames, kContour, 1 });
    sigmoid (c);
    Image n = conv (c, t[10], t[11], { 1, 3, 3, 2, kWinFrames, kKeys, 1 });
    relu (n);
    n = conv (n, t[12], t[13], { 1, 1, 3, 1, kWinFrames, kKeys, 1 });
    sigmoid (n);
    Image o = conv (h, t[14], t[15], { 1, 3, 2, 1, kWinFrames, kKeys, 1 });
    relu (o);
    o = conv (joinChannels (n, o), t[16], t[17], { 1, 1, 1, 1, kWinFrames, kKeys, 1 });
    sigmoid (o);
    notes = std::move (n.data); onsets = std::move (o.data); contours = std::move (c.data);
    return true;
}

NoteGrid NoteFinder::listen (const juce::AudioBuffer<float>& audio, double sampleRate, std::atomic<bool>& cancel, std::function<void (float)> progress) const
{
    NoteGrid grid;
    if (model == nullptr || audio.getNumSamples() < 64 || audio.getNumChannels() < 1) return grid;

    // Mono at 22.05 kHz, with the top removed first so nothing folds back.
    juce::AudioBuffer<float> mono (1, audio.getNumSamples() + 64);
    mono.clear();
    for (int c = 0; c < audio.getNumChannels(); ++c) mono.addFrom (0, 0, audio, c, 0, audio.getNumSamples(), 1.0f / (float) audio.getNumChannels());
    if (sampleRate > 23000.0)
        for (double q : { 0.5098, 0.6013, 0.9, 2.5629 })
        {
            juce::IIRFilter f;
            f.setCoefficients (juce::IIRCoefficients::makeLowPass (sampleRate, 9500.0, q));
            f.processSamples (mono.getWritePointer (0), mono.getNumSamples());
        }
    const double ratio = sampleRate / 22050.0;
    const int n = (int) (audio.getNumSamples() / ratio);
    std::vector<float> x ((size_t) n);
    juce::LagrangeInterpolator interp;
    interp.process (ratio, mono.getReadPointer (0), x.data(), n);

    const int overlap = kOverlapFrames * 256, stepSamples = kWindow - overlap;
    const int padded = n + overlap / 2;
    const int numWindows = (padded + stepSamples - 1) / stepSamples;
    std::vector<float> w ((size_t) kWindow), notes, onsets, contours;
    for (int i = 0; i < numWindows; ++i)
    {
        if (cancel) return {};
        for (int s = 0; s < kWindow; ++s)
        {
            const int from = i * stepSamples + s - overlap / 2;
            w[(size_t) s] = from >= 0 && from < n ? x[(size_t) from] : 0.0f;
        }
        runWindow (w.data(), notes, onsets, contours);
        const int a = (kOverlapFrames / 2) * kKeys, b = (kWinFrames - kOverlapFrames / 2) * kKeys;
        grid.notes.insert (grid.notes.end(), notes.begin() + a, notes.begin() + b);
        grid.onsets.insert (grid.onsets.end(), onsets.begin() + a, onsets.begin() + b);
        if (progress) progress ((float) (i + 1) / (float) numWindows);
    }
    grid.frames = std::min ((int) grid.notes.size() / kKeys, n / 256 + 1);
    grid.notes.resize ((size_t) (grid.frames * kKeys));
    grid.onsets.resize ((size_t) (grid.frames * kKeys));
    return grid;
}

std::vector<FoundNote> NoteFinder::findNotes (const NoteGrid& g, const NoteFinderSettings& s)
{
    std::vector<FoundNote> out;
    if (g.frames < 4) return out;
    auto left = g.notes;
    auto on = g.onsets;
    auto at = [&] (std::vector<float>& v, int f, int k) -> float& { return v[(size_t) (f * kKeys + k)]; };

    // Also treat a sudden rise in a note as a start.
    float maxOn = 0.0f, maxRise = 0.0f;
    std::vector<float> rise (on.size(), 0.0f);
    for (int f = 2; f < g.frames; ++f)
        for (int k = 0; k < kKeys; ++k)
        {
            const float r = std::max (0.0f, std::min (at (left, f, k) - at (left, f - 1, k), at (left, f, k) - at (left, f - 2, k)));
            at (rise, f, k) = r;
            maxRise = std::max (maxRise, r);
        }
    for (float v : on) maxOn = std::max (maxOn, v);
    if (maxRise > 0.0f) for (size_t i = 0; i < on.size(); ++i) on[i] = std::max (on[i], rise[i] * maxOn / maxRise);

    const int gap = 11, minLen = std::max (2, (int) (s.shortest / kNoteFrameSeconds));
    const int lowKey = std::max (0, s.lowest - 21), highKey = std::min (kKeys - 1, s.highest - 21);
    // Work backwards, so a note that is played again ends where the new one starts.
    for (int f = g.frames - 2; f > 0; --f)
        for (int k = highKey; k >= lowKey; --k)
        {
            const float v = at (on, f, k);
            if (v < s.onset || v < at (on, f - 1, k) || v <= at (on, f + 1, k)) continue;
            int end = f + 1, quiet = 0;
            while (end < g.frames - 1 && quiet < gap)
            {
                quiet = at (left, end, k) < s.hold ? quiet + 1 : 0;
                ++end;
            }
            end -= quiet;
            if (end - f <= minLen) continue;
            float loud = 0.0f;
            for (int i = f; i < end; ++i)
            {
                loud += at (left, i, k);
                at (left, i, k) = 0.0f;
                if (k > 0) at (left, i, k - 1) = 0.0f;
                if (k < kKeys - 1) at (left, i, k + 1) = 0.0f;
            }
            out.push_back ({ f * kNoteFrameSeconds, (end - f) * kNoteFrameSeconds, k + 21, juce::jlimit (0.1f, 1.0f, loud / (float) (end - f)) });
        }
    std::sort (out.begin(), out.end(), [] (auto& a, auto& b) { return std::abs (a.start - b.start) > 1.0e-6 ? a.start < b.start : a.pitch > b.pitch; });

    if (s.oneAtATime)
    {
        // Keep the strongest note when several play together, with a small preference for the highest.
        std::vector<FoundNote> tune;
        for (auto& n : out)
        {
            if (! tune.empty() && n.start < tune.back().start + tune.back().length - 0.03)
            {
                auto& last = tune.back();
                const float a = last.loudness + (float) last.pitch * 0.004f, b = n.loudness + (float) n.pitch * 0.004f;
                if (n.start - last.start < 0.06) { if (b > a) last = n; continue; }
                if (b < a - 0.12f) continue;
                last.length = std::max (0.03, n.start - last.start);
            }
            tune.push_back (n);
        }
        out = std::move (tune);
    }
    return out;
}

juce::MidiFile notesToMidi (const std::vector<FoundNote>& notes, double bpm)
{
    juce::MidiFile file;
    file.setTicksPerQuarterNote (960);
    juce::MidiMessageSequence seq;
    seq.addEvent (juce::MidiMessage::tempoMetaEvent ((int) std::round (60000000.0 / bpm)), 0.0);
    const double ticks = bpm / 60.0 * 960.0;
    for (auto& n : notes)
    {
        seq.addEvent (juce::MidiMessage::noteOn (1, n.pitch, n.loudness), std::round (n.start * ticks));
        seq.addEvent (juce::MidiMessage::noteOff (1, n.pitch), std::round ((n.start + n.length) * ticks) - 1.0);
    }
    seq.updateMatchedPairs();
    file.addTrack (seq);
    return file;
}
} // namespace msg::lab
