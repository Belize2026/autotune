#pragma once
#include <array>
#include <initializer_list>
#include <vector>

// Bass Enhancer: every control, its description, and the presets.
namespace msg::bass
{
struct KnobInfo
{
    const char* id;
    const char* name;
    float minValue, maxValue, defaultValue;
    const char* unit;
    const char* description;
};

inline constexpr KnobInfo kAmount { "amount", "MSG", 0, 100, 100, "%",
    "Turns the Bass and Kick and pump controls up or down together. 0 is off, 100 is the full preset." };

//------------------------------------------------------------------ Bass tab
inline constexpr std::array<KnobInfo, 12> kKnobs {{
    { "weight", "Weight",         0, 100,  0, "", "Boosts the main note of your bass. It follows the note when it changes, so every note hits." },
    { "suboct", "Sub octave",     0, 100,  0, "", "Adds a clean note one octave lower. For higher basses. It fades out by itself if your 808 is already very low." },
    { "phone",  "Phone bass",     0, 100,  0, "", "Adds higher notes on top of the bass, so you can hear it on phones and laptops." },
    { "growl",  "Growl",          0, 100,  0, "", "Folds the sound over itself for a snarling, angry bass. The low end stays solid." },
    { "clip",   "Clip",           0, 100,  0, "", "Pushes the bass until it flattens. The loud, crunchy 808 sound." },
    { "punch",  "Punch",       -100, 100,  0, "", "Makes the start of each note hit harder (right) or softer (left)." },
    { "length", "Length",      -100, 100,  0, "", "Makes the tail of each note shorter (left) or longer (right)." },
    { "even",   "Even out",       0, 100,  0, "", "Keeps every note at a similar volume, so none jump out or vanish." },
    { "clean",  "Clean",          0, 100,  0, "", "Removes rumble you cannot hear and takes away mud." },
    { "tight",  "Tight low end",  0, 100,  0, "", "Keeps the lowest part in the middle, so it sounds solid in clubs and cars." },
    { "width",  "Top width",      0, 100,  0, "", "Spreads only the higher part of the bass left and right. The sub stays in the middle." },
    { "tone",   "Tone",        -100, 100,  0, "", "Makes the top of the bass darker (left) or brighter (right)." },
}};
enum KnobIndex { kWeight, kSubOct, kPhone, kGrowl, kClip, kPunch, kLength, kEven, kClean, kTight, kWidth, kTone };

//------------------------------------------------------------------ Kick and pump tab
inline constexpr KnobInfo kDuck { "duck", "Kick duck", 0, 100, 0, "",
    "Turns the bass down each time the kick hits. Send your kick to the sidechain in your DAW." };
inline constexpr KnobInfo kDuckSpeed { "duckspeed", "Duck speed", 0, 100, 40, "",
    "How fast the bass comes back after the kick. Low is quick, high is slow." };
inline constexpr KnobInfo kPump { "pump", "Pump", 0, 100, 0, "",
    "Dips the bass on every beat by itself, in time with your song. No kick or sidechain needed." };
inline constexpr KnobInfo kPumpLength { "pumplen", "Pump length", 10, 100, 60, "%",
    "How much of each beat the dip lasts. Short is a quick dip, long is a big rave pump." };

inline constexpr const char* kDuckWhereId = "duckwhere";
inline constexpr const char* kDuckWhereDesc = "Low end ducks only the bottom, so the crunch keeps going. Whole bass ducks everything.";
inline constexpr std::array<const char*, 2> kDuckWhereNames { "Low end", "Whole bass" };
inline constexpr const char* kPumpRateId = "pumprate";
inline constexpr const char* kPumpRateDesc = "How often the pump dips. 1/4 note is once every beat.";
inline constexpr std::array<const char*, 4> kPumpRateNames { "1/2 note", "1/4 note", "1/8 note", "1/16 note" };
inline constexpr std::array<double, 4> kPumpRateBeats { 2.0, 1.0, 0.5, 0.25 };

inline constexpr const char* kPhoneCheckId = "phonecheck";
inline constexpr const char* kPhoneCheckDesc = "Lets you hear roughly what a phone speaker plays. Turn it off before you export.";
inline constexpr KnobInfo kOutput { "output", "Output", -24, 6, 0, "dB",
    "Final volume of the bass. Peaks never go over -1 dB." };

// "Can a phone play it?" says yes above this level.
inline constexpr float kPhoneOkDb = -17.0f;

//------------------------------------------------------------------ Presets
struct Setting { const char* id; float value; };
struct Preset
{
    const char* name;
    const char* description;
    std::vector<Setting> settings;
};

namespace detail
{
    // Weight, Sub octave, Phone bass, Growl, Clip, Punch, Length, Even out, Clean, Tight, Top width, Tone
    inline std::vector<Setting> bass (std::array<float, 12> k, std::initializer_list<Setting> extra = {})
    {
        std::vector<Setting> s;
        for (size_t i = 0; i < kKnobs.size(); ++i) s.push_back ({ kKnobs[i].id, k[i] });
        for (auto& e : extra) s.push_back (e);
        return s;
    }
}

inline const std::vector<Preset> kPresets {
    { "Bass goodiser",    "A bit of everything. A good start for any bass or 808.",
      detail::bass ({ 35,  0, 40,  0, 20,  15,   0, 40, 45, 80, 20,   0 }) },
    { "Hyperpop 808",     "Loud, crunchy and bright. Cuts through a busy hyperpop beat.",
      detail::bass ({ 40,  0, 55, 25, 55,  30,   0, 45, 45, 90, 35,  25 }) },
    { "Scenecore Synth",  "Wide and buzzy on top with a new sub underneath. For synth basses.",
      detail::bass ({ 30, 45, 40, 35, 30,  10,   0, 45, 40, 90, 60,  30 }) },
    { "Ravecore Pump",    "Hard and distorted, pumping on every beat.",
      detail::bass ({ 35,  0, 45, 45, 60,  25,   0, 50, 50, 90, 40,  20 }, { { "pump", 75 }, { "pumprate", 1 }, { "pumplen", 65 } }) },
    { "Digicore Crunch",  "Rough and blown out, but the low end stays solid.",
      detail::bass ({ 35,  0, 50, 40, 70,  20,   0, 55, 45, 90, 25,  10 }) },
    { "Trap 808",         "Deep and long with a clean punch.",
      detail::bass ({ 50,  0, 40,  0, 25,  25,  30, 35, 40, 100, 10, -5 }) },
    { "Rage 808",         "Snarling and very clipped. Big and angry.",
      detail::bass ({ 45,  0, 50, 60, 80,  30,  10, 60, 45, 100, 30, 15 }) },
    { "Clean Sub",        "Just the deep part, smooth and steady. No crunch.",
      detail::bass ({ 45,  0,  0,  0,  0,   0,  10, 55, 50, 100,  0, -60 }) },
    { "Phone Ready",      "For when your 808 disappears on a phone speaker.",
      detail::bass ({ 20,  0, 90, 10, 20,  10,   0, 45, 40, 90, 15,  20 }) },
    { "Short and Punchy", "Quick, tight notes that leave space for the kick.",
      detail::bass ({ 35,  0, 40, 10, 25,  50, -55, 35, 50, 100, 10,  5 }) },
    { "Under the Kick",   "Ducks when the kick hits. Send your kick to the sidechain.",
      detail::bass ({ 35,  0, 40,  0, 25,  10,   0, 40, 45, 100, 15,  0 }, { { "duck", 70 }, { "duckwhere", 0 }, { "duckspeed", 35 } }) },
    { "Lo-fi Bass",       "Soft, warm and dark.",
      detail::bass ({ 30,  0, 25,  0, 20, -25,  10, 45, 35, 80,  0, -45 }) },
};
} // namespace msg::bass
