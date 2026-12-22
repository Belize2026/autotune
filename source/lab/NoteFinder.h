#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <atomic>
#include <functional>
#include <vector>

// Listens to a melody or chords and writes down the notes, using the Basic Pitch model (Spotify, Apache 2.0 licence).
namespace msg::lab
{
struct FoundNote { double start = 0.0, length = 0.0; int pitch = 60; float loudness = 0.7f; };   // times in seconds

struct NoteFinderSettings
{
    float onset = 0.5f;          // how sure it must be that a note starts. Lower finds more notes.
    float hold = 0.3f;           // how sure it must be that a note is still going
    double shortest = 0.09;      // seconds
    int lowest = 21, highest = 108;
    bool oneAtATime = false;     // keep only the main tune
};

struct NoteGrid { int frames = 0; std::vector<float> notes, onsets; };   // frames x 88
constexpr double kNoteFrameSeconds = 256.0 / 22050.0;

class NoteFinder
{
public:
    NoteFinder();
    ~NoteFinder();
    bool load (const juce::File& modelFolder);
    // Slow, so call it from a background thread. Audio can be any sample rate.
    NoteGrid listen (const juce::AudioBuffer<float>& audio, double sampleRate, std::atomic<bool>& cancel,
                     std::function<void (float)> progress = {}) const;
    static std::vector<FoundNote> findNotes (const NoteGrid&, const NoteFinderSettings&);
    // For tests: one window of 43844 samples at 22.05 kHz.
    bool runWindow (const float* audio, std::vector<float>& notes, std::vector<float>& onsets, std::vector<float>& contours) const;
private:
    struct Model;
    std::unique_ptr<Model> model;
};

juce::MidiFile notesToMidi (const std::vector<FoundNote>&, double bpm);
} // namespace msg::lab
