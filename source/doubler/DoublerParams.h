#pragma once
#include <array>
#include <vector>

// MSG Doubler: controls and presets.
namespace msg::doubler
{
struct KnobInfo
{
    const char* id;
    const char* name;
    float minValue, maxValue, defaultValue;
    const char* unit;
    const char* description;
};

inline constexpr KnobInfo kLevel { "level", "Double level", -24, 6, 0, "dB",
    "How loud the double is." };

inline constexpr const char* kVoicesId = "voices";
inline constexpr const char* kVoicesDesc = "How many copies to make. More copies sound thicker, like a stack of takes.";
inline constexpr std::array<const char*, 3> kVoicesNames { "1 double", "2 doubles", "4 doubles" };
inline constexpr std::array<int, 3> kVoicesCount { 1, 2, 4 };

inline constexpr const char* kOctaveId = "octave";
inline constexpr const char* kOctaveDesc = "Adds a copy an octave up or down, for a big hyperpop or trap stack.";
inline constexpr std::array<const char*, 3> kOctaveNames { "Off", "Octave up", "Octave down" };

inline constexpr const char* kListenId = "listen";
inline constexpr const char* kListenDesc = "What you hear. Double only is just the double. Mix plays it with your voice. Recordings are always the double only.";
inline constexpr std::array<const char*, 2> kListenNames { "Double only", "Mix with voice" };

inline constexpr std::array<KnobInfo, 8> kKnobs {{
    { "tight",   "Tightness",    0, 100, 70, "",   "How closely the double follows your timing. Low sounds loose, like a real second take." },
    { "pitch",   "Pitch drift",  0, 100, 35, "",   "How much the double wanders off your pitch. A little sounds real, a lot sounds wobbly." },
    { "width",   "Width",        0, 100, 70, "",   "How far left and right the copies go." },
    { "pan",     "Pan",       -100, 100,  0, "",   "Moves the whole double left or right. Useful with a single double." },
    { "octlevel","Octave level", 0, 100, 50, "",   "How loud the octave copy is." },
    { "whisper", "Whisper",      0, 100,  0, "",   "Adds a breathy whisper layer that follows your words." },
    { "tone",    "Tone",      -100, 100,  0, "",   "Makes the double darker (left) or brighter (right) so it sits behind your main voice." },
    { "lowcut",  "Low cut",      0, 100, 30, "",   "Removes low end from the double so it does not get muddy with your main voice." },
}};
enum KnobIndex { kTight, kPitch, kWidth, kPan, kOctLevel, kWhisper, kTone, kLowCut };

struct Setting { const char* id; float value; };
struct Preset { const char* name; const char* description; std::vector<Setting> settings; };

inline const std::vector<Preset> kPresets {
    { "Tight double",   "One close double on both sides. The classic thick lead vocal.",
      { { "voices", 1 }, { "tight", 85 }, { "pitch", 25 }, { "width", 70 } } },
    { "Loose double",   "Sounds like you sang it twice. More timing and pitch drift.",
      { { "voices", 1 }, { "tight", 35 }, { "pitch", 55 }, { "width", 80 } } },
    { "Wide stack",     "Four copies spread wide. A huge chorus or hook.",
      { { "voices", 2 }, { "tight", 60 }, { "pitch", 45 }, { "width", 100 }, { "tone", -15 } } },
    { "Whisper double", "A breathy whisper that follows your words. Great on rap hooks and hyperpop verses.",
      { { "voices", 0 }, { "tight", 80 }, { "pitch", 20 }, { "width", 40 }, { "whisper", 70 }, { "tone", 30 }, { "level", -3 } } },
    { "Octave up",      "A double one octave higher on top of your voice.",
      { { "voices", 1 }, { "tight", 80 }, { "width", 60 }, { "octave", 1 }, { "octlevel", 60 } } },
    { "Octave down",    "A deep double one octave lower. Dark and heavy.",
      { { "voices", 1 }, { "tight", 80 }, { "width", 50 }, { "octave", 2 }, { "octlevel", 60 }, { "tone", -20 } } },
    { "Hyperpop stack", "Four bright copies plus an octave up. Glossy and loud.",
      { { "voices", 2 }, { "tight", 75 }, { "pitch", 40 }, { "width", 100 }, { "octave", 1 }, { "octlevel", 35 }, { "tone", 35 } } },
    { "Adlib double",   "One loose double, panned left, for adlibs.",
      { { "voices", 0 }, { "tight", 45 }, { "pitch", 40 }, { "pan", -60 }, { "lowcut", 55 }, { "level", -4 } } },
};
} // namespace msg::doubler
