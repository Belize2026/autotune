#pragma once
#include <array>

// MSG Master: controls, genres and presets.
namespace msg::master
{
//------------------------------------------------------------------ Genres
// Auto EQ bands (octaves).
inline constexpr int kNumBands = 10;
inline constexpr std::array<float, kNumBands> kBandHz { 31.5f, 63.0f, 125.0f, 250.0f, 500.0f, 1000.0f, 2000.0f, 4000.0f, 8000.0f, 16000.0f };

struct Genre
{
    const char* name;
    // Target tonal balance: level of each octave band compared with 1 kHz, in dB.
    // These are starting targets based on the usual sound of each genre, not measurements of real songs.
    std::array<float, kNumBands> target;
    const char* loudnessHint;
};

inline constexpr std::array<Genre, 12> kGenres {{
    { "Universal",  { 5.0f, 8.0f, 6.0f, 3.0f, 1.5f, 0.0f, -2.0f, -4.5f, -7.5f, -12.0f }, "Most songs on streaming sites are mastered to about -9 to -11 LUFS." },
    { "Hyperpop",   { 6.0f, 9.0f, 5.0f, 1.5f, 0.0f, 0.0f, -1.0f, -2.5f, -5.0f,  -8.5f }, "Hyperpop is usually mastered loud, about -7 to -8 LUFS." },
    { "Scenecore",  { 4.0f, 7.0f, 5.0f, 2.0f, 0.5f, 0.0f, -1.0f, -2.0f, -4.5f,  -8.0f }, "Scenecore is usually loud and bright, about -7 to -9 LUFS." },
    { "Ravecore",   { 6.0f,10.0f, 6.0f, 2.0f, 0.0f, 0.0f, -1.0f, -3.0f, -5.5f,  -9.0f }, "Ravecore is usually very loud, about -6 to -7 LUFS." },
    { "Digicore",   { 7.0f,10.0f, 6.0f, 2.0f, 0.5f, 0.0f, -1.5f, -3.0f, -5.5f,  -9.5f }, "Digicore is usually loud and rough, about -7 to -8 LUFS." },
    { "Trap / Rap", { 9.0f,11.0f, 6.0f, 2.5f, 1.0f, 0.0f, -2.0f, -4.0f, -7.0f, -11.0f }, "Trap and rap are usually mastered to about -7 to -9 LUFS." },
    { "Rage",       { 8.0f,11.0f, 6.0f, 1.5f, 0.0f, 0.0f, -1.0f, -3.0f, -6.0f, -10.0f }, "Rage is usually very loud, about -6 to -7 LUFS." },
    { "Pop",        { 4.0f, 7.0f, 5.0f, 2.5f, 1.0f, 0.0f, -1.5f, -3.5f, -6.5f, -10.5f }, "Pop is usually mastered to about -8 to -10 LUFS." },
    { "R&B",        { 6.0f, 9.0f, 6.5f, 3.5f, 1.5f, 0.0f, -2.5f, -5.0f, -8.5f, -13.0f }, "R&B is usually softer, about -9 to -11 LUFS." },
    { "EDM / House",{ 6.0f, 9.0f, 6.0f, 2.0f, 0.5f, 0.0f, -1.5f, -3.5f, -6.0f, -10.0f }, "EDM and house are usually loud, about -6 to -8 LUFS." },
    { "Rock",       { 2.0f, 5.0f, 5.0f, 3.0f, 1.5f, 0.0f, -1.0f, -3.5f, -7.0f, -11.0f }, "Rock is usually mastered to about -8 to -10 LUFS." },
    { "Lo-fi",      { 3.0f, 7.0f, 6.0f, 4.0f, 2.0f, 0.0f, -3.0f, -6.5f,-11.0f, -17.0f }, "Lo-fi is usually soft and warm, about -11 to -14 LUFS." },
}};

//------------------------------------------------------------------ Controls
struct KnobInfo
{
    const char* id;
    const char* name;
    float minValue, maxValue, defaultValue;
    const char* unit;
    const char* description;
};

inline constexpr KnobInfo kAmount { "amount", "MSG", 0, 100, 100, "%",
    "Turns every control up or down together. 0 is off, 100 is the full preset." };

inline constexpr const char* kGenreId = "genre";
inline constexpr const char* kGenreDesc = "The style of your song. Auto EQ shapes the tone to suit it.";

inline constexpr std::array<KnobInfo, 7> kKnobs {{
    { "autoeq",   "Auto EQ",  0, 100, 60, "", "Listens, then cuts or boosts to match the genre. Higher matches it more closely." },
    { "lowend",   "Low end",  0, 100, 50, "", "Removes rumble and keeps the bass in the middle so it hits harder." },
    { "glue",     "Glue",     0, 100, 35, "", "A gentle squeeze so every part sounds like one track." },
    { "hype",     "Hype",     0, 100, 25, "", "Lifts quiet details and tames loud parts. The bright hyperpop sound." },
    { "width",    "Width",    0, 100, 25, "", "Makes the song wider in stereo. The bass stays in the middle." },
    { "warmth",   "Warmth",   0, 100, 25, "", "Soft tape-style saturation. Adds warmth and rounds off sharp peaks." },
    { "loudness", "Loudness", 0, 100, 50, "", "How loud the master is. Watch the meter. Too much sounds squashed." },
}};
enum KnobIndex { kAutoEq, kLowEnd, kGlue, kHype, kWidth, kWarmth, kLoudness };

inline constexpr const char* kHoldId = "hold";
inline constexpr const char* kHoldDesc = "Freezes the Auto EQ once it sounds right for the whole song.";
inline constexpr const char* kCeilingId = "ceiling";
inline constexpr const char* kCeilingDesc = "The highest peak allowed. -1 dB is safest for streaming sites.";
inline constexpr std::array<const char*, 4> kCeilingNames { "-1.0 dB", "-0.5 dB", "-0.3 dB", "-0.1 dB" };
inline constexpr std::array<float, 4> kCeilingDb { -1.0f, -0.5f, -0.3f, -0.1f };
inline constexpr const char* kMonoId = "mono";
inline constexpr const char* kMonoDesc = "Hear the song in mono, like a phone speaker. Turn off before you export.";

inline constexpr KnobInfo kOutput { "output", "Output", -12, 0, 0, "dB",
    "Final volume after the limiter. Leave at 0 unless you need it quieter." };

//------------------------------------------------------------------ Presets
struct Preset
{
    const char* name;
    const char* description;
    int genre;
    // Auto EQ, Low end, Glue, Hype, Width, Warmth, Loudness
    std::array<float, 7> knobs;
};

inline constexpr std::array<Preset, 12> kPresets {{
    { "Universal",  "A safe, balanced master for any style.",                         0, { 60, 50, 35, 20, 25, 25, 50 } },
    { "Hyperpop",   "Bright, wide and loud with lifted details. The main MSG sound.",   1, { 70, 60, 45, 40, 45, 40, 70 } },
    { "Scenecore",  "Sparkly and wide, with a big glossy top end.",                     2, { 70, 55, 45, 45, 50, 35, 70 } },
    { "Ravecore",   "Hard and very loud, with a tight punchy kick and bass.",           3, { 70, 70, 50, 35, 40, 45, 80 } },
    { "Digicore",   "Loud and rough, with crunchy warmth.",                             4, { 60, 55, 40, 50, 40, 55, 75 } },
    { "Trap / Rap", "Heavy 808s, clear vocals, controlled top end.",                    5, { 65, 70, 40, 25, 25, 35, 65 } },
    { "Rage",       "Distorted, loud and aggressive.",                                  6, { 65, 70, 45, 35, 40, 55, 80 } },
    { "Pop",        "Clean, polished and radio ready.",                                 7, { 60, 50, 40, 25, 35, 25, 55 } },
    { "R&B",        "Smooth and warm, not too loud.",                                   8, { 60, 55, 35, 15, 30, 30, 45 } },
    { "EDM / House","Big low end and wide synths for clubs.",                           9, { 65, 65, 45, 30, 40, 35, 70 } },
    { "Rock",       "Punchy and full, with natural dynamics.",                         10, { 55, 50, 45, 20, 30, 45, 55 } },
    { "Lo-fi",      "Soft, warm and dusty.",                                           11, { 50, 45, 30, 10, 15, 60, 30 } },
}};
} // namespace msg::master
