#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <complex>
#include <vector>

// Works out the speed, the key and the hits of a song.
namespace msg::lab
{
struct SongFacts
{
    double bpm = 120.0;
    double firstBeat = 0.0;       // seconds to the start of the first bar
    int key = 0;                  // 0 is C
    bool minor = true;
    std::vector<int> hits;        // where drums and notes start, in samples
};

// The audio must be 44.1 kHz.
SongFacts findFacts (const juce::AudioBuffer<float>&);
void findKey (const juce::AudioBuffer<float>&, int& key, bool& minor);

struct KeyGuess
{
    bool ok = false;
    int key = 0; bool minor = true;            // the best answer
    int nextKey = 0; bool nextMinor = true;    // the best answer with other notes
    float lead = 0.0f;                         // how far the best answer is in front of the next one
    float fit = 0.0f;                          // how well the notes fit the key, up to 1
    float cents = 0.0f;                        // how far the song sits from normal piano tuning
};
// Works at any sample rate.
KeyGuess guessKey (const juce::AudioBuffer<float>&, double rate);
// From how long somebody sang each of the 12 notes. Much better than the one above for a single voice.
KeyGuess guessKey (const std::array<float, 12>& notes);
juce::String keyName (int key, bool minor);
} // namespace msg::lab
