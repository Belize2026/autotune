#pragma once
#include <array>

// Factory presets for MSG. Presets never change the Key, Scale or the autotune on/off switch,
// because those belong to your song.
//
// Artist presets are starting points inspired by the general sound of that artist's scene.
// They are not made with, or approved by, the artists.
namespace msg::vocal
{
struct Harmony { int interval; float level; }; // interval: index into kHarmonyNames

struct Preset
{
    const char* name;
    const char* description;
    float cronk, formant;
    std::array<Harmony, 4> harmonies;
    // Clean, Punch, De-ess, Buzz, Grit, Radio, Squash, Air
    std::array<float, 8> vocal;
    // Doubles, Echo, Space, Size
    std::array<float, 4> fx;
    int echoTime; // 0 = 1/4, 1 = 1/8, 2 = 1/8 dotted, 3 = 1/16, 4 = 1/4 dotted, 5 = 1/2
};

inline constexpr Harmony H0 { 0, 50 };

inline constexpr std::array<Preset, 12> kPresets {{
    { "Shine",
      "Clear and polished. The tune sits right on top of the beat. Good for most songs.",
      45, 0, {{ H0, H0, H0, H0 }},
      { 70, 60, 60, 30, 20,   0, 40, 65 }, { 35, 18, 30, 45 }, 0 },

    { "Crush",
      "Loud, bright and distorted. Heavy squash and grit for big hyperpop drops.",
      75, 0, {{ { 3, 20 }, H0, H0, H0 }},
      { 80, 85, 70, 60, 60,   0, 85, 80 }, { 50, 22, 18, 30 }, 1 },

    { "Dream",
      "Wide and floaty, with lots of doubles, echo and reverb. For slow or emotional parts.",
      30, 0, {{ { 3, 15 }, H0, H0, H0 }},
      { 70, 55, 60, 25, 15,   0, 45, 70 }, { 75, 40, 70, 80 }, 2 },

    { "Phone",
      "Small, lo-fi and crunchy, like a voice note. For intros and breakdowns.",
      60, 0, {{ H0, H0, H0, H0 }},
      { 60, 80, 30, 40, 75, 100, 60,  0 }, { 20, 28, 12, 20 }, 3 },

    { "Robot Max",
      "As robotic as it gets. Full Cronk and Buzz.",
      100, 0, {{ H0, H0, H0, H0 }},
      { 70, 70, 60,100, 30,   0, 70, 70 }, { 30, 15, 20, 35 }, 1 },

    { "Kets4eki style",
      "High, bright and euphoric. Formant up and an octave layer for party hyperpop. Inspired by their sound, not made or approved by the artist.",
      75, 2.5f, {{ { 3, 40 }, H0, H0, H0 }},
      { 75, 70, 70, 55, 35,   0, 75, 85 }, { 60, 22, 35, 55 }, 1 },

    { "d3r style",
      "Dirty digicore. Lots of grit, buzz and squash, short fast echo. Inspired by their sound, not made or approved by the artist.",
      85, 1.0f, {{ { 3, 15 }, H0, H0, H0 }},
      { 70, 80, 55, 70, 65,  10, 85, 70 }, { 45, 20, 22, 35 }, 3 },

    { "upvampin style",
      "Dark and hard. Harsh tune, crunch and a low octave underneath. Inspired by their sound, not made or approved by the artist.",
      90, -1.0f, {{ { 6, 20 }, H0, H0, H0 }},
      { 75, 85, 60, 65, 55,   0, 80, 55 }, { 40, 25, 25, 40 }, 1 },

    { "barleyhuman style",
      "Soft, emo and spacey. Wide doubles, dotted echo and a big room. Inspired by their sound, not made or approved by the artist.",
      55, 0.5f, {{ { 1, 15 }, H0, H0, H0 }},
      { 70, 60, 65, 40, 20,   0, 55, 75 }, { 70, 35, 65, 75 }, 2 },

    { "Travis Scott style (lead)",
      "Dark, spacey trap. Hard robotic tune, long quarter note echo and a big hall. Inspired by his sound, not made or approved by the artist.",
      85, -0.5f, {{ { 6, 12 }, H0, H0, H0 }},
      { 75, 70, 60, 45, 25,   0, 50, 50 }, { 40, 40, 50, 75 }, 0 },

    { "Travis Scott style (adlibs)",
      "Thin, far away adlibs with lots of echo and reverb. Use on your adlib track. Inspired by his sound, not made or approved by the artist.",
      95, 0, {{ H0, H0, H0, H0 }},
      { 70, 75, 55, 55, 40,  35, 60, 45 }, { 60, 55, 60, 80 }, 4 },

    { "Clean Rap",
      "Upfront and dry for rap verses. Smooth tune, no big effects.",
      25, 0, {{ H0, H0, H0, H0 }},
      { 70, 65, 60, 15, 10,   0, 35, 50 }, { 10,  0,  0, 30 }, 0 },
}};
} // namespace msg::vocal
