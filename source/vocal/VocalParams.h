#pragma once
#include <array>
#include "msg/Bands.h"

// Every control in MSG (the vocal plugin), grouped by tab.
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
inline constexpr const char* kScaleDesc = "Which notes are allowed. Chromatic is every note. Minor suits dark hyperpop and rap.";
inline constexpr std::array<const char*, 8> kScaleNames { "Chromatic", "Major", "Minor", "Minor Pentatonic",
                                                          "Major Pentatonic", "Harmonic Minor", "Dorian", "Phrygian" };

inline constexpr KnobInfo kCronk     { "cronk", "Cronk", 0, 100, 50, "%",
    "How robotic the tuning sounds. Low is smooth, high is gritty." };
inline constexpr KnobInfo kFormant   { "formant", "Formant", -12, 12, 0, "st",
    "Changes your voice, not the note. Up is cuter, down is deeper." };
inline constexpr KnobInfo kTranspose { "transpose", "Transpose", -12, 12, 0, "st",
    "Moves your voice up or down. It stays in your key." };
inline constexpr KnobInfo kSpeed     { "speed", "Retune speed", 0, 200, 0, "ms",
    "How fast notes snap. Instant is robotic, higher is more natural." };

inline constexpr KnobInfo kEzBoost   { "ezboost", "Ezempic boost", 0, 100, 0, "%",
    "Helps Ezempic. Keeps your voice small on every note the autotune picks, and keeps the doubles thin." };

inline constexpr KnobInfo kMelody    { "melody", "Melody boost", 0, 100, 50, "%",
    "Fewer small notes and wobbles on the way to the next note." };

inline constexpr int kNumHarmonies = 4;
inline constexpr std::array<const char*, 7> kHarmonyNames { "None", "+3rd", "+5th", "+Octave", "-3rd", "-5th", "-Octave" };
inline constexpr const char* kHarmonyDesc = "Adds an extra voice that follows your key. Pick the interval, then set its level.";

//------------------------------------------------------------------ EQ
// Tone match: listens to the voice and gently shapes it toward one of these tones.
// Levels of each octave band compared with 1 kHz, in dB. Starting points, not measurements.
struct ToneStyle { const char* name; Curve target; };
inline constexpr std::array<ToneStyle, 6> kToneStyles {{
    { "Bright pop",     { -24.0f, -14.0f, -4.0f,  0.0f, 0.0f, 0.0f, -1.0f, -3.0f,  -6.0f, -11.0f } },
    { "Hyperpop shine", { -26.0f, -16.0f, -6.0f, -2.0f,-1.0f, 0.0f,  0.0f, -1.5f,  -4.0f,  -8.0f } },
    { "Upfront rap",    { -24.0f, -12.0f, -3.0f,  0.0f, 0.0f, 0.0f, -0.5f, -4.0f,  -9.0f, -16.0f } },
    { "Airy",           { -26.0f, -16.0f, -6.0f, -2.0f,-1.0f, 0.0f, -2.0f, -3.5f,  -5.0f,  -7.0f } },
    { "Warm",           { -22.0f, -10.0f, -1.0f,  1.0f, 0.5f, 0.0f, -3.5f, -8.0f, -13.0f, -21.0f } },
    { "Phone",          { -40.0f, -30.0f,-18.0f, -8.0f,-2.0f, 0.0f,  0.0f, -6.0f, -20.0f, -35.0f } },
}};
inline constexpr const char* kToneStyleId = "tonestyle";
inline constexpr const char* kToneStyleDesc = "The tone you want your voice to have. Tone match moves toward it.";
inline constexpr KnobInfo kToneMatch { "tonematch", "Tone match", 0, 100, 0, "%",
    "Listens to your voice and shapes it toward the tone you picked. 0 is off. The dashed line shows what it adds." };

//------------------------------------------------------------------ Vocal
inline constexpr KnobInfo kAmount { "amount", "MSG", 0, 100, 100, "%",
    "Turns all the Vocal and Effects controls up or down together. 0 is off, 100 is the full preset." };

inline constexpr std::array<KnobInfo, 12> kVocal {{
    { "gate",     "Gate",       0, 100,   0, "", "Turns down noise and room sound between your words. Too much cuts off quiet words." },
    { "clean",    "Clean",      0, 100,  70, "", "Cuts rumble and muddy low sound so the voice is clear." },
    { "body",     "Body",       0, 100,   0, "", "Adds warmth and weight in the low mids. Good for thin voices." },
    { "presence", "Presence",   0, 100,  30, "", "Brings the voice forward so the words cut through the beat." },
    { "punch",    "Punch",      0, 100,  60, "", "Compression. Evens out loud and quiet words so every word is heard." },
    { "level",    "Auto level", 0, 100, 100, "", "Keeps your voice at a steady volume before everything else, like an automatic fader." },
    { "deess",    "De-ess",     0, 100,  60, "", "Softens sharp S and T sounds. Autotune can make these harsh." },
    { "squash",   "Squash",     0, 100,  40, "", "A heavy squeeze in three bands. Lifts breaths and tails and makes the autotune sparkle." },
    { "air",      "Air",        0, 100,  65, "", "Adds brightness and shine on top." },
    { "buzz",     "Buzz",       0, 100,  30, "", "Brings out the buzzy, electronic edge of the autotune. The robot sound." },
    { "grit",     "Grit",       0, 100,  20, "", "Adds warm distortion and crunch." },
    { "radio",    "Radio",      0, 100,   0, "", "Makes the voice small and thin, like a phone or an old radio." },
}};
enum VocalIndex { kGate, kClean, kBody, kPresence, kPunch, kLevel, kDeess, kSquash, kAir, kBuzz, kGrit, kRadio };

//------------------------------------------------------------------ Effects
inline constexpr std::array<KnobInfo, 10> kFx {{
    { "doubles", "Doubles",      0, 100, 35, "", "Two slightly detuned copies, left and right. Makes the voice wide and shimmery." },
    { "width",   "Width",        0, 100,  0, "", "Spreads the voice wider in stereo. It still sounds right on a phone speaker." },
    { "chorus",  "Chorus",       0, 100,  0, "", "A soft, swirly shimmer. Dreamy on long notes." },
    { "phaser",  "Phaser",       0, 100,  0, "", "A sweeping, whooshing sound that moves left and right." },
    { "echo",    "Echo",         0, 100, 18, "", "A delay that bounces left and right, in time with your song." },
    { "echorep", "Echo repeats", 0, 100, 20, "", "How many times the echo repeats. High numbers ring out for a long time." },
    { "space",   "Space",        0, 100, 30, "", "Reverb. Puts the voice in a room or a big hall." },
    { "size",    "Size",         0, 100, 45, "", "How big the reverb room is. Small is a vocal booth, big is a hall." },
    { "duck",    "Ducking",      0, 100, 30, "", "Turns the echo and reverb down while you sing and back up in the gaps, so words stay clear." },
    { "fxtone",  "FX tone",   -100, 100,  0, "", "Makes the echo and reverb darker (left) or brighter (right)." },
}};
enum FxIndex { kDoubles, kWidth, kChorus, kPhaser, kEcho, kEchoRep, kSpace, kSize, kDuck, kFxTone };

inline constexpr const char* kEchoTimeId = "echotime";
inline constexpr const char* kEchoTimeDesc = "How far apart the echoes are. It follows your DAW tempo.";
inline constexpr std::array<const char*, 6> kEchoTimeNames { "1/4 note", "1/8 note", "1/8 dotted", "1/16 note", "1/4 dotted", "1/2 note" };
inline constexpr std::array<float, 6> kEchoTimeBeats { 1.0f, 0.5f, 0.75f, 0.25f, 1.5f, 2.0f };

//------------------------------------------------------------------ More FX
// Extra sound design effects. All of them start at 0 (off) and follow the MSG knob.
inline constexpr std::array<KnobInfo, 10> kMoreFx {{
    { "vocoder",  "Vocoder",      0, 100, 0, "", "Turns your voice into a singing synth. It plays the note the autotune picked, so it stays in key." },
    { "subvoice", "Sub voice",    0, 100, 0, "", "A deep, smooth tone one octave under your note. Makes the voice huge on big speakers." },
    { "vibrato",  "Vibrato",      0, 100, 0, "", "Makes the pitch wobble up and down, like a singer holding a note. Works with the autotune." },
    { "shimmer",  "Shimmer",      0, 100, 0, "", "Adds an octave up copy into the reverb. Sounds like angels or a glowing pad behind you." },
    { "flanger",  "Flanger",      0, 100, 0, "", "A metallic jet plane whoosh that sweeps slowly through the voice." },
    { "ringmod",  "Ring mod",     0, 100, 0, "", "A metallic robot voice. It is tuned to your note, so it stays musical." },
    { "megaphone","Megaphone",    0, 100, 0, "", "Thin, loud and distorted, like shouting through a megaphone. Great for rage and ravecore." },
    { "whisper",  "Whisper",      0, 100, 0, "", "Adds breathy air that follows your words. Sounds like a whisper layer under you." },
    { "tremolo",  "Tremolo",      0, 100, 0, "", "Pulses the volume up and down in time with your song. Set the speed with Motion rate." },
    { "sweep",    "Filter sweep", 0, 100, 0, "", "A filter that opens and closes in time with your song, like a wah. Set the speed with Motion rate." },
}};
enum MoreFxIndex { kVocoder, kSubVoice, kVibrato, kShimmer, kFlanger, kRingMod, kMegaphone, kWhisper, kTremolo, kSweep };

inline constexpr const char* kVocoderChordId = "vchord";
inline constexpr const char* kVocoderChordDesc = "Which notes the vocoder plays. Single is one note, the others play a chord built on your note.";
inline constexpr std::array<const char*, 5> kVocoderChordNames { "Single", "Power", "Major", "Minor", "Octaves" };
inline constexpr const char* kMotionRateId = "mrate";
inline constexpr const char* kMotionRateDesc = "How fast Tremolo and Filter sweep move, in time with your song.";
inline constexpr std::array<const char*, 6> kMotionRateNames { "1 bar", "1/2 note", "1/4 note", "1/8 note", "1/16 note", "1/8 triplet" };
inline constexpr std::array<double, 6> kMotionRateBeats { 4.0, 2.0, 1.0, 0.5, 0.25, 1.0 / 3.0 };

inline constexpr KnobInfo kOutput { "output", "Output", -12, 12, 0, "dB",
    "Final volume. Turn it down if MSG makes the track too loud." };

//------------------------------------------------------------------ Glitch
inline constexpr const char* kGlitchId = "glitch";
inline constexpr const char* kGlitchDesc = "Hold to glitch, or click Stay on. You can also draw it in an automation lane.";
inline constexpr const char* kGlitchTypeId = "gtype";
inline constexpr const char* kGlitchTypeDesc = "What the glitch does. Stutter repeats, Reverse plays backwards, Tape stop slows to a halt.";
inline constexpr std::array<const char*, 6> kGlitchTypeNames { "Stutter", "Reverse", "Tape stop", "Scramble", "Half speed", "Roll up" };
inline constexpr const char* kGlitchRateId = "grate";
inline constexpr const char* kGlitchRateDesc = "How long each repeated slice is. Short slices sound buzzy, long ones sound like a loop.";
inline constexpr std::array<const char*, 6> kGlitchRateNames { "1/2 note", "1/4 note", "1/8 note", "1/16 note", "1/32 note", "1/8 triplet" };
inline constexpr std::array<double, 6> kGlitchRateBeats { 2.0, 1.0, 0.5, 0.25, 0.125, 1.0 / 3.0 };
inline constexpr const char* kAutoLenId = "glen";
inline constexpr const char* kAutoLenDesc = "How long each automatic glitch lasts.";
inline constexpr std::array<const char*, 3> kAutoLenNames { "1 beat", "2 beats", "1 bar" };
inline constexpr std::array<double, 3> kAutoLenBeats { 1.0, 2.0, 4.0 };
inline constexpr const char* kChopRateId = "choprate";
inline constexpr const char* kChopRateDesc = "How fast the chop cuts in and out, in time with your song.";
inline constexpr std::array<const char*, 6> kChopRateNames { "1/4 note", "1/8 note", "1/16 note", "1/32 note", "1/8 triplet", "1/16 triplet" };
inline constexpr std::array<double, 6> kChopRateBeats { 1.0, 0.5, 0.25, 0.125, 1.0 / 3.0, 1.0 / 6.0 };

inline constexpr std::array<KnobInfo, 7> kGlitchKnobs {{
    { "gauto",   "Auto glitch",   0, 100,   0, "%",  "Glitches by itself at random, in time with the beat. Higher glitches more often." },
    { "gpitch",  "Glitch pitch", -12, 12,   0, "st", "Pitches the glitched sound up or down." },
    { "gfilter", "Glitch filter", -100, 100, 0, "",  "Makes the glitch darker (left) or thinner (right)." },
    { "gmix",    "Glitch mix",    0, 100, 100, "%",  "How much glitch you hear. 100 is only the glitch, lower blends it with your voice." },
    { "crush",   "Crush",         0, 100,   0, "",   "Digital crunch. Lowers the quality like an old game console." },
    { "chop",    "Chop",          0, 100,   0, "",   "Cuts the voice in and out in time with the beat. A classic ravecore trick." },
    { "tape",    "Tape wobble",   0, 100,   0, "",   "Makes the pitch wobble like an old tape or a warped record." },
}};
enum GlitchKnob { kGAuto, kGPitch, kGFilter, kGMix, kCrush, kChop, kTape };
} // namespace msg::vocal
