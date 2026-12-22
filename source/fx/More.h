#pragma once
#include "fx/Parts.h"
#include "msg/Theme.h"

// Building blocks for the third set of plugins.
namespace msg::fx
{
//==============================================================================
// Hands something big from the screen to the sound thread. The sound thread never waits and never frees memory.
template <typename T> class Handoff
{
public:
    using Ptr = std::shared_ptr<const T>;
    // Screen side.
    void put (Ptr p) { if (p != nullptr) kept.push_back (p); { const juce::SpinLock::ScopedLockType g (lock); next = std::move (p); } tidyUp(); }
    Ptr get() const { const juce::SpinLock::ScopedLockType g (lock); return next; }
    void tidyUp() { const auto now = get(); kept.erase (std::remove_if (kept.begin(), kept.end(), [&] (auto& s) { return s != now && s.use_count() == 1; }), kept.end()); }
    // Sound side. Call it once per chunk, then use the pointer until the next call.
    const T* use() { const juce::SpinLock::ScopedTryLockType g (lock); if (g.isLocked() && live != next) live = next; return live.get(); }
    Ptr shared() const { return live; }
private:
    mutable juce::SpinLock lock; Ptr next, live; std::vector<Ptr> kept;
};

//==============================================================================
struct Sound
{
    juce::AudioBuffer<float> audio; juce::String name, id; float note = 60.0f; bool tuned = false;
    int length() const { return audio.getNumSamples(); }
    float read (int c, double at) const
    {
        const int n = audio.getNumSamples(), k = (int) std::floor (at); if (k < 1 || k + 2 >= n) return 0.0f;
        const float* z = audio.getReadPointer (c) + k; const float f = (float) (at - k), c1 = 0.5f * (z[1] - z[-1]), c2 = z[-1] - 2.5f * z[0] + 2.0f * z[1] - 0.5f * z[2], c3 = 0.5f * (z[2] - z[-1]) + 1.5f * (z[0] - z[1]);
        return ((c3 * f + c2) * f + c1) * f + z[0];
    }
};
using SoundPtr = std::shared_ptr<const Sound>;

// The note a sound sits on. False when it has no clear note, like a drum.
inline bool findNote (const juce::AudioBuffer<float>& b, double rate, float& note)
{
    VoicePitch p; p.prepare (rate, 40.0f, 1200.0f); std::vector<float> heard; int all = 0; const int n = std::min (b.getNumSamples(), (int) (rate * 6.0));
    for (int i = 0; i < n; ++i) if (p.push (0.5f * (b.getSample (0, i) + b.getSample (1, i)))) { ++all; if (p.voiced && p.since > 2) heard.push_back (p.note()); }
    if (heard.size() < 5 || (int) heard.size() * 6 < all) return false;
    std::sort (heard.begin(), heard.end()); note = heard[heard.size() / 2]; return true;
}
inline void trimSound (juce::AudioBuffer<float>& b)
{
    const float peak = b.getMagnitude (0, b.getNumSamples()); if (peak < 1.0e-5f) return; int a = 0, z = b.getNumSamples() - 1; auto loud = [&] (int i) { return std::max (std::abs (b.getSample (0, i)), std::abs (b.getSample (1, i))) > peak * 0.003f; };
    while (a < z && ! loud (a)) ++a;
    while (z > a && ! loud (z)) --z;
    a = std::max (0, a - 40); z = std::min (b.getNumSamples() - 1, z + 200); juce::AudioBuffer<float> o (2, z - a + 1); for (int c = 0; c < 2; ++c) o.copyFrom (c, 0, b, c, a, z - a + 1); o.applyGain (0.89f / peak); b = std::move (o);
}
// Plays a few notes on one of the other plugins, to make a starting sound.
struct PlayedNote { int note; double at, length; };
inline std::shared_ptr<Sound> madeWith (Engine& e, const std::vector<float>& values, const std::vector<PlayedNote>& notes, double seconds, const juce::String& name, double bpm = 120.0)
{
    auto s = std::make_shared<Sound>(); s->name = name; e.sr = 44100.0; e.prepare (e.sr); const int n = (int) (seconds * e.sr) / 32 * 32; s->audio.setSize (2, n); s->audio.clear();
    Transport t; t.bpm = bpm; t.beatsPerSample = bpm / 60.0 / e.sr; t.playing = true; auto now = [&] (double at, int i) { const int k = (int) (at * e.sr); return k >= i && k < i + 32; };
    for (int i = 0; i < n; i += 32) { for (auto& q : notes) if (now (q.at + q.length, i)) e.noteOff (q.note); for (auto& q : notes) if (now (q.at, i)) e.noteOn (q.note, 0.9f); e.process (s->audio.getWritePointer (0, i), s->audio.getWritePointer (1, i), 32, values.data(), t); t.ppq += t.beatsPerSample * 32; }
    trimSound (s->audio); const int m = s->audio.getNumSamples(), f = std::min (m, 2000); s->audio.applyGainRamp (m - f, f, 1.0f, 0.0f); s->tuned = findNote (s->audio, e.sr, s->note); return s;
}
inline std::vector<float> defaultsOf (const Info& i, std::initializer_list<std::pair<const char*, float>> extra = {}) { std::vector<float> v; for (auto& p : i.params) v.push_back (p.defaultValue); for (auto& [id, x] : extra) for (size_t k = 0; k < i.params.size(); ++k) if (juce::String (i.params[k].id) == id) v[k] = x; return v; }

//==============================================================================
// Holds one sound that you dropped in. A copy is kept with the plugin, so your song still works if you move the file.
class Crate
{
public:
    static constexpr double kRate = 44100.0;
    Crate (const char* folderName, double longestSeconds, std::function<SoundPtr()> first) : place (folderName), longest (longestSeconds), starter (std::move (first)) { if (auto s = starter()) box.put (s); }
    SoundPtr get() const { return box.get(); }
    const Sound* use() { return box.use(); }
    SoundPtr shared() const { return box.shared(); }
    void put (SoundPtr s) { box.put (std::move (s)); ++changes; }
    void tidyUp() { box.tidyUp(); }
    void startAgain() { put (starter()); }
    juce::File folder() const { return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("AutismIdol").getChildFile (place); }
    bool loadFile (const juce::File& f) { juce::AudioBuffer<float> b; if (! readSound (f, b, kRate, longest)) return false; return loadBuffer (std::move (b), f.getFileNameWithoutExtension()); }
    bool loadBuffer (juce::AudioBuffer<float> b, const juce::String& name)
    {
        auto s = std::make_shared<Sound>(); s->audio = std::move (b); if (s->audio.getMagnitude (0, s->audio.getNumSamples()) < 1.0e-5f) return false;
        s->name = name; trimSound (s->audio); s->tuned = findNote (s->audio, kRate, s->note); keep (*s); put (s); return true;
    }
    void save (juce::ValueTree& t) const { const auto s = get(); if (s == nullptr) return; t.setProperty ("sound", s->id, nullptr); t.setProperty ("soundname", s->name, nullptr); }
    void load (const juce::ValueTree& t)
    {
        const auto id = t["sound"].toString(); if (! t.hasProperty ("sound")) return; if (id.isEmpty()) { put (starter()); return; } if (! id.containsOnly ("0123456789abcdef")) return; if (const auto now = get(); now != nullptr && now->id == id) return;
        auto s = std::make_shared<Sound>(); s->id = id; s->name = t["soundname"].toString(); if (readSound (folder().getChildFile (id + ".flac"), s->audio, kRate, longest)) s->tuned = findNote (s->audio, kRate, s->note); else { s->name = "Missing: " + s->name; s->audio.setSize (2, 64); s->audio.clear(); } put (s);
    }
    std::atomic<int> changes { 0 };
private:
    void keep (Sound& s) const
    {
        juce::uint64 h = 1469598103934665603ull; for (int c = 0; c < 2; ++c) { const auto* p = reinterpret_cast<const juce::uint8*> (s.audio.getReadPointer (c)); for (size_t i = 0; i < (size_t) s.audio.getNumSamples() * sizeof (float); ++i) h = (h ^ p[i]) * 1099511628211ull; }
        s.id = juce::String::toHexString ((juce::int64) h); const auto f = folder().getChildFile (s.id + ".flac"); if (f.existsAsFile()) return; folder().createDirectory(); const juce::TemporaryFile temp (f);
        { std::unique_ptr<juce::OutputStream> os = temp.getFile().createOutputStream(); if (os == nullptr) return; if (auto w = juce::FlacAudioFormat().createWriterFor (os, juce::AudioFormatWriterOptions().withSampleRate (kRate).withNumChannels (2).withBitsPerSample (24))) w->writeFromAudioSampleBuffer (s.audio, 0, s.audio.getNumSamples()); }
        temp.overwriteTargetFileWithTemporary();
    }
    juce::String place; double longest; std::function<SoundPtr()> starter; Handoff<Sound> box;
};

// Shows the sound in a crate. Drop a file on it, double click to pick one, or drag across it to choose a part.
class SoundView : public juce::Component, public juce::FileDragAndDropTarget
{
public:
    SoundView (Crate& c, FxProcessor& p, const char* fromId = nullptr, const char* toId = nullptr) : crate (c), proc (p), from (fromId), to (toId) {}
    juce::String hint { "Drop a sound here" }; std::function<void()> onNew; std::vector<float> marks, heads;
    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat().reduced (1.5f); g.setColour (over ? colours::yellow : colours::soft); g.fillRoundedRectangle (b, 12.0f); const auto w = wave(); const auto s = crate.get();
        if (from != nullptr && s != nullptr) { const float x = getControl (proc, from) / 100.0f, y = to != nullptr ? getControl (proc, to) / 100.0f : x; g.setColour (colours::yellow); if (to != nullptr) g.fillRect (w.getX() + w.getWidth() * x, w.getY(), w.getWidth() * std::max (0.0f, y - x), w.getHeight()); else g.fillRect (w.getX() + w.getWidth() * x - 4.0f, w.getY(), 8.0f, w.getHeight()); }
        if (s != nullptr && s->length() > 0) { const int n = s->length(); g.setColour (colours::ink); for (float x = 0; x < w.getWidth(); x += 3.0f) { const int a = (int) ((float) n * x / w.getWidth()), m = std::max (1, std::min (n - a, (int) ((float) n * 3.0f / w.getWidth()))); const float h = std::max (0.7f, s->audio.getMagnitude (0, a, m) * w.getHeight() * 0.48f); g.fillRect (w.getX() + x, w.getCentreY() - h, 2.0f, h * 2.0f); } }
        for (float m : marks) { g.setColour (colours::teal); g.fillRect (w.getX() + w.getWidth() * m, w.getY(), 2.0f, w.getHeight()); }
        for (float m : heads) if (m >= 0.0f) { g.setColour (colours::pink); g.fillRect (w.getX() + w.getWidth() * clamp01 (m) - 1.5f, w.getY(), 3.0f, w.getHeight()); }
        g.setColour (colours::ink); g.setFont (font (15.0f, true)); g.drawFittedText (say.isNotEmpty() ? say : s == nullptr ? hint : s->name + (s->tuned ? "   note " + noteName (juce::roundToInt (s->note)) : juce::String()) + "   (" + hint.toLowerCase() + ", or double click)", getLocalBounds().reduced (14, 6).removeFromTop (20), juce::Justification::left, 1, 0.8f); g.drawRoundedRectangle (b, 12.0f, 2.5f);
    }
    void mouseDown (const juce::MouseEvent& e) override { pressed = at (e.x); if (from != nullptr && to == nullptr) setControl (proc, from, pressed * 100.0f); }
    void mouseDrag (const juce::MouseEvent& e) override { if (from == nullptr) return; const float now = at (e.x); if (to == nullptr) setControl (proc, from, now * 100.0f); else if (std::abs (now - pressed) > 0.01f) { setControl (proc, from, std::min (now, pressed) * 100.0f); setControl (proc, to, std::max (now, pressed) * 100.0f); } repaint(); }
    void mouseDoubleClick (const juce::MouseEvent&) override { browse(); }
    void browse() { chooser = std::make_unique<juce::FileChooser> ("Pick a sound", juce::File::getSpecialLocation (juce::File::userMusicDirectory), soundFiles()); chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [safe = juce::Component::SafePointer<SoundView> (this)] (const juce::FileChooser& c) { if (safe != nullptr && c.getResult().existsAsFile()) safe->take (c.getResult()); }); }
    bool isInterestedInFileDrag (const juce::StringArray& f) override { return f.size() > 0 && isSoundFile (f[0]); }
    void fileDragEnter (const juce::StringArray&, int, int) override { over = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override { over = false; repaint(); }
    void filesDropped (const juce::StringArray& f, int, int) override { over = false; take (juce::File (f[0])); }
    void take (const juce::File& f) { say = crate.loadFile (f) ? juce::String() : "I can not read " + f.getFileName(); if (say.isEmpty() && onNew) onNew(); repaint(); }
private:
    juce::Rectangle<float> wave() const { return getLocalBounds().toFloat().reduced (12.0f, 8.0f).withTrimmedTop (20.0f); }
    float at (int x) const { return clamp01 (((float) x - wave().getX()) / std::max (1.0f, wave().getWidth())); }
    Crate& crate; FxProcessor& proc; const char *from, *to; std::unique_ptr<juce::FileChooser> chooser; juce::String say; bool over = false; float pressed = 0.0f;
};

//==============================================================================
// A board you draw on. Each step has one row, or none. Below it there can be rows of on and off boxes.
class StepBoard : public juce::Component, private juce::Timer
{
public:
    struct Extra { juce::String name; std::function<bool (int)> get; std::function<void (int)> flip; };
    StepBoard (int stepCount, int rowCount, std::atomic<int>& nowPlaying) : steps (stepCount), rows (rowCount), playing (nowPlaying) { startTimerHz (30); }
    std::function<int (int)> get; std::function<void (int, int)> set; std::function<juce::String (int)> rowName; std::function<float (int)> width; std::vector<Extra> extras; int nameWidth = 62;
    void paint (juce::Graphics& g) override
    {
        const int now = playing.load(); const float w = cellW(), h = rowH(); g.setFont (font (std::min (13.0f, h), true));
        for (int q = 0; q < rows; ++q)
        {
            const float y = h * (float) (rows - 1 - q); g.setColour (colours::ink); g.drawText (rowName (q), 0, (int) y, nameWidth - 6, (int) h, juce::Justification::centredRight);
            for (int k = 0; k < steps; ++k) { const auto b = juce::Rectangle<float> ((float) nameWidth + w * (float) k, y, w, h).reduced (1.0f); const bool on = get (k) == q; g.setColour (on ? (k == now ? colours::teal : colours::pink) : k == now ? colours::tealLt : (k / 4) % 2 ? colours::soft : colours::soft.darker (0.06f)); g.fillRoundedRectangle (on && width ? b.withWidth (w * width (k) - 2.0f) : b, 4.0f); if (on) { g.setColour (colours::ink); g.drawRoundedRectangle (b, 4.0f, 1.5f); } }
        }
        for (size_t x = 0; x < extras.size(); ++x) { const float y = h * (float) rows + 4.0f + 22.0f * (float) x; g.setColour (colours::ink); g.setFont (font (13.0f, true)); g.drawText (extras[x].name, 0, (int) y, nameWidth - 6, 20, juce::Justification::centredRight); for (int k = 0; k < steps; ++k) { const auto b = juce::Rectangle<float> ((float) nameWidth + w * (float) k, y, w, 20.0f).reduced (1.5f); g.setColour (extras[x].get (k) ? colours::yellow : colours::paper); g.fillRoundedRectangle (b, 5.0f); g.setColour (colours::ink); g.drawRoundedRectangle (b, 5.0f, 1.5f); } }
    }
    void mouseDown (const juce::MouseEvent& e) override { brush = 0; touch (e, true); }
    void mouseDrag (const juce::MouseEvent& e) override { touch (e, false); }
private:
    float cellW() const { return (float) (getWidth() - nameWidth) / (float) steps; }
    float rowH() const { return ((float) getHeight() - (extras.empty() ? 0.0f : 6.0f + 22.0f * (float) extras.size())) / (float) rows; }
    void touch (const juce::MouseEvent& e, bool first)
    {
        const int k = (int) std::floor (((float) e.x - (float) nameWidth) / cellW()); if (k < 0 || k >= steps || e.y < 0) return; const float h = rowH();
        if ((float) e.y < h * (float) rows) { if (! first && brush == 3) return; const int q = juce::jlimit (0, rows - 1, rows - 1 - (int) ((float) e.y / h)); if (first) brush = get (k) == q ? 2 : 1; if (brush == 2) { if (get (k) == q) set (k, -1); } else set (k, q); }
        else if (first) { brush = 3; const int x = (int) (((float) e.y - h * (float) rows - 4.0f) / 22.0f); if (x >= 0 && x < (int) extras.size()) extras[(size_t) x].flip (k); }
        repaint();
    }
    void timerCallback() override { repaint(); }
    int steps, rows, brush = 0; std::atomic<int>& playing;
};
// One step of a drawn pattern, and how patterns are saved.
struct Step { std::atomic<int> row { -1 }; std::atomic<bool> a { false }, b { false }; void copy (const Step& o) { row = o.row.load(); a = o.a.load(); b = o.b.load(); } };
template <size_t N> juce::String writeSteps (const std::array<Step, N>& s) { juce::String o; for (auto& x : s) o << x.row.load() << "," << (x.a ? 1 : 0) << "," << (x.b ? 1 : 0) << ";"; return o; }
template <size_t N> void readSteps (std::array<Step, N>& s, const juce::String& text, int rows) { const auto r = juce::StringArray::fromTokens (text, ";", ""); if (r.size() < (int) N) return; for (size_t k = 0; k < N; ++k) { const auto q = juce::StringArray::fromTokens (r[(int) k], ",", ""); if (q.size() == 3) { s[k].row = juce::jlimit (-1, rows - 1, q[0].getIntValue()); s[k].a = q[1] == "1"; s[k].b = q[2] == "1"; } } }

//==============================================================================
// The echo and the room at the end of an instrument.
struct Space
{
    Delay echoes[2]; Room rm; double sr = 44100.0;
    void prepare (double rate) { sr = rate; for (auto& e : echoes) e.prepare ((int) (rate * 1.6)); rm.prepare (rate); }
    void process (float* l, float* r, int n, float echo, float room, const Transport& t, float seconds = 1.8f, float beats = 0.75f)
    {
        const float gap = (float) std::min (1.5 * sr, beats / t.beatsPerSample);
        for (int i = 0; i < n; ++i)
        {
            float a = l[i], b = r[i]; const float x = echoes[0].read (gap), y = echoes[1].read (gap); echoes[0].push (0.5f * (a + b) + y * 0.45f); echoes[1].push (x * 0.8f);
            a += x * echo * 0.6f; b += y * echo * 0.6f; float ra, rb; rm.process (a * room, b * room, seconds, 0.6f, 0.6f, ra, rb); l[i] = softCeiling (a + ra * 1.3f); r[i] = softCeiling (b + rb * 1.3f);
        }
    }
};
// Notes wait here until the next chunk starts.
struct Waiting { struct N { int note; float vel; }; N on[32]; int count = 0; void add (int note, float vel) { if (count < 32) on[count++] = { note, vel }; } };
// The same dice every time, so a bounce is always the same.
inline float dice (juce::uint32 a, juce::uint32 b = 0, juce::uint32 c = 0) { juce::uint32 h = a * 2654435761u ^ (b + 0x9e3779b9u) * 2246822519u ^ (c + 0x85ebca6bu) * 3266489917u; h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; h *= 3266489917u; h ^= h >> 16; return (float) (h >> 8) / 16777216.0f; }
inline juce::int64 floorTo (double x) { return (juce::int64) std::floor (x + 1.0e-7); }
inline int modTo (juce::int64 a, int n) { return (int) (((a % n) + n) % n); }
} // namespace msg::fx
