#pragma once
#include <juce_core/juce_core.h>

// Key Buddy writes down the key of your beat here, and the autotune in MSG can read it.
namespace msg::heardkey
{
inline bool keepPrivate = false;      // the tests do not touch the real file

struct Note { bool ok = false; int key = 0; bool minor = true; int minutesAgo = 0; };

inline juce::File& file()
{
    static juce::File f = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("AutismIdol").getChildFile ("heard key.txt");
    return f;
}

inline void write (int key, bool minor)
{
    if (keepPrivate) return;
    file().getParentDirectory().createDirectory();
    file().replaceWithText (juce::String (key) + (minor ? " minor" : " major"));
}

// Only counts for half a day, so an old song does not decide the key of a new one.
inline Note read()
{
    Note n;
    if (keepPrivate || ! file().existsAsFile()) return n;
    const auto age = juce::Time::getCurrentTime() - file().getLastModificationTime();
    const auto words = juce::StringArray::fromTokens (file().loadFileAsString(), true);
    if (age.inHours() > 12.0 || age.inMinutes() < -5.0 || words.size() < 2) return n;
    n.key = words[0].getIntValue();
    n.minor = words[1] == "minor";
    n.minutesAgo = std::max (0, (int) age.inMinutes());
    n.ok = n.key >= 0 && n.key < 12 && words[0].containsOnly ("0123456789");
    return n;
}
} // namespace msg::heardkey
