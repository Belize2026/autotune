#pragma once
#include "fx/More.h"

namespace msg::fx
{
// Slow coloured blobs. Each blob lights up a part of the sound and carries it around.
class LavaLamp : public Engine
{
public:
    enum { amount, heat, blobs, size, deep, trail, melt, glow };
    static const Info& info()
    {
        static const Info i {
            "Lava Lamp", "Slow blobs float up and down in your sound. Something is always moving, and nothing is in a hurry.",
            {
                { "amount", "Lava", "How much of the sound is in the lamp.", 0, 100, 60, "%" },
                { "heat", "Heat", "A hot lamp moves faster.", 0, 100, 30 },
                { "blobs", "Blobs", "How many there are.", 1, 6, 4 },
                { "size", "Blob size", "Big is soft. Small whistles.", 0, 100, 55 },
                { "deep", "Where they float", "Left is low and dark. Right is high and airy.", 0, 100, 50 },
                { "trail", "Trails", "Each blob leaves an echo behind.", 0, 100, 35 },
                { "melt", "Melting", "The notes go soft and bend.", 0, 100, 20 },
                { "glow", "Lamp on", "Turns the blobs up.", 0, 100, 50 },
            },
            {
                { "Pink Lamp", "Slow and dreamy.", {} },
                { "Hot Lamp", "Bubbles fast.", { { "heat", 85 }, { "amount", 80 }, { "size", 35 } } },
                { "Deep Sleep", "Low and slow.", { { "deep", 12 }, { "heat", 10 }, { "trail", 60 } } },
                { "Whistling Blobs", "Tiny and sharp.", { { "size", 5 }, { "blobs", 6 }, { "amount", 90 }, { "deep", 65 } } },
                { "Melted Crayon", "Everything bends.", { { "melt", 95 }, { "amount", 85 }, { "trail", 50 } } },
                { "Just A Little Light", "Something moves in the corner.", { { "amount", 30 }, { "blobs", 2 } } },
            }, { "Controls" }, false, 0 };
        return i;
    }
    static constexpr int kBlobs = 6;
    void prepare (double rate) override { for (auto& b : blob) { for (int c = 0; c < 2; ++c) b.f[c].reset(); b.d.prepare ((int) (rate * 0.75)); b.back = 0; b.ago = 0; } clock = 0; first = true; }
    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        const float a = v[amount] / 100.0f, q = 1.1f + 13.0f * std::pow (1.0f - v[size] / 100.0f, 2.2f), tr = v[trail] / 100.0f, me = v[melt] / 100.0f, lift = dbToGain (14.0f * v[glow] / 100.0f - 3.0f) * std::sqrt (q) * 0.62f; const double speed = 0.03 * std::pow (40.0, v[heat] / 100.0);
        // The lamp follows the song position, so it looks and sounds the same every time.
        if (t.playing) clock = t.seconds; else clock += n / sr; float outL[kChunk] {}, outR[kChunk] {};
        for (int k = 0; k < kBlobs; ++k)
        {
            auto& b = blob[k]; const float w = clamp01 (v[blobs] - (float) k); const double x = clock * speed * (0.7 + 0.13 * k) + 3.7 * k; const float up = drift (x, k), side = drift (x * 0.73 + 5.0, k + 20) * 2.0f - 1.0f, hz = 110.0f * std::exp2 (2.6f * v[deep] / 100.0f + 4.2f * up); shownUp[(size_t) k] = up; shownSide[(size_t) k] = side; shownOn[(size_t) k] = w; if (w <= 0.0f) continue;
            for (int c = 0; c < 2; ++c) b.f[c].set (sr, hz, q);
            const float to = (float) sr * (0.004f + 0.012f * me * (0.5f + 0.5f * std::sin ((float) std::fmod (x * 9.0, (double) kTau)))), echo = (float) sr * (0.11f + 0.07f * (float) k);
            if (first) b.ago = to;
            const float gl = std::min (1.0f, 1.0f - side), gr = std::min (1.0f, 1.0f + side);
            for (int i = 0; i < n; ++i) { const float m = 0.5f * (b.f[0].bandpass (l[i]) + b.f[1].bandpass (r[i])); b.ago += (to - b.ago) * 0.0006f; b.d.push (m + 0.62f * tr * b.back); b.back = std::tanh (b.d.read (echo)); const float y = lift * w * (b.d.read (std::max (2.0f, b.ago)) + 0.8f * tr * b.back); outL[i] += y * gl; outR[i] += y * gr; }
        }
        first = false; for (int i = 0; i < n; ++i) { l[i] = lerp (l[i], softCeiling (0.35f * l[i] + outL[i]), a); r[i] = lerp (r[i], softCeiling (0.35f * r[i] + outR[i]), a); }
    }
    bool draw (juce::Graphics& g, juce::Rectangle<float> r) override
    {
        const auto b = r.withSizeKeepingCentre (std::min (r.getWidth(), 150.0f), r.getHeight()); juce::Path glass; glass.startNewSubPath (b.getX() + 42, b.getY() + 8); glass.lineTo (b.getRight() - 42, b.getY() + 8); glass.lineTo (b.getRight() - 14, b.getBottom() - 18); glass.lineTo (b.getX() + 14, b.getBottom() - 18); glass.closeSubPath(); glass = glass.createPathWithRoundedCorners (12.0f); g.setColour (colours::tealLt); g.fillPath (glass);
        { juce::Graphics::ScopedSaveState save (g); g.reduceClipRegion (glass); g.setColour (colours::pink); g.fillEllipse (b.getX() + 10, b.getBottom() - 34, b.getWidth() - 20, 34); for (int k = 0; k < kBlobs; ++k) if (const float w = shownOn[(size_t) k].load(); w > 0) { const float s = (20.0f + 5.0f * (float) (k % 3)) * w; const juce::Point<float> c (b.getCentreX() + 34.0f * shownSide[(size_t) k].load(), juce::jmap (shownUp[(size_t) k].load(), b.getBottom() - 34.0f, b.getY() + 24.0f)); g.setColour (k % 2 ? colours::pink : colours::pink.interpolatedWith (colours::yellow, 0.45f)); g.fillEllipse (juce::Rectangle<float> (s, s * 1.25f).withCentre (c)); } }
        g.setColour (colours::ink); g.strokePath (glass, juce::PathStrokeType (3.0f)); g.fillRoundedRectangle (b.getCentreX() - 34, b.getY(), 68, 12, 5); g.fillRoundedRectangle (b.getCentreX() - 56, b.getBottom() - 20, 112, 18, 6); return true;
    }
private:
    static float dice (juce::int64 k, int lane) { auto x = (juce::uint32) k * 2654435761u + (juce::uint32) lane * 40503u + 17u; x ^= x >> 15; x *= 2246822519u; x ^= x >> 13; x *= 3266489917u; x ^= x >> 16; return (float) (x >> 8) / 16777216.0f; }
    static float drift (double x, int lane) { const auto k = (juce::int64) std::floor (x); const float f = (float) (x - (double) k); return lerp (dice (k, lane), dice (k + 1, lane), f * f * (3.0f - 2.0f * f)); }
    struct Blob { Filter f[2]; Delay d; float back = 0, ago = 0; }; Blob blob[kBlobs]; double clock = 0; bool first = true; std::array<std::atomic<float>, kBlobs> shownUp {}, shownSide {}, shownOn {};
};
} // namespace msg::fx
