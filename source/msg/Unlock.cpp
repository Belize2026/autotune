#include "msg/Unlock.h"
#include <juce_cryptography/juce_cryptography.h>
#include <mutex>

#ifndef MSG_SHOP_SECRET
 #define MSG_SHOP_SECRET ""
#endif
#ifndef MSG_SHOP_PAGE
 #define MSG_SHOP_PAGE ""
#endif

namespace msg::unlock
{
namespace
{
// Keeps the secret from showing up as plain words inside the plugin file. It slows a snoop down, no more than that.
template <size_t N>
struct Hidden
{
    unsigned char d[N] {};
    constexpr explicit Hidden (const char (&s)[N]) { for (size_t i = 0; i < N; ++i) d[i] = (unsigned char) ((unsigned char) s[i] ^ (unsigned char) (0x5a + i * 29)); }
    juce::String show() const
    {
        juce::String out;
        for (size_t i = 0; i + 1 < N; ++i) { const volatile unsigned char c = d[i]; out << juce::String::charToString ((juce::juce_wchar) (unsigned char) (c ^ (unsigned char) (0x5a + i * 29))); }
        return out;
    }
};
constexpr Hidden<sizeof (MSG_SHOP_SECRET)> hiddenSecret (MSG_SHOP_SECRET);

std::atomic<bool> open { false };
std::mutex talking;                         // one conversation with the shop at a time

struct Saved { juce::String key, stamp; juce::int64 checked = 0; };

juce::String stampFor (const juce::String& key, juce::int64 checked)
{
    const auto all = key + "|" + juce::String (checked) + "|" + shop().computer + "|" + shop().secret;
    return juce::SHA256 (all.toRawUTF8(), all.getNumBytesAsUTF8()).toHexString();
}

Saved load()
{
    Saved s;
    const auto lines = juce::StringArray::fromLines (shop().file.loadFileAsString());
    if (lines.size() >= 3) { s.key = lines[0].trim(); s.checked = lines[1].getLargeIntValue(); s.stamp = lines[2].trim(); }
    return s;
}
bool good (const Saved& s) { return s.key.isNotEmpty() && s.stamp == stampFor (s.key, s.checked); }

bool save (const juce::String& key)
{
    const auto now = juce::Time::currentTimeMillis();
    shop().file.getParentDirectory().createDirectory();
    return shop().file.replaceWithText (key + "\n" + juce::String (now) + "\n" + stampFor (key, now) + "\n") && good (load());
}

struct Reply { bool reached = false, known = false, enabled = false; int uses = 0; };

Reply ask (const juce::String& what, const juce::String& key)
{
    const bool reading = what == "verify";
    juce::URL url (shop().server + what);
    if (reading) url = url.withParameter ("license_key", key);
    else         url = url.withPOSTData ("license_key=" + juce::URL::addEscapeChars (key, true));
    juce::String headers = "product-secret-key: " + shop().secret + "\r\nAccept: application/json";
    if (! reading) headers << "\r\nContent-Type: application/x-www-form-urlencoded";

    int status = 0;
    const auto options = juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress)
                             .withExtraHeaders (headers).withConnectionTimeoutMs (12000)
                             .withStatusCode (&status).withHttpRequestCmd (reading ? "GET" : "PUT");
    Reply r;
    auto stream = url.createInputStream (options);
    if (stream == nullptr) return r;
    juce::MemoryBlock text;
    stream->readIntoMemoryBlock (text, 65536);
    // The shop being broken is not the same as the key being wrong.
    if (status == 0 || status == 429 || status >= 500) return r;
    const auto data = juce::JSON::parse (text.toString()).getProperty ("data", {});
    if (status >= 200 && status < 300 && data.isObject() && data["license_key"].toString().isNotEmpty())
    {
        r.reached = r.known = true;
        r.enabled = (bool) data["enabled"];
        r.uses = (int) data["uses"];
    }
    else if (status == 400 || status == 404 || status == 422 || (status >= 200 && status < 300)) r.reached = true;
    return r;
}

const char* const kNoInternet = "I can not reach the shop. Check your internet and try again.";
const char* const kOff = "This key was switched off. Please write to the shop you got it from.";

juce::String thisComputer()
{
   #if JUCE_LINUX
    const auto id = juce::File ("/etc/machine-id").loadFileAsString().trim();
    if (id.isNotEmpty()) return id;
   #endif
    return juce::SystemStats::getUniqueDeviceID();
}
} // namespace

Shop& shop()
{
    static Shop s = []
    {
        Shop x;
        x.secret = hiddenSecret.show();
        x.page = MSG_SHOP_PAGE;
        x.file = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("AutismIdol").getChildFile ("key.txt");
        if (x.secret.isNotEmpty()) x.computer = thisComputer();
        return x;
    }();
    return s;
}

bool needsKey() { return shop().secret.isNotEmpty(); }
bool unlocked() { return open.load (std::memory_order_relaxed); }
void look() { open.store (! needsKey() || good (load()), std::memory_order_relaxed); }
juce::String savedKey() { return load().key; }

bool checkIsDue()
{
    if (! needsKey() || ! unlocked()) return false;
    const auto age = juce::Time::currentTimeMillis() - load().checked;
    // A date in the future means the clock was changed, so ask again.
    return age > (juce::int64) kCheckDays * 24 * 3600 * 1000 || age < -(juce::int64) 24 * 3600 * 1000;
}

Answer enter (const juce::String& typed)
{
    const std::lock_guard<std::mutex> one (talking);
    const auto key = typed.removeCharacters (" \t\r\n").trim();
    if (key.isEmpty()) return { false, "Paste your key first." };
    if (key.length() > 100) return { false, "That is too long for a key. Please copy it again." };
    const auto have = load();
    if (have.key == key && good (have)) { look(); return { true, "This computer already has this key." }; }

    const auto r = ask ("verify", key);
    if (! r.reached) return { false, kNoInternet };
    if (! r.known) return { false, "I do not know that key. Please copy it again from your email." };
    if (! r.enabled) return { false, kOff };
    if (r.uses >= kComputers) return { false, "This key is already on " + juce::String (kComputers) + " computers. Open MSG on one of them, click the logo and press Free up this computer." };

    // Save first, so a full disk never costs somebody one of their computers.
    if (! save (key)) return { false, "I can not save the key on this computer. Is the disk full?" };
    const auto counted = ask ("usage", key);
    if (! counted.known) { shop().file.deleteFile(); look(); return { false, kNoInternet }; }
    look();
    return { true, "Thank you. Every MSG plugin on this computer is unlocked." };
}

Answer leave()
{
    const std::lock_guard<std::mutex> one (talking);
    const auto have = load();
    if (! good (have)) return { false, "There is no key on this computer." };
    const auto r = ask ("decrease", have.key);
    if (! r.reached) return { false, kNoInternet };
    shop().file.deleteFile();
    look();
    return { true, "Done. You can use your key on another computer now." };
}

void checkAgain()
{
    const std::lock_guard<std::mutex> one (talking);
    if (! checkIsDue()) return;
    const auto have = load();
    const auto r = ask ("verify", have.key);
    if (! r.known) return;                  // no internet, or a shop that is not well: never the user's fault
    if (r.enabled) save (have.key);
    else shop().file.deleteFile();
    look();
}

//==============================================================================
Lock::Lock() : active (needsKey())
{
    if (! active) return;
    look();
    startTimer (4000);
}

// Another MSG plugin may have been given the key, so all of them keep an eye on the file.
void Lock::timerCallback() { look(); }

void Lock::process (juce::AudioBuffer<float>& buffer, juce::AudioProcessor& proc)
{
    const int n = buffer.getNumSamples(), channels = std::min (buffer.getNumChannels(), proc.getTotalNumOutputChannels());
    const double rate = proc.getSampleRate();
    if (n == 0 || rate <= 0.0) return;

    // Follow the song, so every plugin goes quiet at the same moment.
    if (auto* head = proc.getPlayHead())
        if (auto pos = head->getPosition())
            if (pos->getIsPlaying())
            {
                if (auto k = pos->getTimeInSamples()) clock = (double) *k / rate;
                else if (auto s = pos->getTimeInSeconds()) clock = *s;
            }
    const bool free = unlocked();
    const float step = (float) (1.0 / (0.15 * rate));
    double t = std::fmod (clock, kEvery); if (t < 0.0) t += kEvery;
    for (int i = 0; i < n; ++i)
    {
        const float want = ! free && t >= kQuietFrom && t < kQuietTo ? 0.0f : 1.0f;
        gain = want > gain ? std::min (want, gain + step) : std::max (want, gain - step);
        if (gain < 1.0f) for (int c = 0; c < channels; ++c) buffer.setSample (c, i, buffer.getSample (c, i) * gain * gain * (3.0f - 2.0f * gain));
        if ((t += 1.0 / rate) >= kEvery) t -= kEvery;
    }
    clock += n / rate;
}
} // namespace msg::unlock
