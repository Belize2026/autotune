#pragma once
#include "SoundData.h"
#include "fx/More.h"

// Turns written words into sounds, and sounds into a singing mouth.
namespace msg::fx::speech
{
enum Phone { AA, AE, AH, AO, AW, AY, B, CH, D, DH, EH, ER, EY, F, G, HH, IH, IY, JH, K, L, M, N, NG, OW, OY, P, R, S, SH, T, TH, UH, UW, V, W, Y, Z, ZH, AX, kPhones };
inline bool isVowel (int p) { static const bool v[kPhones] = { 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 1, 1, 1, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0, 1 }; return p >= 0 && p < kPhones && v[p]; }

struct Syllable { std::array<juce::int8, 5> on {}, off {}; int ons = 0, offs = 0, vowel = AH; bool newWord = false, lastOfWord = false, lastOfLine = false; juce::String text; };
struct Script { std::vector<Syllable> syllables; };

class SoundBook
{
public:
    static const SoundBook& get() { static const SoundBook b; return b; }
    std::vector<int> sounds (const juce::String& word) const
    {
        const auto w = word.toLowerCase().replaceCharacter (juce::juce_wchar (0x2019), '\'').retainCharacters ("abcdefghijklmnopqrstuvwxyz'0123456789"); if (w.isEmpty()) return {};
        if (w.containsAnyOf ("0123456789"))
        {
            static const char* n[] = { "zero", "one", "two", "three", "four", "five", "six", "seven", "eight", "nine" }; std::vector<int> o; juce::String part; auto flush = [&] { if (part.isNotEmpty()) for (int p : sounds (part)) o.push_back (p); part.clear(); };
            for (int k = 0; k < w.length(); ++k) if (w[k] >= '0' && w[k] <= '9') { flush(); for (int p : sounds (n[w[k] - '0'])) o.push_back (p); } else part << juce::String::charToString (w[k]);
            flush(); return o;
        }
        static const std::map<juce::String, const char*> slang { { "uwu", "UW W UW" }, { "owo", "OW W OW" }, { "rawr", "R AA R" }, { "nya", "N Y AA" }, { "kawaii", "K AX W AY" }, { "desu", "D EH S UW" }, { "senpai", "S EH N P AY" }, { "msg", "EH M EH S JH IY" }, { "hyperpop", "HH AY P ER P AA P" }, { "scenecore", "S IY N K AO R" }, { "ravecore", "R EY V K AO R" }, { "digicore", "D IH JH IY K AO R" }, { "autotune", "AO T OW T UW N" }, { "emo", "IY M OW" }, { "hehe", "HH EH HH EH" }, { "woah", "W OW" }, { "whoa", "W OW" }, { "ooh", "UW" }, { "ohh", "OW" }, { "ahh", "AA" }, { "hmm", "HH AH M" }, { "mhm", "M AH HH AH M" }, { "la", "L AA" }, { "na", "N AA" }, { "da", "D AA" }, { "ayy", "EY" }, { "ay", "EY" }, { "skrrt", "S K ER T" }, { "omg", "OW EH M JH IY" }, { "wifi", "W AY F AY" }, { "ily", "AY L AH V Y UW" } };
        if (auto it = slang.find (w); it != slang.end()) return names (it->second);
        if (auto f = look (w); ! f.empty()) return f;
        // Stretched words, like "soooo" and "yessss".
        juce::String shorter; for (int k = 0; k < w.length(); ++k) if (k < 2 || w[k] != w[k - 1] || w[k] != w[k - 2]) shorter << juce::String::charToString (w[k]);
        if (shorter != w) { if (auto f = look (shorter); ! f.empty()) return f; juce::String one; for (int k = 0; k < shorter.length(); ++k) if (k == 0 || shorter[k] != shorter[k - 1]) one << juce::String::charToString (shorter[k]); if (auto f = look (one); ! f.empty()) return f; }
        if (w.endsWith ("in'")) if (auto f = look (w.dropLastCharacters (1) + "g"); ! f.empty()) { f.back() = N; return f; }
        // Two words stuck together, like "ghostgirl".
        for (int k = w.length() - 3; k >= 3; --k) { auto a = look (w.substring (0, k)), b = look (w.substring (k)); if (! a.empty() && ! b.empty()) { a.insert (a.end(), b.begin(), b.end()); return a; } }
        return guess (w);
    }
    Script read (const juce::String& text) const
    {
        Script s;
        for (auto& line : juce::StringArray::fromLines (text.substring (0, 20000)))
        {
            juce::StringArray list; list.addTokens (line, " \t,.!?;:()[]\"/-~*", ""); list.removeEmptyStrings();
            for (auto& w : list) { auto p = sounds (w); auto cut = split (p); if (cut.empty()) continue; cut.front().newWord = true; cut.back().lastOfWord = true; const int n = (int) cut.size(), len = w.length(); for (int k = 0; k < n; ++k) { cut[(size_t) k].text = n == 1 ? w : w.substring (len * k / n, len * (k + 1) / n) + (k < n - 1 ? "-" : ""); s.syllables.push_back (cut[(size_t) k]); } }
            if (! s.syllables.empty()) s.syllables.back().lastOfLine = true;
        }
        return s;
    }
private:
    static std::vector<int> names (const juce::String& s)
    {
        static const char* n[] = { "AA", "AE", "AH", "AO", "AW", "AY", "B", "CH", "D", "DH", "EH", "ER", "EY", "F", "G", "HH", "IH", "IY", "JH", "K", "L", "M", "N", "NG", "OW", "OY", "P", "R", "S", "SH", "T", "TH", "UH", "UW", "V", "W", "Y", "Z", "ZH", "AX" };
        std::vector<int> o; for (auto& t : juce::StringArray::fromTokens (s, " ", "")) for (int k = 0; k < kPhones; ++k) if (t == n[k]) o.push_back (k); return o;
    }
    std::vector<int> look (const juce::String& w) const
    {
        const auto t = w.toStdString(); const auto i = std::lower_bound (words.begin(), words.end(), std::string_view (t), [] (auto& a, std::string_view b) { return a.first < b; }); if (i == words.end() || i->first != t) return {};
        std::vector<int> o; for (char c : i->second) o.push_back (c >= 'a' ? c - 'a' + 26 : c - 'A'); return o;
    }
    // For words nobody has ever written down.
    static std::vector<int> guess (const juce::String& word)
    {
        const auto w = word.removeCharacters ("'"); if (w.isEmpty()) return {};
        if (! w.containsAnyOf ("aeiouy")) { static const char* l[] = { "EY", "B IY", "S IY", "D IY", "IY", "EH F", "JH IY", "EY CH", "AY", "JH EY", "K EY", "EH L", "EH M", "EH N", "OW", "P IY", "K Y UW", "AA R", "EH S", "T IY", "Y UW", "V IY", "D AH B AX L Y UW", "EH K S", "W AY", "Z IY" }; std::vector<int> o; for (int k = 0; k < std::min (8, w.length()); ++k) for (int p : names (l[w[k] - 'a'])) o.push_back (p); return o; }
        struct Rule { const char *text, *say; };
        static const Rule rules[] = { { "tch", "CH" }, { "sch", "S K" }, { "igh", "AY" }, { "dge", "JH" }, { "que", "K" }, { "tion", "SH AX N" }, { "sh", "SH" }, { "ch", "CH" }, { "th", "TH" }, { "ph", "F" }, { "wh", "W" }, { "ck", "K" }, { "ng", "NG" }, { "qu", "K W" }, { "kn", "N" }, { "wr", "R" }, { "ee", "IY" }, { "ea", "IY" }, { "oo", "UW" }, { "ou", "AW" }, { "ow", "OW" }, { "oi", "OY" }, { "oy", "OY" }, { "ai", "EY" }, { "ay", "EY" }, { "au", "AO" }, { "aw", "AO" }, { "ie", "IY" }, { "ar", "AA R" }, { "er", "ER" }, { "ir", "ER" }, { "ur", "ER" }, { "or", "AO R" }, { "ew", "UW" }, { "eu", "UW" }, { "oa", "OW" }, { "ue", "UW" }, { "x", "K S" }, { "b", "B" }, { "d", "D" }, { "f", "F" }, { "h", "HH" }, { "j", "JH" }, { "k", "K" }, { "l", "L" }, { "m", "M" }, { "n", "N" }, { "p", "P" }, { "q", "K" }, { "r", "R" }, { "s", "S" }, { "t", "T" }, { "v", "V" }, { "w", "W" }, { "z", "Z" } };
        auto vowel = [&] (int k) { return k >= 0 && k < w.length() && juce::String ("aeiouy").containsChar (w[k]); }; std::vector<int> o; auto add = [&] (const char* s) { for (int p : names (s)) if (o.empty() || o.back() != p || isVowel (p)) o.push_back (p); };
        for (int k = 0; k < w.length();)
        {
            const auto c = w[k]; bool done = false; for (auto& r : rules) { const juce::String t (r.text); if (w.substring (k, k + t.length()) == t) { add (r.say); k += t.length(); done = true; break; } } if (done) continue;
            const bool end = k == w.length() - 1, magic = ! vowel (k + 1) && k + 2 == w.length() - 1 && w[k + 2] == 'e', soft = k + 1 < w.length() && juce::String ("eiy").containsChar (w[k + 1]);
            switch (c) { case 'a': add (magic ? "EY" : end ? "AX" : "AE"); break; case 'e': if (! (end && ! o.empty() && std::any_of (o.begin(), o.end(), [] (int p) { return isVowel (p); }))) add (end || magic ? "IY" : "EH"); break; case 'i': add (magic ? "AY" : end ? "IY" : "IH"); break; case 'o': add (magic || end ? "OW" : "AA"); break; case 'u': add (magic || end ? "UW" : "AH"); break; case 'y': add (vowel (k + 1) ? "Y" : end && o.size() < 3 && std::none_of (o.begin(), o.end(), [] (int p) { return isVowel (p); }) ? "AY" : "IY"); break; case 'c': add (soft ? "S" : "K"); break; case 'g': add (soft && k > 0 ? "JH" : "G"); break; default: break; }
            ++k;
        }
        return o;
    }
    // Every part of a word that gets its own note.
    static std::vector<Syllable> split (const std::vector<int>& p)
    {
        std::vector<Syllable> out; std::vector<size_t> at; for (size_t k = 0; k < p.size(); ++k) if (isVowel (p[k])) at.push_back (k);
        if (at.empty()) return out;
        auto pairOk = [] (int a, int b) { if (a == S) return b == T || b == P || b == K || b == L || b == M || b == N || b == W; if (b == R) return a == P || a == B || a == T || a == D || a == K || a == G || a == F || a == TH || a == SH; if (b == L) return a == P || a == B || a == K || a == G || a == F; if (b == W) return a == K || a == T || a == D; return b == Y && a != Y && a != W && a != R; };
        size_t from = 0;
        for (size_t v = 0; v < at.size(); ++v)
        {
            size_t end = p.size(); if (v + 1 < at.size()) { end = at[v + 1]; if (end > at[v] + 1 && p[end - 1] != NG) { --end; if (end > at[v] + 1 && pairOk (p[end - 1], p[end])) { --end; if (end > at[v] + 1 && p[end - 1] == S && p[end] != S && p[end + 1] != Y) --end; } } }
            Syllable s; s.vowel = p[at[v]]; for (size_t k = from; k < at[v] && s.ons < 5; ++k) s.on[(size_t) s.ons++] = (juce::int8) p[k]; for (size_t k = at[v] + 1; k < end && s.offs < 5; ++k) s.off[(size_t) s.offs++] = (juce::int8) p[k]; out.push_back (s); from = end;
        }
        return out;
    }
    SoundBook()
    {
        juce::MemoryInputStream in (SoundData::sounds_txt_gz, (size_t) SoundData::sounds_txt_gzSize, false); juce::GZIPDecompressorInputStream gz (&in, false, juce::GZIPDecompressorInputStream::gzipFormat); gz.readIntoMemoryBlock (raw); const char *p = static_cast<const char*> (raw.getData()), *end = p + raw.getSize();
        while (p < end) { const char *e = std::find (p, end, '\n'), *s = std::find (p, e, ' '); if (s < e) words.push_back ({ { p, (size_t) (s - p) }, { s + 1, (size_t) (e - s - 1) } }); p = e + 1; }
        std::sort (words.begin(), words.end());
    }
    juce::MemoryBlock raw; std::vector<std::pair<std::string_view, std::string_view>> words;
};

//==============================================================================
// What the mouth does for each sound: where it rings, how wide, and how much voice, breath and hiss it has.
struct Shape { float f[3], b[3]; };
inline const Shape& shapeOf (int p, bool second = false)
{
    static const Shape v[kPhones] = {
        { { 730, 1180, 2550 }, { 110, 80, 150 } }, { { 680, 1720, 2480 }, { 80, 110, 200 } }, { { 640, 1220, 2550 }, { 80, 60, 140 } }, { { 580, 920, 2570 }, { 90, 90, 90 } }, { { 690, 1230, 2550 }, { 80, 70, 140 } }, { { 700, 1200, 2550 }, { 90, 70, 170 } },
        { { 200, 1000, 2150 }, { 60, 110, 130 } }, { { 330, 1850, 2820 }, { 200, 90, 300 } }, { { 200, 1650, 2650 }, { 60, 100, 170 } }, { { 270, 1290, 2540 }, { 60, 80, 170 } }, { { 550, 1780, 2520 }, { 60, 90, 180 } }, { { 480, 1300, 1620 }, { 80, 60, 100 } }, { { 490, 1850, 2540 }, { 70, 100, 180 } },
        { { 340, 1100, 2080 }, { 200, 120, 150 } }, { { 210, 1950, 2750 }, { 60, 150, 280 } }, { { 500, 1500, 2500 }, { 250, 150, 200 } }, { { 410, 1950, 2600 }, { 50, 100, 140 } }, { { 290, 2220, 3000 }, { 50, 180, 380 } }, { { 260, 1850, 2820 }, { 60, 80, 270 } }, { { 300, 1950, 2750 }, { 160, 150, 280 } },
        { { 340, 1080, 2850 }, { 60, 110, 280 } }, { { 270, 1150, 2150 }, { 50, 260, 260 } }, { { 270, 1500, 2550 }, { 50, 280, 260 } }, { { 270, 2050, 2850 }, { 50, 300, 260 } }, { { 540, 1080, 2350 }, { 80, 70, 80 } }, { { 550, 930, 2400 }, { 80, 60, 130 } }, { { 380, 1000, 2150 }, { 200, 110, 130 } },
        { { 330, 1100, 1480 }, { 70, 100, 120 } }, { { 320, 1500, 2550 }, { 200, 80, 200 } }, { { 300, 1840, 2750 }, { 200, 100, 300 } }, { { 350, 1700, 2650 }, { 200, 120, 200 } }, { { 320, 1290, 2540 }, { 200, 90, 200 } }, { { 460, 1130, 2380 }, { 80, 100, 80 } }, { { 330, 1130, 2250 }, { 65, 110, 140 } }, { { 240, 1100, 2080 }, { 60, 90, 120 } },
        { { 290, 640, 2200 }, { 50, 80, 60 } }, { { 260, 2200, 3020 }, { 40, 250, 500 } }, { { 240, 1500, 2550 }, { 70, 60, 180 } }, { { 260, 1840, 2750 }, { 70, 100, 300 } }, { { 520, 1350, 2500 }, { 80, 70, 140 } } };
    static const Shape aw { { 420, 900, 2350 }, { 80, 70, 80 } }, ay { { 370, 2050, 2650 }, { 70, 100, 200 } }, ey { { 320, 2180, 2750 }, { 55, 120, 200 } }, ow { { 400, 820, 2300 }, { 80, 70, 70 } }, oy { { 360, 1960, 2500 }, { 60, 100, 160 } }, iy { { 270, 2320, 3050 }, { 50, 180, 380 } }, uw { { 300, 900, 2200 }, { 65, 100, 140 } };
    if (second) switch (p) { case AW: return aw; case AY: return ay; case EY: return ey; case OW: return ow; case OY: return oy; case IY: return iy; case UW: return uw; default: break; }
    return v[p];
}
inline bool moves (int p) { return p == AW || p == AY || p == EY || p == OW || p == OY; }

// One little piece of a sound.
struct Piece { Shape shape {}; float ms = 0, voice = 0, breath = 0, hiss = 0, hissHz = 5000, hissQ = 1, ease = 20; bool hold = false, nose = false; };

// Turns a syllable into pieces. next is the vowel that follows, prev the vowel before.
template <typename Add> void pieces (int p, int vowel, bool before, Add&& add)
{
    Piece q; q.shape = shapeOf (p); const Shape near = shapeOf (vowel, ! before && moves (vowel));
    auto gap = [&] (float ms, float voice) { Piece g = q; g.ms = ms; g.voice = voice; g.ease = 12; add (g); };
    auto pop = [&] (float ms, float level, float hz, float width) { Piece g = q; g.ms = ms; g.hiss = level; g.hissHz = hz; g.hissQ = width; g.ease = 6; add (g); };
    auto air = [&] (float ms, float level) { Piece g; g.shape = near; for (int k = 0; k < 3; ++k) { g.shape.f[k] = lerp (q.shape.f[k], near.f[k], 0.6f); g.shape.b[k] *= 1.6f; } g.ms = ms; g.breath = level; g.ease = 16; add (g); };
    const float back = near.f[1] < 1300.0f ? 1500.0f : 2600.0f;      // K and G move with the vowel next to them
    switch (p)
    {
        case P: gap (55, 0); pop (9, 0.5f, 900, 0.5f); air (before ? 38 : 25, 0.5f); break;
        case T: gap (45, 0); pop (14, 0.75f, 4600, 0.8f); air (before ? 36 : 15, 0.4f); break;
        case K: q.shape.f[1] = std::min (q.shape.f[1], near.f[1] + 500.0f); gap (50, 0); pop (20, 0.75f, back, 1.6f); air (before ? 38 : 18, 0.45f); break;
        case B: gap (45, 0.16f); pop (5, 0.25f, 700, 0.5f); break;
        case D: gap (38, 0.16f); pop (8, 0.4f, 4200, 0.8f); break;
        case G: q.shape.f[1] = std::min (q.shape.f[1], near.f[1] + 500.0f); gap (42, 0.16f); pop (13, 0.42f, back, 1.6f); break;
        case CH: gap (42, 0); q.ms = 78; q.hiss = 0.7f; q.hissHz = 3300; q.hissQ = 0.9f; q.ease = 6; add (q); break;
        case JH: gap (32, 0.14f); q.ms = 48; q.hiss = 0.42f; q.voice = 0.3f; q.hissHz = 3100; q.hissQ = 0.9f; q.ease = 8; add (q); break;
        case S: q.ms = 100; q.hiss = 0.62f; q.hissHz = 7600; q.hissQ = 1.0f; add (q); break;
        case SH: q.ms = 100; q.hiss = 0.66f; q.hissHz = 3300; q.hissQ = 1.0f; add (q); break;
        case F: q.ms = 85; q.hiss = 0.24f; q.hissHz = 5000; q.hissQ = 0.3f; add (q); break;
        case TH: q.ms = 80; q.hiss = 0.17f; q.hissHz = 6200; q.hissQ = 0.4f; add (q); break;
        case Z: q.ms = 75; q.hiss = 0.36f; q.voice = 0.4f; q.hissHz = 7400; q.hissQ = 1.0f; add (q); break;
        case ZH: q.ms = 75; q.hiss = 0.36f; q.voice = 0.4f; q.hissHz = 3100; q.hissQ = 1.0f; add (q); break;
        case V: q.ms = 60; q.hiss = 0.08f; q.voice = 0.45f; q.hissHz = 4500; q.hissQ = 0.4f; add (q); break;
        case DH: q.ms = 48; q.hiss = 0.05f; q.voice = 0.45f; q.hissHz = 6000; q.hissQ = 0.4f; add (q); break;
        case HH: q.shape = near; for (auto& b : q.shape.b) b *= 1.7f; q.ms = 62; q.breath = 0.6f; add (q); break;
        case M: case N: case NG: q.ms = before ? 72 : 95; q.voice = 0.75f; q.nose = true; q.ease = 13; add (q); break;
        case L: case R: q.ms = 62; q.voice = 0.75f; q.ease = 24; add (q); break;
        case W: case Y: q.ms = 58; q.voice = 0.75f; q.ease = 26; add (q); break;
        default: q.ms = 90; q.voice = 1; add (q); break;
    }
}

// The tube that shapes the voice. Five rings, one after the other, and a second way out for hiss.
struct Tube
{
    struct Ring { float a = 0, b = 0, c = 0, y1 = 0, y2 = 0; void set (double sr, float hz, float width) { const float t = 1.0f / (float) sr, r = std::exp (-kPi * width * t); c = -r * r; b = 2.0f * r * std::cos (kTau * hz * t); a = 1.0f - b - c; } float run (float x) { const float y = a * x + b * y1 + c * y2; y2 = y1; y1 = y; return y; } };
    Ring ring[6]; Filter hiss, bright; float nose = 0; double sr = 44100;
    void reset() { for (auto& r : ring) r = {}; hiss.reset(); bright.reset(); }
    void set (const float* f, const float* b, float small, float hissHz, float hissQ, float noseNow)
    {
        const float top = (float) sr * 0.42f; for (int k = 0; k < 3; ++k) ring[k].set (sr, std::min (top, f[k] * small), b[k] * std::sqrt (small)); ring[3].set (sr, std::min (top, 3400.0f * small), 260.0f); ring[4].set (sr, std::min (top, 4300.0f * small), 330.0f); ring[5].set (sr, std::min (top, 5600.0f * small), 520.0f);
        hiss.set (sr, std::min (top, hissHz * std::sqrt (small)), hissQ); bright.set (sr, std::min (top, 4200.0f * std::sqrt (small)), 0.6f); nose = noseNow;
    }
    float run (float voice, float noise, float hissLevel, float shine)
    {
        float y = voice; for (int k = 0; k < 6; ++k) y = ring[k].run (y);
        return y * (1.0f - 0.35f * nose) + bright.highpass (voice) * shine * (1.0f - 0.8f * nose) + hiss.bandpass (noise) * hissLevel;
    }
};
} // namespace msg::fx::speech
