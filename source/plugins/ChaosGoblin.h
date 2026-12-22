#pragma once
#include "fx/Puller.h"

namespace msg::fx
{
// A goblin that plays with your knobs. Every goblin always makes the same trouble in the same song.
class ChaosGoblin : public Puller
{
public:
    enum { pull, string, style, speed, often, smooth, loop, goblin, here };
    static const Info& info()
    {
        static const Info i {
            "Chaos Goblin", "A goblin that turns your knobs when you do not look. It is random, but it does the same in your saved song.",
            {
                { "pull", "Trouble", "How far the goblin turns the knob.", 0, 100, 100, "%" },
                choice ("string", "String", "The colour you pick on the other plugin.", stringNames(), 2),
                choice ("style", "Goblin mood", "The way it moves.", { "Random steps", "Wanders about", "All or nothing", "Has a fit" }, 0),
                choice ("speed", "Speed", "How fast the goblin works.", { "2 bars", "1 bar", "1/2", "1/4", "1/8", "1/16", "1/32" }, 4),
                { "often", "How often", "Turn down for a lazy goblin.", 0, 100, 80 },
                { "smooth", "Smooth", "Left jumps. Right slides.", 0, 100, 0 },
                choice ("loop", "Starts again", "A loop is easier to dance to.", { "Never", "Every bar", "Every 2 bars", "Every 4 bars", "Every 8 bars" }, 2),
                { "goblin", "Which goblin", "Every number is a different goblin.", 1, 100, 13 },
                hereParam(),
            },
            {
                { "Busy Goblin", "Steps in 1/8.", {} },
                { "Sleepy Goblin", "Wanders slowly.", { { "style", 1 }, { "speed", 1 }, { "loop", 0 }, { "here", 2 } } },
                { "Light Switch Goblin", "On. Off. On. On.", { { "style", 2 }, { "speed", 5 }, { "loop", 1 }, { "here", 1 }, { "pull", 90 } } },
                { "Tantrum", "Quiet, then very much not.", { { "style", 3 }, { "speed", 6 }, { "often", 45 }, { "loop", 3 }, { "here", 2 } } },
                { "Left No Right", "Can not pick a side.", { { "speed", 5 }, { "smooth", 25 }, { "here", 3 } } },
                { "Slippery Goblin", "Slides between steps.", { { "smooth", 80 }, { "speed", 3 }, { "here", 2 } } },
            }, { "Controls" }, false, 0, 190 };
        return i;
    }
    bool belongsToSong (const juce::String& id) const override { return id == "string"; }
    bool taken() const override { return grip.taken; }
    void surprise (juce::Random&) override {}
    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        static const float lens[] = { 8, 4, 2, 1, 0.5f, 0.25f, 0.125f }, loops[] = { 0, 4, 8, 16, 32 }; static const strings::Kind kinds[] = { strings::steps, strings::wander, strings::jumps, strings::fits };
        auto& m = grip.mine; const float p = v[pull] / 100.0f; m.kind = kinds[(int) v[style]]; m.length = lens[(int) v[speed]]; m.often = v[often] / 100.0f; m.smooth = v[smooth] / 100.0f; m.loop = loops[(int) v[loop]]; m.seed = (juce::uint32) juce::roundToInt (v[goblin]); m.pull = p;
        colour = (int) v[string]; grip.pull ((int) v[string], 3); moveHere (l, r, n, (int) v[here], strings::valueAt (m, t.ppq + t.beatsPerSample * n, t.playing), p);
    }
    std::unique_ptr<juce::Component> createExtra (FxProcessor&) override { return std::make_unique<StringView> (*this); }
private:
    strings::Grip grip;
};
} // namespace msg::fx
