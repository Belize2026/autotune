#pragma once
#include <array>
#include <vector>
#include <juce_core/juce_core.h>
#include "msg/Bands.h"

// Master Enhancer: controls, genres, track types and presets.
namespace msg::master
{
//------------------------------------------------------------------ Genres
struct Genre
{
    const char* name;
    // Target tonal balance: level of each octave band compared with 1 kHz, in dB.
    // These are starting targets based on the usual sound of each genre, not measurements of real songs.
    Curve target;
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

//------------------------------------------------------------------ Track types
// What you put the Master Enhancer on. "Full mix" follows the genre; the stems have their own targets.
struct TrackType
{
    const char* name;
    Curve target;        // ignored for Full mix
    const char* tip;
};

inline constexpr std::array<TrackType, 6> kTrackTypes {{
    { "Full mix",       {}, "Put it last on your master track." },
    { "Vocals",         { -24.0f, -13.0f, -4.0f, 0.0f, 0.0f, 0.0f, -1.0f, -3.0f, -6.0f, -11.0f }, "Put it on your vocal bus, after MSG." },
    { "Drums",          {   4.0f,   5.0f,  2.0f, 0.0f,-1.0f, 0.0f,  0.0f, -1.0f, -3.0f,  -7.0f }, "Put it on your drum bus." },
    { "808 / Bass",     {   8.0f,  10.0f,  4.0f,-2.0f,-6.0f, 0.0f, -4.0f, -9.0f,-16.0f, -24.0f }, "Put it on your 808 or bass track." },
    { "Music / Synths", {  -4.0f,   0.0f,  2.0f, 1.0f, 0.0f, 0.0f, -1.0f, -3.0f, -6.0f, -10.0f }, "Put it on your beat or synth bus. Make room listens to your linked vocals, or to a sidechain." },
    { "Adlibs",         { -28.0f, -18.0f, -8.0f,-2.0f, 0.0f, 0.0f,  0.0f, -2.0f, -5.0f,  -9.0f }, "Put it on your adlib bus." },
}};
inline constexpr const char* kTrackId = "track";
inline constexpr const char* kTrackDesc = "What this is on. Full mix follows the genre. The stems have their own sound to aim for.";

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

// Finish tab
inline constexpr std::array<KnobInfo, 7> kKnobs {{
    { "autoeq",   "Auto EQ",  0, 100, 60, "", "Listens, then cuts or boosts to match the target. Higher matches it more closely." },
    { "lowend",   "Low end",  0, 100, 50, "", "Removes rumble and keeps the bass in the middle so it hits harder." },
    { "glue",     "Glue",     0, 100, 35, "", "A gentle squeeze so every part sounds like one track." },
    { "hype",     "Hype",     0, 100, 25, "", "Lifts quiet details and tames loud parts. The bright hyperpop sound." },
    { "width",    "Width",    0, 100, 25, "", "Makes it wider in stereo. The bass stays in the middle." },
    { "warmth",   "Warmth",   0, 100, 25, "", "Soft tape-style saturation. Adds warmth and rounds off sharp peaks." },
    { "loudness", "Loudness", 0, 100, 50, "", "How loud it is. Watch the meter. Too much sounds squashed." },
}};
enum KnobIndex { kAutoEq, kLowEnd, kGlue, kHype, kWidth, kWarmth, kLoudness };

// Stem tools tab
inline constexpr std::array<KnobInfo, 7> kStemKnobs {{
    { "punch",     "Punch",       -100, 100, 0, "", "Makes hits snappier (right) or softer (left). Great on drums and 808s." },
    { "phonebass", "Phone bass",     0, 100, 0, "", "Adds harmonics so the bass and 808 can be heard on phones and laptops." },
    { "clarity",   "Clarity",        0, 100, 0, "", "Turns down muddy low mids only when they build up." },
    { "vocallift", "Vocal lift",  -100, 100, 0, "", "Turns up the middle of the mix where the main vocal lives. On a full mix this lifts the vocal." },
    { "basslevel", "Bass level",  -100, 100, 0, "", "Turns the low end up or down." },
    { "air",       "Air",         -100, 100, 0, "", "Turns the very top up or down for more or less shine." },
    { "room",      "Make room",      0, 100, 0, "", "Ducks this track so the vocal or kick cuts through. It listens to the sidechain, or to the linked vocals (or drums, on an 808)." },
}};
enum StemIndex { kPunch, kPhoneBass, kClarity, kVocalLift, kBassLevel, kAir, kRoom };

inline constexpr const char* kRoomBandId = "roomband";
inline constexpr const char* kRoomBandDesc = "Where to make room. Vocal range ducks the middle, Low end ducks the bass, Whole track ducks everything.";
inline constexpr std::array<const char*, 3> kRoomBandNames { "Vocal range", "Low end", "Whole track" };

inline constexpr const char* kHoldId = "hold";
inline constexpr const char* kHoldDesc = "Freezes the Auto EQ once it sounds right for the whole song.";
inline constexpr const char* kCeilingId = "ceiling";
inline constexpr const char* kCeilingDesc = "The highest peak allowed. -1 dB is safest for streaming sites.";
inline constexpr std::array<const char*, 4> kCeilingNames { "-1.0 dB", "-0.5 dB", "-0.3 dB", "-0.1 dB" };
inline constexpr std::array<float, 4> kCeilingDb { -1.0f, -0.5f, -0.3f, -0.1f };
inline constexpr const char* kMonoId = "mono";
inline constexpr const char* kMonoDesc = "Hear it in mono, like a phone speaker. Turn off before you export.";

inline constexpr KnobInfo kOutput { "output", "Output", -12, 0, 0, "dB",
    "Final volume after the limiter. Leave at 0 unless you need it quieter." };

// Link tab
inline constexpr const char* kLinkId = "link";
inline constexpr const char* kLinkDesc = "Every Master Enhancer in the same group works as a team. Use another group for a second song open at the same time.";
inline constexpr std::array<const char*, 5> kLinkNames { "Off", "Group 1", "Group 2", "Group 3", "Group 4" };
inline constexpr const char* kFollowId = "follow";
inline constexpr const char* kFollowDesc = "Copies the genre from the Master Enhancer on your master track, so every stem aims for the same sound.";
inline constexpr KnobInfo kTrim { "trim", "Input level", -12, 12, 0, "dB",
    "Turns the sound up or down before anything else. Balance my stems sets this for you." };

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
    // Auto EQ, Low end, Glue, Hype, Width, Warmth, Loudness
    inline std::vector<Setting> finish (int genre, int track, std::array<float, 7> k, std::initializer_list<Setting> extra = {})
    {
        std::vector<Setting> s { { "genre", (float) genre }, { "track", (float) track } };
        for (size_t i = 0; i < kKnobs.size(); ++i) s.push_back ({ kKnobs[i].id, k[i] });
        for (auto& e : extra) s.push_back (e);
        return s;
    }
}

inline const std::vector<Preset> kPresets {
    // The first 12 presets are the genres, in the same order as kGenres. The quick setup relies on this.
    { "Universal",   "A safe, balanced master for any style.",                          detail::finish (0, 0, { 60, 50, 35, 20, 25, 25, 50 }) },
    { "Hyperpop",    "Bright, wide and loud with lifted details. The main MSG sound.",    detail::finish (1, 0, { 70, 60, 45, 40, 45, 40, 70 }, { { "punch", 15 } }) },
    { "Scenecore",   "Sparkly and wide, with a big glossy top end.",                      detail::finish (2, 0, { 70, 55, 45, 45, 50, 35, 70 }, { { "air", 25 } }) },
    { "Ravecore",    "Hard and very loud, with a tight punchy kick and bass.",            detail::finish (3, 0, { 70, 70, 50, 35, 40, 45, 80 }, { { "punch", 25 }, { "phonebass", 20 } }) },
    { "Digicore",    "Loud and rough, with crunchy warmth.",                              detail::finish (4, 0, { 60, 55, 40, 50, 40, 55, 75 }) },
    { "Trap / Rap",  "Heavy 808s, clear vocals, controlled top end.",                     detail::finish (5, 0, { 65, 70, 40, 25, 25, 35, 65 }, { { "phonebass", 25 }, { "vocallift", 15 } }) },
    { "Rage",        "Distorted, loud and aggressive.",                                   detail::finish (6, 0, { 65, 70, 45, 35, 40, 55, 80 }, { { "punch", 20 }, { "phonebass", 20 } }) },
    { "Pop",         "Clean, polished and radio ready.",                                  detail::finish (7, 0, { 60, 50, 40, 25, 35, 25, 55 }, { { "vocallift", 10 } }) },
    { "R&B",         "Smooth and warm, not too loud.",                                    detail::finish (8, 0, { 60, 55, 35, 15, 30, 30, 45 }) },
    { "EDM / House", "Big low end and wide synths for clubs.",                            detail::finish (9, 0, { 65, 65, 45, 30, 40, 35, 70 }, { { "punch", 15 } }) },
    { "Rock",        "Punchy and full, with natural dynamics.",                           detail::finish (10, 0, { 55, 50, 45, 20, 30, 45, 55 }) },
    { "Lo-fi",       "Soft, warm and dusty.",                                             detail::finish (11, 0, { 50, 45, 30, 10, 15, 60, 30 }) },

    // Stems: gentle loudness, so they are not squashed before the master.
    { "Stem: Vocals",       "For your vocal bus, after MSG. Clear, upfront and smooth. Not made loud, so the master stays in charge.",
      detail::finish (1, 1, { 60, 0, 30, 25, 20, 15, 0 }, { { "clarity", 30 }, { "air", 15 } }) },
    { "Stem: Drums",        "For your drum bus. Snappy hits and tight low end.",
      detail::finish (1, 2, { 50, 40, 30, 15, 15, 20, 0 }, { { "punch", 40 } }) },
    { "Stem: 808 / Bass",   "For your 808 or bass. Heard on phones, mono and controlled.",
      detail::finish (5, 3, { 50, 90, 30, 0, 0, 30, 0 }, { { "phonebass", 45 }, { "punch", 15 } }) },
    { "Stem: Music",        "For your beat or synths. Makes room when your linked vocals play, or set your vocal as the sidechain.",
      detail::finish (1, 4, { 55, 50, 30, 20, 40, 20, 0 }, { { "clarity", 25 }, { "room", 50 }, { "roomband", 0 } }) },
    { "Stem: Adlibs",       "For your adlib bus. Thin, bright and out of the way of the main vocal.",
      detail::finish (1, 5, { 60, 0, 30, 30, 50, 10, 0 }, { { "clarity", 35 }, { "air", 20 }, { "basslevel", -30 } }) },
    { "Stem: 808 under kick", "For your 808. Ducks the low end when the kick hits. It listens to your linked drums, or set your kick as the sidechain.",
      detail::finish (5, 3, { 40, 90, 20, 0, 0, 25, 0 }, { { "phonebass", 35 }, { "room", 70 }, { "roomband", 1 } }) },
};

//------------------------------------------------------------------ Quick setup
// "What genre is your song?" then "What am I on?". The magic starts from the matching preset
// and then flavours it for the genre.
inline int magicBasePreset (int genre, int track)
{
    if (track <= 0) return genre;                // the genre presets come first
    return 11 + track;                           // Stem: Vocals, Drums, 808 / Bass, Music, Adlibs
}

inline float defaultOf (const char* id)
{
    const juce::String key (id);
    for (auto& k : kKnobs) if (key == k.id) return k.defaultValue;
    for (auto& k : kStemKnobs) if (key == k.id) return k.defaultValue;
    return 0.0f;
}

inline float presetValue (const Preset& p, const char* id)
{
    float v = defaultOf (id);
    const juce::String key (id);
    for (auto& st : p.settings) if (key == st.id) v = st.value;
    return v;
}

inline std::vector<Setting> magic (int genre, int track)
{
    genre = juce::jlimit (0, (int) kGenres.size() - 1, genre);
    track = juce::jlimit (0, (int) kTrackTypes.size() - 1, track);
    const auto& base = kPresets[(size_t) magicBasePreset (genre, track)];
    std::vector<Setting> out { { "genre", (float) genre }, { "track", (float) track } };
    auto add = [&] (const char* id, float delta, float lo = 0.0f, float hi = 100.0f)
    {
        out.push_back ({ id, juce::jlimit (lo, hi, presetValue (base, id) + delta) });
    };

    const bool bright = genre == 1 || genre == 2 || genre == 4;     // Hyperpop, Scenecore, Digicore
    const bool hard   = genre == 3 || genre == 6 || genre == 9;     // Ravecore, Rage, EDM / House
    const bool trap   = genre == 5;
    const bool lofi   = genre == 11;
    const bool smooth = genre == 8;                                  // R&B
    const bool rock   = genre == 10;

    if (track == 0) return out; // the genre preset already is the magic for a full mix

    switch (track)
    {
        case 1: // Vocals
            if (bright) { add ("air", 15, -100, 100); add ("hype", 10); }
            if (hard)   { add ("hype", 15); add ("glue", 10); }
            if (trap)   { add ("clarity", 10); }
            if (lofi)   { add ("air", -30, -100, 100); add ("warmth", 25); }
            if (smooth) { add ("warmth", 10); add ("air", -5, -100, 100); }
            break;
        case 2: // Drums
            if (bright) { add ("air", 10, -100, 100); add ("hype", 10); }
            if (hard)   { add ("punch", 25, -100, 100); add ("warmth", 15); }
            if (trap)   { add ("punch", 15, -100, 100); }
            if (rock)   { add ("punch", 10, -100, 100); }
            if (lofi)   { add ("punch", -40, -100, 100); add ("warmth", 30); add ("air", -30, -100, 100); }
            if (smooth) { add ("punch", -10, -100, 100); }
            break;
        case 3: // 808 / Bass: also makes room for the kick when the drums are linked
            out.push_back ({ "room", 60 });
            out.push_back ({ "roomband", 1 });
            if (hard || trap) add ("phonebass", 15);
            if (bright)       add ("phonebass", 10);
            if (lofi)         { add ("phonebass", -25); add ("warmth", 20); }
            if (smooth)       add ("phonebass", -10);
            break;
        case 4: // Music / Synths: makes room for the vocal
            if (bright) { add ("width", 15); add ("air", 10, -100, 100); }
            if (hard)   { add ("width", 10); add ("hype", 10); }
            if (lofi)   { add ("air", -30, -100, 100); add ("warmth", 25); add ("width", -15); }
            if (smooth) { add ("warmth", 10); }
            break;
        case 5: // Adlibs
            if (bright) { add ("air", 15, -100, 100); add ("width", 10); }
            if (hard)   { add ("hype", 10); }
            if (lofi)   { add ("air", -30, -100, 100); add ("warmth", 20); }
            break;
        default: break;
    }
    return out;
}

// What the magic did, in one sentence, for the left panel.
inline juce::String magicSummary (int genre, int track)
{
    genre = juce::jlimit (0, (int) kGenres.size() - 1, genre);
    track = juce::jlimit (0, (int) kTrackTypes.size() - 1, track);
    const juce::String g (kGenres[(size_t) genre].name);
    switch (track)
    {
        case 0:  return "Set up as the " + g + " master. Put this last on your master track.";
        case 1:  return "Set up for " + g + " vocals: clear, upfront and smooth.";
        case 2:  return "Set up for " + g + " drums: snappy hits and a tight low end.";
        case 3:  return "Set up for a " + g + " 808: heard on phones, and it ducks under linked drums.";
        case 4:  return "Set up for " + g + " music: it makes room when the linked vocals play.";
        default: return "Set up for " + g + " adlibs: thin, bright and out of the way.";
    }
}
} // namespace msg::master
