#pragma once
#include "WordData.h"
#include "fx/Parts.h"
#include "msg/Theme.h"

namespace msg::fx
{
// Knows how English words sound. The list comes with the plugin, so nothing you write leaves your computer.
class WordBook
{
public:
    struct Word { std::string_view text, sound; int common = 9, beats = 1; };
    static const WordBook& get() { static const WordBook b; return b; }

    static juce::String clean (const juce::String& w) { return w.toLowerCase().replaceCharacter (juce::juce_wchar (0x2019), '\'').retainCharacters ("abcdefghijklmnopqrstuvwxyz'").trimCharactersAtStart ("'"); }
    const Word* find (const juce::String& raw) const
    {
        auto look = [this] (const juce::String& s) -> const Word* { const auto t = s.toStdString(); const auto i = std::lower_bound (words.begin(), words.end(), std::string_view (t), [] (const Word& a, std::string_view b) { return a.text < b; }); return i != words.end() && i->text == t ? &*i : nullptr; };
        const auto w = clean (raw); if (w.isEmpty()) return nullptr; if (auto* a = look (w)) return a; if (w.endsWith ("in'")) if (auto* a = look (w.dropLastCharacters (1) + "g")) return a; return look (w.trimCharactersAtEnd ("'"));
    }
    int syllables (const juce::String& raw) const
    {
        if (auto* w = find (raw)) return w->beats;
        const auto w = clean (raw); if (w.isEmpty()) return raw.containsAnyOf ("0123456789") ? 1 : 0;
        int n = 0; bool was = false; for (int i = 0; i < w.length(); ++i) { const bool v = juce::String ("aeiouy").containsChar (w[i]); if (v && ! was) ++n; was = v; } if (w.endsWithChar ('e') && ! w.endsWith ("le") && n > 1) --n; return std::max (1, n);
    }
    int lineSyllables (const juce::String& line) const { juce::StringArray a; a.addTokens (line, " \t-,.!?;:()[]\"/", ""); int n = 0; for (auto& w : a) n += syllables (w); return n; }

    // Perfect rhymes first, then words that share the same vowel sound.
    juce::StringArray rhymes (const juce::String& raw, bool close, int most) const
    {
        juce::StringArray out; const auto* w = find (raw); if (w == nullptr) return out; std::vector<const Word*> hits; const auto shape = vowels (w->sound);
        for (auto& q : words) { if (q.common > 6 || q.text == w->text) continue; const bool same = q.sound == w->sound; if (close ? (! same && vowels (q.sound) == shape && ending (q.sound) == ending (w->sound)) : same) hits.push_back (&q); }
        std::stable_sort (hits.begin(), hits.end(), [&] (auto* a, auto* b) { const int x = a->common * 2 + std::abs (a->beats - w->beats), y = b->common * 2 + std::abs (b->beats - w->beats); return x < y; });
        for (auto* h : hits) { if (out.size() >= most) break; out.add (juce::String (h->text.data(), h->text.size())); } return out;
    }
    size_t size() const { return words.size(); }
private:
    // The sounds, in the order the word list was made with.
    static bool isVowel (char c) { const int k = c >= 'a' ? c - 'a' + 26 : c - 'A'; return k <= 5 || k == 10 || k == 11 || k == 12 || k == 16 || k == 17 || k == 24 || k == 25 || k == 32 || k == 33; }
    static std::string vowels (std::string_view s) { std::string o; for (char c : s) if (isVowel (c)) o += c; return o; }
    // Sounds that feel alike at the end of a word: m n ng, p t k, b d g, f th s sh, v dh z zh.
    static int ending (std::string_view s)
    {
        const char c = s.empty() ? 'A' : s.back(); if (isVowel (c)) return 0; const int k = c >= 'a' ? c - 'a' + 26 : c - 'A';
        switch (k) { case 21: case 22: case 23: return 1; case 26: case 30: case 19: case 7: return 2; case 6: case 8: case 14: case 18: return 3; case 13: case 31: case 28: case 29: return 4; case 34: case 9: case 37: case 38: return 5; case 20: case 27: return 6; default: return 7; }
    }
    WordBook()
    {
        juce::MemoryInputStream in (WordData::words_txt_gz, (size_t) WordData::words_txt_gzSize, false); juce::GZIPDecompressorInputStream gz (&in, false, juce::GZIPDecompressorInputStream::gzipFormat); gz.readIntoMemoryBlock (raw_); const char *p = static_cast<const char*> (raw_.getData()), *end = p + raw_.getSize(); words.reserve (54000);
        while (p < end) { const char* e = std::find (p, end, '\n'); const char* s = std::find (p, e, ' '); if (e - s > 3) words.push_back ({ { p, (size_t) (s - p) }, { s + 3, (size_t) (e - s - 3) }, s[1] - '0', s[2] - '0' }); p = e + 1; }
        std::sort (words.begin(), words.end(), [] (auto& a, auto& b) { return a.text < b.text; });
    }
    juce::MemoryBlock raw_; std::vector<Word> words;
};

// A place for your words, inside your project.
class LyricPad : public Engine
{
public:
    enum { click, sound, every, swing_, line, from, song };

    static const Info& info()
    {
        static const Info i {
            "Lyric Pad", "Write your lyrics inside your project. It counts the syllables in each line, finds rhymes, and shows the line to sing while your song plays.",
            {
                { "click", "Click", "A click to practise your flow. Turn it to 0 before you export.", 0, 100, 0, "%" },
                choice ("sound", "Click sound", "What the click sounds like.", { "Soft", "Wood", "Beep", "Hat" }, 1),
                choice ("every", "Click every", "How often it clicks.", { "Bar", "Beat", "Half beat", "Quarter beat" }, 1),
                { "swing", "Swing", "Moves every second click late, for a bouncy flow.", 0, 100, 0 },
                choice ("line", "One line lasts", "For the yellow line that follows your song.", { "1 bar", "2 bars", "4 bars" }, 1),
                choice ("from", "Lyrics start at", "The bar where your first line begins.", { "Bar 1", "Bar 5", "Bar 9", "Bar 17", "Bar 33" }, 0),
                { "song", "Your song", "How loud the track under this plugin is.", 0, 100, 100, "%" },
            },
            {
                { "Just Write", "A quiet page.", {} },
                { "Flow Practice", "A click on every beat.", { { "click", 50 } } },
                { "Fast Rap Practice", "Four clicks in every beat.", { { "click", 45 }, { "every", 3 }, { "sound", 3 }, { "line", 0 } } },
                { "Slow Song", "One click for each bar.", { { "click", 40 }, { "every", 0 }, { "sound", 0 }, { "line", 2 } } },
            }, { "Controls" }, false, 0, 330, 0, false };
        return i;
    }

    void prepare (double) override { env = 0.0f; phase = 0.0f; before = -1; noise = {}; hat.reset(); hz = 1000.0f; }
    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        static const double lens[] = { 4.0, 1.0, 0.5, 0.25 }, bars[] = { 4, 8, 16 }, begin[] = { 0, 16, 32, 64, 128 }; const double len = lens[(int) v[every]], sw = v[swing_] / 100.0 / 3.0; const int kind = (int) v[sound]; const float g = v[click] / 100.0f, me = v[song] / 100.0f;
        static const float tones[] = { 620, 1150, 1500, 5000 }, falls[] = { 0.03f, 0.012f, 0.035f, 0.018f }; const float fall = fallFor (sr, falls[kind]); hat.set (sr, 7000.0f, 0.8f);
        for (int i = 0; i < n; ++i)
        {
            const double b = t.ppq + t.beatsPerSample * i + 1.0e-7, pair = b / (len * 2.0), q = pair - std::floor (pair); const auto k = (juce::int64) std::floor (pair) * 2 + (q >= 0.5 + sw * 0.5 ? 1 : 0);
            if (k != before) { if (before != -1 || wrap1 (b / len) < 0.01) { const double at = (double) k * len; const bool one = std::abs (std::remainder (at, 4.0)) < 0.01; env = one ? 1.0f : wrap1 (at) < 0.01 ? 0.65f : 0.4f; hz = tones[kind] * (one ? 1.5f : 1.0f); phase = 0.0f; } before = k; }
            phase = wrapF (phase + hz / (float) sr); const float y = (kind == 3 ? hat.highpass (noise.next()) * 0.8f : kind == 2 ? (phase < 0.5f ? 0.4f : -0.4f) : std::sin (kTau * phase)) * env * g * 0.5f; env *= fall; l[i] = l[i] * me + y; r[i] = r[i] * me + y;
        }
        now.store (t.playing ? (int) std::floor ((t.ppq - begin[(int) v[from]]) / bars[(int) v[line]]) : -1, std::memory_order_relaxed);
    }

    juce::String getText() const { const juce::ScopedLock g (lock); return text; }
    void setText (const juce::String& s) { const juce::ScopedLock g (lock); text = s; }
    void save (juce::ValueTree& t) override { t.setProperty ("lyrics", getText(), nullptr); }
    void load (const juce::ValueTree& t) override { setText (t["lyrics"].toString().substring (0, 200000)); ++loaded; }
    std::unique_ptr<juce::Component> createExtra (FxProcessor&) override { return std::make_unique<Panel> (*this); }
    std::atomic<int> now { -1 }, loaded { 0 };

private:
    class Panel : public juce::Component, private juce::Timer, private juce::TextEditor::Listener
    {
    public:
        explicit Panel (LyricPad& e) : engine (e)
        {
            editor.setMultiLine (true, false); editor.setReturnKeyStartsNewLine (true); editor.setFont (font (17.0f)); editor.setLineSpacing (1.25f); editor.setColour (juce::TextEditor::backgroundColourId, juce::Colours::transparentBlack); editor.setColour (juce::TextEditor::textColourId, colours::ink); editor.setColour (juce::TextEditor::highlightColourId, colours::teal.withAlpha (0.5f)); editor.setColour (juce::TextEditor::highlightedTextColourId, colours::ink); editor.setColour (juce::CaretComponent::caretColourId, colours::pink); editor.setColour (juce::TextEditor::outlineColourId, juce::Colours::transparentBlack); editor.setColour (juce::TextEditor::focusedOutlineColourId, juce::Colours::transparentBlack);
            editor.setTextToShowWhenEmpty ("Write here. One line for each line you sing.", colours::mute); editor.setText (engine.getText(), false); editor.addListener (this); addAndMakeVisible (editor);
            for (auto& b : picks) { b.onClick = [this, &b] { put (b.getButtonText()); }; addChildComponent (b); } near_.setClickingTogglesState (true); near_.setTooltip ("Shows words that nearly rhyme. Rappers use these all the time."); near_.onClick = [this] { word = {}; look(); }; addAndMakeVisible (near_); copy.setTooltip ("Copies all your lyrics."); copy.onClick = [this] { juce::SystemClipboard::copyTextToClipboard (editor.getText()); }; addAndMakeVisible (copy); seen = engine.loaded; look(); startTimerHz (12);
        }
        void resized() override
        {
            auto r = getLocalBounds().withTrimmedRight (4); side = r.removeFromRight (std::min (300, r.getWidth() / 2)); r.removeFromRight (10); page = r; editor.setBounds (page.reduced (10, 8).withTrimmedRight (38)); auto s = side.reduced (10, 8); s.removeFromTop (26); auto low = s.removeFromBottom (30); layRow (low, { &near_, &copy }, 8); s.removeFromBottom (6);
            const int cols = 3, rows = kPicks / cols, w = s.getWidth() / cols, h = s.getHeight() / rows; for (int k = 0; k < kPicks; ++k) picks[(size_t) k].setBounds (juce::Rectangle<int> (s.getX() + w * (k % cols), s.getY() + h * (k / cols), w, h).reduced (2));
        }
        void paint (juce::Graphics& g) override
        {
            g.setColour (colours::paper); g.fillRoundedRectangle (page.toFloat(), 12.0f); g.setColour (colours::soft); g.fillRoundedRectangle (side.toFloat(), 12.0f); const auto lines = juce::StringArray::fromLines (editor.getText()); int at = 0; const int on = singing (lines); g.saveState(); g.reduceClipRegion (page.reduced (3)); const auto& book = WordBook::get();
            for (int k = 0; k < lines.size(); ++k)
            {
                const auto spot = editor.getCaretRectangleForCharIndex (at); const float y = (float) (spot.getY() + editor.getY()), h = (float) std::max (18, spot.getHeight()); at += lines[k].length() + 1; if (lines[k].trim().isEmpty() || y < (float) page.getY() - 30.0f || y > (float) page.getBottom()) continue;
                if (k == on) { g.setColour (colours::yellow); g.fillRoundedRectangle ((float) page.getX() + 6, y - 1, (float) page.getWidth() - 12, h + 2, 6.0f); } g.setColour (colours::pink.darker (0.1f)); g.setFont (font (14.0f, true)); g.drawText (juce::String (book.lineSyllables (lines[k])), page.getRight() - 44, (int) y, 34, (int) h, juce::Justification::centredRight);
            }
            g.restoreState(); g.setColour (colours::ink); g.setFont (font (14.0f, true)); g.drawFittedText (word.isEmpty() ? "Rhymes show up here" : found == 0 ? "No rhymes for \"" + word + "\"" : (near_.getToggleState() ? "Nearly rhymes with \"" : "Rhymes with \"") + word + "\"", side.getX() + 12, side.getY() + 8, side.getWidth() - 24, 22, juce::Justification::left, 1); g.drawRoundedRectangle (page.toFloat().reduced (1.0f), 12.0f, 2.5f); g.drawRoundedRectangle (side.toFloat().reduced (1.0f), 12.0f, 2.5f);
        }
    private:
        static constexpr int kPicks = 24;
        int singing (const juce::StringArray& lines) const { int want = engine.now.load(); if (want < 0) return -1; for (int k = 0; k < lines.size(); ++k) if (lines[k].trim().isNotEmpty() && want-- == 0) return k; return -1; }
        void textEditorTextChanged (juce::TextEditor&) override { engine.setText (editor.getText()); look(); repaint(); }
        // The word you selected, or the last word of the line above or the line you are on.
        juce::String wanted() const
        {
            if (const auto s = editor.getHighlightedText().trim(); s.isNotEmpty() && ! s.containsAnyOf (" \n")) return WordBook::clean (s);
            const auto all = editor.getText(); const int caret = juce::jlimit (0, all.length(), editor.getCaretPosition()); int a = caret, b = caret; while (a > 0 && all[a - 1] != '\n') --a; while (b < all.length() && all[b] != '\n') ++b; auto here = all.substring (a, b).trim(); if (here.isEmpty() || (caret == b && a > 0 && all.substring (a, b).endsWithChar (' '))) { const auto up = juce::StringArray::fromLines (all.substring (0, std::max (0, a - 1))); for (int k = up.size(); --k >= 0;) if (up[k].trim().isNotEmpty()) { here = up[k].trim(); break; } } return WordBook::clean (here.fromLastOccurrenceOf (" ", false, false));
        }
        void look()
        {
            const auto w = wanted(); if (w == word) return; word = w; const auto list = w.isEmpty() ? juce::StringArray() : WordBook::get().rhymes (w, near_.getToggleState(), kPicks); found = list.size(); for (int k = 0; k < kPicks; ++k) { auto& b = picks[(size_t) k]; b.setVisible (k < found); if (k < found) b.setButtonText (list[k]); } repaint();
        }
        void put (const juce::String& w) { const auto all = editor.getText(); const int c = editor.getHighlightedRegion().getStart(); const bool gap = c > 0 && ! juce::CharacterFunctions::isWhitespace (all[c - 1]); editor.insertTextAtCaret ((gap && editor.getHighlightedRegion().isEmpty() ? " " : "") + w); editor.grabKeyboardFocus(); }
        void timerCallback() override { if (seen != engine.loaded.load()) { seen = engine.loaded; editor.setText (engine.getText(), false); } look(); const int n = engine.now.load(), v = editor.getCaretRectangleForCharIndex (0).getY(); if (n != last || v != scroll) { last = n; scroll = v; repaint(); } }
        LyricPad& engine; juce::TextEditor editor; std::array<juce::TextButton, kPicks> picks; juce::TextButton near_ { "Near rhymes" }, copy { "Copy all" }; juce::Rectangle<int> page, side; juce::String word; int found = 0, seen = 0, last = -2, scroll = 0;
    };
    mutable juce::CriticalSection lock; juce::String text; float env = 0.0f, phase = 0.0f, hz = 1000.0f; juce::int64 before = -1; Noise noise; Filter hat;
};
} // namespace msg::fx
