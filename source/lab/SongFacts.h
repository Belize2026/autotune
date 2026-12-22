#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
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
juce::String keyName (int key, bool minor);
} // namespace msg::lab
