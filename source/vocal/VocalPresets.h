#pragma once
#include <array>
#include <vector>
#include <initializer_list>

// Factory presets for MSG. Presets never change the Key, Scale or the autotune on/off switch,
// because those belong to your song. Anything a preset does not list goes back to its default.
//
// Artist presets are starting points inspired by the general sound of that artist's scene.
// They are not made with, or approved by, the artists.
namespace msg::vocal
{
struct Setting { const char* id; float value; };

struct Preset
{
    const char* name;
    const char* description;
    std::vector<Setting> settings;
};

namespace detail
{
    // The main sound of a preset: Cronk, Formant, the vocal chain and the effects.
    inline std::vector<Setting> core (float cronk, float formant,
                                      // Clean, Punch, De-ess, Buzz, Grit, Radio, Squash, Air
                                      std::array<float, 8> v,
                                      // Doubles, Echo, Space, Size
                                      std::array<float, 4> fx,
                                      int echoTime, float echoRepeats,
                                      std::initializer_list<Setting> extra = {})
    {
        std::vector<Setting> s {
            { "cronk", cronk }, { "formant", formant },
            { "clean", v[0] }, { "punch", v[1] }, { "deess", v[2] }, { "buzz", v[3] },
            { "grit", v[4] }, { "radio", v[5] }, { "squash", v[6] }, { "air", v[7] },
            { "presence", v[7] * 0.45f },
            { "doubles", fx[0] }, { "echo", fx[1] }, { "space", fx[2] }, { "size", fx[3] },
            { "echotime", (float) echoTime }, { "echorep", echoRepeats },
        };
        for (auto& e : extra) s.push_back (e);
        return s;
    }
}

#define MSG_INSPIRED_THEIR " Inspired by their sound, not made or approved by the artist."
#define MSG_INSPIRED_HIS " Inspired by his sound, not made or approved by the artist."

inline const std::vector<Preset> kPresets {
    { "Shine",
      "Clear and polished. The tune sits right on top of the beat. Good for most songs.",
      detail::core (45, 0, { 70, 60, 60, 30, 20, 0, 40, 65 }, { 35, 18, 30, 45 }, 0, 20) },

    { "Natural Tune",
      "Smooth, gentle correction that slides into notes. For singing that should not sound robotic.",
      detail::core (15, 0, { 65, 55, 55, 0, 0, 0, 25, 50 }, { 10, 8, 22, 40 }, 0, 18,
                    { { "speed", 70 }, { "presence", 30 }, { "body", 15 } }) },

    { "Crush",
      "Loud, bright and distorted. Heavy squash and grit for big hyperpop drops.",
      detail::core (75, 0, { 80, 85, 70, 60, 60, 0, 85, 80 }, { 50, 22, 18, 30 }, 1, 22,
                    { { "harm1", 3 }, { "mix1", 20 }, { "melody", 50 } }) },

    { "Dream",
      "Wide and floaty, with lots of doubles, echo and reverb. For slow or emotional parts.",
      detail::core (30, 0, { 70, 55, 60, 25, 15, 0, 45, 70 }, { 75, 40, 70, 80 }, 2, 29,
                    { { "harm1", 1 }, { "mix1", 15 }, { "chorus", 25 }, { "width", 30 }, { "duck", 40 } }) },

    { "Phone",
      "Small, lo-fi and crunchy, like a voice note. For intros and breakdowns.",
      detail::core (60, 0, { 60, 80, 30, 40, 75, 100, 60, 0 }, { 20, 28, 12, 20 }, 3, 25) },

    { "Robot Max",
      "As robotic as it gets. Full Cronk and Buzz.",
      detail::core (100, 0, { 70, 70, 60, 100, 30, 0, 70, 70 }, { 30, 15, 20, 35 }, 1, 19,
                    { { "melody", 80 } }) },

    { "Pitched Up",
      "Your voice pitched up for that sped-up hyperpop sound. Notes still snap to your key so it stays in tune.",
      detail::core (70, 3, { 75, 70, 65, 45, 25, 0, 60, 80 }, { 45, 18, 30, 45 }, 1, 20,
                    { { "transpose", 5 }, { "melody", 60 } }) },

    { "Scenecore Sparkle",
      "Glossy, wide and sparkly with an octave layer, chorus and a bright shine.",
      detail::core (70, 1.5f, { 75, 70, 70, 45, 25, 0, 70, 90 }, { 55, 20, 35, 55 }, 1, 22,
                    { { "melody", 60 }, { "harm1", 3 }, { "mix1", 20 }, { "presence", 50 }, { "chorus", 25 }, { "phaser", 15 },
                      { "width", 40 }, { "fxtone", 30 } }) },

    { "Glitch Pop",
      "Bright hyperpop that stutters by itself in time with the beat. Draw the Glitch switch for exact moments.",
      detail::core (70, 0.5f, { 75, 70, 65, 50, 30, 0, 70, 80 }, { 45, 18, 25, 45 }, 1, 20,
                    { { "melody", 50 }, { "gauto", 25 }, { "gtype", 0 }, { "grate", 3 }, { "glen", 0 }, { "crush", 10 } }) },

    { "Ravecore Chop",
      "Hard, fast and chopped up. Gated in sixteenths with scrambled glitches and crunch.",
      detail::core (85, 0, { 75, 85, 60, 60, 60, 0, 85, 70 }, { 35, 15, 20, 35 }, 3, 20,
                    { { "chop", 60 }, { "choprate", 2 }, { "gauto", 15 }, { "gtype", 3 }, { "grate", 2 }, { "crush", 20 } }) },

    { "Rage",
      "Distorted and aggressive with a low octave underneath. Made for rage beats.",
      detail::core (90, -0.5f, { 75, 85, 60, 55, 65, 0, 85, 60 }, { 35, 22, 20, 35 }, 3, 22,
                    { { "harm1", 6 }, { "mix1", 30 } }) },

    { "Tape Dream",
      "Warm and wobbly like an old tape, with chorus, dark echoes and a big room.",
      detail::core (35, 0, { 70, 55, 60, 20, 25, 0, 45, 45 }, { 50, 30, 60, 75 }, 2, 28,
                    { { "tape", 45 }, { "chorus", 40 }, { "body", 30 }, { "fxtone", -40 }, { "duck", 40 } }) },

    { "Vocoder Bot",
      "Your voice becomes a singing synth playing power chords in your key. Hard robot hyperpop.",
      detail::core (85, 0, { 75, 70, 65, 35, 25, 0, 70, 70 }, { 30, 18, 25, 45 }, 1, 20,
                    { { "vocoder", 75 }, { "vchord", 1 }, { "width", 30 } }) },

    { "Shimmer Angel",
      "Soft and floating with a glowing octave up reverb, gentle vibrato and slow flanger.",
      detail::core (45, 1.0f, { 70, 55, 65, 15, 10, 0, 50, 85 }, { 50, 20, 60, 85 }, 2, 28,
                    { { "shimmer", 70 }, { "vibrato", 25 }, { "flanger", 25 }, { "duck", 45 }, { "fxtone", 25 } }) },

    { "Megaphone Rage",
      "Shouted, thin and distorted, pumping in eighth notes. Loud ravecore and rage energy.",
      detail::core (90, 0, { 75, 85, 60, 50, 55, 0, 85, 55 }, { 25, 15, 15, 30 }, 3, 18,
                    { { "megaphone", 70 }, { "tremolo", 35 }, { "mrate", 3 }, { "harm1", 6 }, { "mix1", 20 } }) },

    { "Sub Monster",
      "Deep and huge. A low sub voice and a ring mod edge under a dark, hard tune.",
      detail::core (85, -2.0f, { 75, 80, 60, 40, 40, 0, 75, 45 }, { 30, 18, 20, 40 }, 0, 20,
                    { { "subvoice", 70 }, { "ringmod", 20 }, { "fxtone", -30 } }) },

    { "Whisper Wah",
      "Breathy and moving. A whisper layer and a filter that opens and closes every half note.",
      detail::core (60, 0.5f, { 70, 60, 70, 20, 15, 0, 60, 75 }, { 40, 25, 35, 55 }, 2, 24,
                    { { "whisper", 45 }, { "sweep", 60 }, { "mrate", 1 }, { "chorus", 20 } }) },

    { "Kets4eki style",
      "High, bright and euphoric. Formant up and an octave layer for party hyperpop." MSG_INSPIRED_THEIR,
      detail::core (75, 2.5f, { 75, 70, 70, 55, 35, 0, 75, 85 }, { 60, 22, 35, 55 }, 1, 22,
                    { { "harm1", 3 }, { "mix1", 40 }, { "melody", 60 } }) },

    { "d3r style",
      "Dirty digicore. Lots of grit, buzz and squash, short fast echo." MSG_INSPIRED_THEIR,
      detail::core (85, 1.0f, { 70, 80, 55, 70, 65, 10, 85, 70 }, { 45, 20, 22, 35 }, 3, 21,
                    { { "harm1", 3 }, { "mix1", 15 } }) },

    { "upvampin style",
      "Dark and hard. Harsh tune, crunch and a low octave underneath." MSG_INSPIRED_THEIR,
      detail::core (90, -1.0f, { 75, 85, 60, 65, 55, 0, 80, 55 }, { 40, 25, 25, 40 }, 1, 23,
                    { { "harm1", 6 }, { "mix1", 20 } }) },

    { "barely human style",
      "Soft, emo and spacey. Wide doubles, dotted echo and a big room." MSG_INSPIRED_THEIR,
      detail::core (55, 0.5f, { 70, 60, 65, 40, 20, 0, 55, 75 }, { 70, 35, 65, 75 }, 2, 27,
                    { { "harm1", 1 }, { "mix1", 15 }, { "width", 25 } }) },

    { "Travis Scott style (lead)",
      "Dark, spacey trap. Hard robotic tune, long quarter note echo and a big hall." MSG_INSPIRED_HIS,
      detail::core (85, -0.5f, { 75, 70, 60, 45, 25, 0, 50, 50 }, { 40, 40, 50, 75 }, 0, 29,
                    { { "harm1", 6 }, { "mix1", 12 }, { "fxtone", -20 } }) },

    { "Travis Scott style (adlibs)",
      "Thin, far away adlibs with lots of echo and reverb. Use on your adlib track." MSG_INSPIRED_HIS,
      detail::core (95, 0, { 70, 75, 55, 55, 40, 35, 60, 45 }, { 60, 55, 60, 80 }, 4, 35,
                    { { "duck", 20 } }) },

    { "Clean Rap",
      "Upfront and dry for rap verses. Smooth tune, no big effects.",
      detail::core (25, 0, { 70, 65, 60, 15, 10, 0, 35, 50 }, { 10, 0, 0, 30 }, 0, 13,
                    { { "duck", 0 } }) },

    // New presets go at the end, so saved songs keep the right one.
    { "Live Wire",
      "Live and electric. Instant jumps, sharp buzz, close to the mic and nearly dry.",
      detail::core (80, 0, { 75, 80, 60, 70, 30, 0, 70, 85 }, { 30, 10, 10, 25 }, 3, 18,
                    { { "melody", 70 }, { "harm1", 3 }, { "mix1", 12 }, { "width", 25 } }) },
};

#undef MSG_INSPIRED_THEIR
#undef MSG_INSPIRED_HIS
} // namespace msg::vocal
