#pragma once
#include <array>

// Every control in MSG (the vocal plugin), grouped by section.
// The description is shown under each control in the plugin window.
namespace msg::vocal
{
struct KnobInfo
{
    const char* id;
    const char* name;
    float minValue, maxValue, defaultValue;
    const char* unit;
    const char* description;
};

//------------------------------------------------------------------ Autotune
inline constexpr const char* kTuneOnId = "power";
inline constexpr const char* kTuneOnDesc = "Turns the autotune on or off. MSG still works on your voice when it is off.";
inline constexpr const char* kKeyId = "key";
inline constexpr const char* kKeyDesc = "The key of your song. The autotune only snaps to notes in this key.";
inline constexpr std::array<const char*, 12> kKeyNames { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
inline constexpr const char* kScaleId = "scale";
inline constexpr const char* kScaleDesc = "Which notes of the key are allowed. Chromatic allows every note. Minor suits most dark hyperpop and rap.";
inline constexpr std::array<const char*, 8> kScaleNames { "Chromatic", "Major", "Minor", "Minor Pentatonic",
                                                          "Major Pentatonic", "Harmonic Minor", "Dorian", "Phrygian" };

inline constexpr KnobInfo kCronk   { "cronk", "Cronk", 0, 100, 50, "%",
    "How harsh and robotic the tuning sounds. Low is smooth, high is gritty and metallic. Notes always snap instantly." };
inline constexpr KnobInfo kFormant { "formant", "Formant", -12, 12, 0, "st",
    "Changes the character of your voice without changing the note. Up sounds smaller and cuter, down sounds deeper." };

inline constexpr int kNumHarmonies = 4;
inline constexpr std::array<const char*, 7> kHarmonyNames { "None", "+3rd", "+5th", "+Octave", "-3rd", "-5th", "-Octave" };
inline constexpr const char* kHarmonyDesc = "Adds an extra voice that follows your key. Pick the interval, then set its level.";

//------------------------------------------------------------------ Vocal
inline constexpr KnobInfo kAmount { "amount", "MSG", 0, 100, 100, "%",
    "Turns all the Vocal and Effects controls up or down together. 0 is off, 100 is the full preset." };

inline constexpr std::array<KnobInfo, 8> kVocal {{
    { "clean",  "Clean",  0, 100, 70, "", "Cuts rumble and muddy low sound so the voice is clear." },
    { "punch",  "Punch",  0, 100, 60, "", "Evens out loud and quiet words so every word is heard." },
    { "deess",  "De-ess", 0, 100, 60, "", "Softens sharp S and T sounds. Autotune can make these harsh." },
    { "buzz",   "Buzz",   0, 100, 30, "", "Brings out the buzzy, electronic edge of the autotune. The robot sound." },
    { "grit",   "Grit",   0, 100, 20, "", "Adds warm distortion and crunch." },
    { "radio",  "Radio",  0, 100,  0, "", "Makes the voice small and thin, like a phone or an old radio." },
    { "squash", "Squash", 0, 100, 40, "", "A heavy squeeze in three bands. Lifts breaths and tails and makes the autotune sparkle." },
    { "air",    "Air",    0, 100, 65, "", "Adds brightness and shine on top." },
}};
enum VocalIndex { kClean, kPunch, kDeess, kBuzz, kGrit, kRadio, kSquash, kAir };

//------------------------------------------------------------------ Effects
inline constexpr std::array<KnobInfo, 4> kFx {{
    { "doubles", "Doubles", 0, 100, 35, "", "Two slightly detuned copies, left and right. Makes the voice wide and shimmery." },
    { "echo",    "Echo",    0, 100, 18, "", "A delay that bounces left and right, in time with your song." },
    { "space",   "Space",   0, 100, 30, "", "Reverb. Puts the voice in a room or a big hall." },
    { "size",    "Size",    0, 100, 45, "", "How big the reverb room is. Small is a vocal booth, big is a hall." },
}};
enum FxIndex { kDoubles, kEcho, kSpace, kSize };

inline constexpr const char* kEchoTimeId = "echotime";
inline constexpr const char* kEchoTimeDesc = "How far apart the echoes are. It follows your DAW tempo.";
inline constexpr std::array<const char*, 6> kEchoTimeNames { "1/4 note", "1/8 note", "1/8 dotted", "1/16 note", "1/4 dotted", "1/2 note" };
inline constexpr std::array<float, 6> kEchoTimeBeats { 1.0f, 0.5f, 0.75f, 0.25f, 1.5f, 2.0f };

inline constexpr KnobInfo kOutput { "output", "Output", -12, 12, 0, "dB",
    "Final volume. Turn it down if MSG makes the track too loud." };
} // namespace msg::vocal
