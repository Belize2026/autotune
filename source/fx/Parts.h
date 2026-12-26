#pragma once
#include "fx/Tools.h"
#include "fx/DragOut.h"
#include "dsp/PitchDetector.h"
#include <juce_audio_formats/juce_audio_formats.h>

// Bigger building blocks shared by the second set of plugins.
namespace msg::fx
{
inline float wrapF (float x) { return x - std::floor (x); }
inline float clamp01 (float x) { return juce::jlimit (0.0f, 1.0f, x); }
// How much of a gap closes per sample, for a glide that takes about this long.
inline float glideFor (double rate, double ms) { return 1.0f - (float) std::exp (-1000.0 / (rate * std::max (0.01, ms))); }
inline float fallFor (double rate, double seconds) { return (float) std::exp (-1.0 / (rate * std::max (0.0005, seconds))); }

// Waves with soft corners, so high notes stay clean.
inline float corner (float p, float inc)
{
    if (p < inc) { p /= inc; return p + p - p * p - 1.0f; }
    if (p > 1.0f - inc) { p = (p - 1.0f) / inc; return p * p + p + p + 1.0f; }
    return 0.0f;
}
inline float sawWave (float p, float inc) { return 2.0f * p - 1.0f - corner (p, inc); }
inline float pulseWave (float p, float w, float inc) { return (p < w ? 1.0f : -1.0f) + corner (p, inc) - corner (wrapF (p - w + 1.0f), inc) - (2.0f * w - 1.0f); }

//==============================================================================
// Keys and scales.
inline std::vector<const char*> scaleNames() { return { "Major", "Minor" }; }
inline int scaleStep (bool minor, int degree)      // semitones above the key. Degrees can be below zero.
{
    static const int s[2][7] = { { 0, 2, 4, 5, 7, 9, 11 }, { 0, 2, 3, 5, 7, 8, 10 } };
    const int oct = degree >= 0 ? degree / 7 : -((6 - degree) / 7);
    return s[minor ? 1 : 0][degree - oct * 7] + 12 * oct;
}
inline int nearestDegree (int key, bool minor, float note)   // the closest note of the key, as steps above MIDI note `key`
{
    int best = 0; float gap = 1.0e9f;
    const int guess = (int) std::floor ((note - (float) key) / 12.0f) * 7;
    for (int d = guess - 1; d <= guess + 8; ++d) { const float g = std::abs ((float) (key + scaleStep (minor, d)) - note); if (g < gap) { gap = g; best = d; } }
    return best;
}
inline juce::String noteName (int note) { static const char* n[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }; return juce::String (n[((note % 12) + 12) % 12]) + juce::String (note / 12 - 2); }

//==============================================================================
// Follows the note of one voice. Works at a lower rate inside, so it stays light at any sample rate.
class VoicePitch
{
public:
    void prepare (double rate, float lowest = 75.0f, float highest = 900.0f)
    {
        every = std::max (1, (int) std::round (rate / 24000.0)); inner = rate / every; hop = (int) (inner * 0.006);
        a.set (rate, 5000.0f); a.reset();
        det.prepare (inner, lowest, highest); count = waiting = 0; hz = 0.0f; voiced = false; sure = 0.0f; since = 0;
    }
    // True each time there is a fresh answer.
    bool push (float x)
    {
        const float y = a.lowpass (x);
        if (++count < every) return false;
        count = 0;
        det.push (&y, 1);
        if (++waiting < hop) return false;
        waiting = 0;
        const auto r = det.detect();
        voiced = r.voiced && r.confidence > 0.72f; sure = r.confidence;
        since = voiced ? since + 1 : 0;
        if (voiced) hz = r.frequencyHz;
        return true;
    }
    float note() const { return hz > 0.0f ? 69.0f + 12.0f * std::log2 (hz / 440.0f) : 60.0f; }
    float hz = 0.0f, sure = 0.0f;
    bool voiced = false;
    int since = 0;           // answers in a row with a clear note
private:
    hardtune::PitchDetector det;
    Filter a;
    double inner = 24000.0;
    int every = 2, hop = 144, count = 0, waiting = 0;
};

//==============================================================================
// Notices when something is hit or a new sound starts.
struct HitFinder
{
    Envelope fast, slow;
    int hold = 0;
    double sr = 44100.0;
    void prepare (double rate) { sr = rate; fast.setup (rate, 0.6f, 18.0f); slow.setup (rate, 25.0f, 90.0f); fast.reset(); slow.reset(); hold = 0; }
    bool process (float x, float sense, float gapMs = 70.0f)     // sense 0 to 1
    {
        const float a = std::abs (x), f = fast.process (a), s = slow.process (a);
        if (hold > 0) { --hold; return false; }
        if (f > 0.006f + 0.05f * (1.0f - sense) && f > s * (1.7f + 2.6f * (1.0f - sense))) { hold = (int) (sr * gapMs * 0.001f); return true; }
        return false;
    }
};

//==============================================================================
// A small, light room. size and tone go from 0 to 1.
struct Room
{
    static constexpr int kLines = 6;
    Delay d[2][kLines];
    AllPass smear[2][2];
    float damp[2][kLines] {};
    double sr = 44100.0;
    double walls = -1.0;       // the size right now. The walls slide when you change it, so nothing crackles.
    void prepare (double rate)
    {
        sr = rate; walls = -1.0;
        static const float ap[2][2] = { { 5.1f, 7.7f }, { 5.7f, 8.3f } };
        for (int c = 0; c < 2; ++c)
        {
            for (int k = 0; k < kLines; ++k) { d[c][k].prepare ((int) (rate * 0.2)); damp[c][k] = 0.0f; }
            for (int k = 0; k < 2; ++k) smear[c][k].prepare ((int) (ap[c][k] * 0.001 * rate));
        }
    }
    // Gives only the room, not the sound that goes in.
    void process (float inL, float inR, float seconds, float size, float tone, float& outL, float& outR)
    {
        static const float ms[2][kLines] = { { 31.3f, 41.9f, 53.7f, 67.1f, 79.3f, 97.1f }, { 33.7f, 43.3f, 51.1f, 69.7f, 83.9f, 93.7f } };
        const float in[2] = { inL + 0.25f * inR, inR + 0.25f * inL }, want = 0.35f + 1.0f * size, a = 0.12f + 0.8f * tone;
        if (walls < 0.0 || std::abs (want - walls) < 1.0e-4) walls = want; else walls += (want - walls) * 5.0 / sr;
        const float scale = (float) walls; const bool sliding = ! juce::exactlyEqual ((double) want, walls);
        float o[2] {}, y[2][kLines];
        for (int c = 0; c < 2; ++c)
            for (int k = 0; k < kLines; ++k)
            {
                const float far = ms[c][k] * scale * 0.001f * (float) sr;
                y[c][k] = sliding ? d[c][k].read (far) : d[c][k].at ((int) far);
                damp[c][k] += (y[c][k] - damp[c][k]) * std::min (1.0f, a * 44100.0f / (float) sr);
            }
        float all[2] {};
        for (int c = 0; c < 2; ++c) { for (float q : damp[c]) all[c] += q; all[c] *= 2.0f / (float) kLines; }
        for (int c = 0; c < 2; ++c)
        {
            float s = in[c] * 0.3f;
            for (auto& q : smear[c]) s = q.process (s, 0.6f);
            for (int k = 0; k < kLines; ++k)
            {
                const float len = ms[c][k] * scale * 0.001f, g = std::pow (10.0f, -3.0f * len / std::max (0.05f, seconds));
                // Every line hears all the others, and the odd ones swap sides, so it never rings on one note.
                const int from = k & 1 ? 1 - c : c;
                d[c][k].push (s + (damp[from][k] - all[from]) * std::min (g, 0.99f));
                o[c] += (k & 1) ? -y[c][k] : y[c][k];
            }
        }
        outL = o[0]; outR = o[1];
    }
};

//==============================================================================
// Reads any song file at the sample rate you ask for. Slow, so call it off the sound thread.
inline bool readSound (const juce::File& f, juce::AudioBuffer<float>& out, double rate, double maxSeconds)
{
    juce::AudioFormatManager format; format.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (format.createReaderFor (f));
    if (reader == nullptr || reader->sampleRate < 1000.0) return false;
    const auto n = (int) std::min (reader->lengthInSamples, (juce::int64) (reader->sampleRate * maxSeconds));
    if (n < 16) return false;
    juce::AudioBuffer<float> in (2, n); in.clear();
    reader->read (&in, 0, n, 0, true, true);
    if (std::abs (reader->sampleRate - rate) < 0.5) { out = std::move (in); return true; }
    const double ratio = reader->sampleRate / rate;
    juce::MemoryAudioSource src (in, false);
    juce::ResamplingAudioSource res (&src, false, 2);
    res.setResamplingRatio (ratio); res.prepareToPlay (4096, rate);
    const int m = (int) (n / ratio);
    out.setSize (2, m); out.clear();
    for (int s = 0; s < m; s += 4096) { juce::AudioSourceChannelInfo info (&out, s, std::min (4096, m - s)); res.getNextAudioBlock (info); }
    return true;
}
inline const char* soundFiles() { return "*.wav;*.mp3;*.flac;*.ogg;*.aif;*.aiff"; }
inline bool isSoundFile (const juce::String& path) { return juce::File (path).hasFileExtension ("wav;mp3;flac;ogg;aif;aiff"); }

//==============================================================================
// Remembers what was played, so it can be dragged out as notes. The sound thread writes, the screen reads.
class NoteLog
{
public:
    struct Note { double start = 0.0, length = 0.0; int pitch = 60; float vel = 0.8f; };
    static constexpr int kMax = 1024;
    void clear() { count = 0; }
    // Call from the sound thread. Returns an index for finish().
    int add (double startBeat, int pitch, float vel)
    {
        const int i = count.load (std::memory_order_relaxed);
        if (i >= kMax) return -1;
        auto& s = notes[(size_t) i]; s.start = startBeat; s.length = 0.0; s.pitch = pitch; s.vel = vel;
        count.store (i + 1, std::memory_order_release);
        return i;
    }
    void finish (int i, double beat) { if (i >= 0 && i < count.load (std::memory_order_relaxed)) { auto& s = notes[(size_t) i]; s.length = std::max (0.05, beat - s.start.load()); } }
    std::vector<Note> all() const
    {
        std::vector<Note> v;
        for (int i = 0, n = count.load (std::memory_order_acquire); i < n; ++i) { auto& s = notes[(size_t) i]; v.push_back ({ s.start, s.length, s.pitch, s.vel }); }
        return v;
    }
    int size() const { return count.load(); }
    // tidy: 0 leaves the timing alone, 0.25 moves notes to the nearest 1/16.
    juce::MidiFile midi (double tidy, int channel = 1) const
    {
        juce::MidiFile f; f.setTicksPerQuarterNote (960); juce::MidiMessageSequence q;
        auto v = all();
        double first = 1.0e12, last = 0.0;
        for (auto& n : v) first = std::min (first, n.start);
        first = std::floor (first / 4.0 + 1.0e-6) * 4.0;       // keep its place in the bar
        for (auto& n : v)
        {
            double at = n.start - first, len = std::max (0.1, n.length);
            if (tidy > 0.0) { at = std::round (at / tidy) * tidy; len = std::max (tidy, std::round (len / tidy) * tidy); }
            q.addEvent (juce::MidiMessage::noteOn (channel, juce::jlimit (0, 127, n.pitch), (juce::uint8) juce::jlimit (1, 127, (int) (n.vel * 127.0f))), at * 960.0);
            q.addEvent (juce::MidiMessage::noteOff (channel, juce::jlimit (0, 127, n.pitch)), (at + len) * 960.0 - 1.0);
            last = std::max (last, at + len);
        }
        q.updateMatchedPairs(); q.addEvent (juce::MidiMessage::endOfTrack(), std::ceil (last / 4.0) * 4.0 * 960.0);
        f.addTrack (q);
        return f;
    }
private:
    struct Slot { std::atomic<double> start { 0.0 }, length { 0.0 }; std::atomic<int> pitch { 60 }; std::atomic<float> vel { 0.8f }; };
    std::array<Slot, kMax> notes;
    std::atomic<int> count { 0 };
};

// Lays buttons side by side.
inline void layRow (juce::Rectangle<int> r, std::initializer_list<juce::Component*> list, int gap = 8)
{
    const int n = (int) list.size(), w = (r.getWidth() + gap) / std::max (1, n);
    int x = r.getX();
    for (auto* c : list) { if (c != nullptr) c->setBounds (x, r.getY(), w - gap, r.getHeight()); x += w; }
}

// Moves a control from a picture or a button, so your DAW can record it.
inline void setControl (FxProcessor& p, const juce::String& id, float value)
{
    if (auto* q = p.apvts.getParameter (id)) { q->beginChangeGesture(); q->setValueNotifyingHost (q->convertTo0to1 (value)); q->endChangeGesture(); }
}
inline float getControl (const FxProcessor& p, const juce::String& id) { return p.apvts.getRawParameterValue (id)->load(); }
} // namespace msg::fx
