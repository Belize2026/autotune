#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <atomic>
#include <functional>

// Splits a finished song into vocals, drums, bass and everything else, using the Spleeter model (Deezer, MIT licence).
namespace msg::lab
{
constexpr int kNumStems = 4;
constexpr const char* kStemNames[] = { "Vocals", "Drums", "Bass", "Other" };

// Where the models live: inside the plugin itself.
juce::File findModelFolder();

struct SplitResult
{
    std::array<juce::AudioBuffer<float>, kNumStems> stems;
    juce::String error;   // empty if it worked
};

// Slow, so call it from a background thread. The input must be stereo at 44.1 kHz.
// Set cancel to true to stop early. progress goes from 0 to 1.
SplitResult splitSong (const juce::AudioBuffer<float>& song, const juce::File& modelFolder,
                       std::atomic<bool>& cancel, std::function<void (float)> progress);

// For tests: runs one part of one model. 512 x 1024 x 2 loudness values in and out.
std::vector<float> runStemModel (const juce::File& model, const std::vector<float>& input);
} // namespace msg::lab
