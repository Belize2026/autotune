#pragma once
#include "fx/Puller.h"

namespace msg::fx
{
// One knob pulls up to four strings, each in its own way.
class OneFinger : public Puller
{
public:
    enum { finger, climb, glide, here, s1, m1, s2, m2, s3, m3, s4, m4 };
    static const Info& info()
    {
        auto way = [] (const char* id, int start, int tab) { return choice (id, "It moves", "How this string follows your finger.", { "The same way", "The opposite way", "Early", "Late", "Up, then down" }, start, tab); };
        static const Info i {
            "One Finger", "One knob that moves four things at once. Automate this one knob and your whole song changes.",
            {
                { "finger", "Finger", "Move this one. Everything else follows.", 0, 100, 0, "%" },
                choice ("climb", "By itself", "It can climb by itself, and start again at every new part.", { "I move it", "Over 1 bar", "Over 2 bars", "Over 4 bars", "Over 8 bars", "Over 16 bars" }, 0),
                { "glide", "Slow finger", "Makes quick moves smooth.", 1, 3000, 30, "ms" },
                hereParam(),
                choice ("s1", "First string", "The colour you pick on the other plugin.", stringNames (true), 4), way ("m1", 0, 0),
                choice ("s2", "Second string", "A second colour.", stringNames (true), 5), way ("m2", 1, 0),
                choice ("s3", "Third string", "A third colour.", stringNames (true), 0, 1), way ("m3", 2, 1),
                choice ("s4", "Fourth string", "A fourth colour.", stringNames (true), 0, 1), way ("m4", 4, 1),
            },
            {
                { "One Knob", "You move it.", {} },
                { "Eight Bar Climb", "Rises to every new part.", { { "climb", 4 } } },
                { "Four Strings", "Everything moves in its own way.", { { "s3", 7 }, { "s4", 8 } } },
                { "Fast And Slow", "One early and one late.", { { "m1", 2 }, { "m2", 3 } } },
                { "Darker And Darker", "This track closes as you turn.", { { "here", 2 }, { "m1", 1 } } },
                { "Fade For Me", "Four bars of silence growing.", { { "here", 1 }, { "m1", 1 }, { "climb", 3 } } },
            }, { "Finger", "More strings" }, false, 0, 150 };
        return i;
    }
    static float bend (float x, int k) { switch (k) { case 1: return 1.0f - x; case 2: return 1.0f - (1.0f - x) * (1.0f - x) * (1.0f - x); case 3: return x * x * x; case 4: return 1.0f - std::abs (2.0f * x - 1.0f); default: return x; } }
    bool belongsToSong (const juce::String& id) const override { return id == "s1" || id == "s2" || id == "s3" || id == "s4"; }
    bool taken() const override { for (auto& g : grips) if (g.taken) return true; return false; }
    void prepare (double rate) override { Puller::prepare (rate); y = -1; }
    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        static const double lens[] = { 1, 4, 8, 16, 32, 64 }; const int c = (int) v[climb]; float to = v[finger] / 100.0f; if (c > 0) to = std::max (to, (float) wrap1 (t.ppq / lens[c]));
        if (y < 0 || to < y - 0.5f) y = to; else for (int i = 0; i < n; ++i) y += (to - y) * glideFor (sr, v[glide]);
        for (int k = 0; k < 4; ++k) { auto& g = grips[(size_t) k]; const int s = (int) v[s1 + 2 * k] - 1; bool twice = false; for (int q = 0; q < k; ++q) twice = twice || (int) v[s1 + 2 * q] - 1 == s; g.mine.kind = strings::live; g.pull (twice ? -1 : s, 4); g.say (bend (y, (int) v[m1 + 2 * k]), t.ppq, t.playing); }
        colour = std::max (0, (int) v[s1] - 1); moveHere (l, r, n, (int) v[here], bend (y, (int) v[m1]), 1.0f);
    }
    std::unique_ptr<juce::Component> createExtra (FxProcessor&) override { return std::make_unique<StringView> (*this); }
private:
    std::array<strings::Grip, 4> grips; float y = -1;
};
} // namespace msg::fx
