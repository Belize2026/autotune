#pragma once
#include "fx/Spectrum.h"
#include "fx/Squash.h"

namespace msg::fx
{
// Makes a wide, thick vocal skinny: less low middle, a smaller throat, and a narrow place in the song.
// It never cuts the voice into pieces. It only turns frequencies up and down, about 90 times a second,
// so it stays clean on voices that already have autotune, doubles, harmonies or echo on them.
class Ezempic : public Engine
{
public:
    enum { dose, thick, small, narrow, clear, soft, keep, extra, match };
    static constexpr int kBands = 14, kPoints = 40;
    static float hzOf (int k) { return 90.0f * std::exp2 ((float) k * 0.5f); }         // 90 Hz to 8 kHz, for the picture
    static float pointHz (int k) { return 90.0f * std::exp2 ((float) k * 0.2f); }      // five points in every octave

    static const Info& info()
    {
        static const Info i {
            "Ezempic", "For voices that take up too much room. It finds the thick part by itself, slims it, and tucks in the sides. You still sound like you.",
            {
                { "dose", "Dose", "How skinny it gets. 60 is a normal dose.", 0, 100, 60, "%" },
                { "thick", "Slim the thick part", "Finds the heavy part of each word and turns it down.", 0, 100, 60 },
                { "small", "Smaller voice", "A smaller throat. The notes stay the same.", 0, 100, 45 },
                { "narrow", "Tuck in the sides", "Moves a wide vocal to the middle.", 0, 100, 85 },
                { "clear", "Clear words", "Brings the words forward, but only if they are dull.", 0, 100, 50 },
                { "soft", "Soft S", "Stops S and T sounds from getting sharp.", 0, 100, 40 },
                { "keep", "Keep some weight", "Stops it from getting too thin.", 0, 100, 20 },
                { "extra", "Side effects", "May cause sparkles and a tiny second voice.", 0, 100, 0 },
                onOff ("match", "Same loudness", "Keeps it as loud as before, so you can hear the real difference.", true),
            },
            {
                { "Normal Dose", "Start here.", {} },
                { "Wide To Skinny", "For a voice that fills the whole room.", { { "dose", 75 }, { "thick", 75 }, { "narrow", 90 } } },
                { "Hyperpop Skinny", "Tiny, bright and sharp.", { { "dose", 85 }, { "thick", 80 }, { "small", 60 }, { "clear", 80 }, { "narrow", 80 }, { "keep", 0 } } },
                { "Just The Thick Part", "Only the heavy part goes.", { { "small", 0 }, { "narrow", 0 }, { "clear", 0 }, { "thick", 80 } } },
                { "Just The Sides", "Only makes it narrow.", { { "thick", 0 }, { "small", 0 }, { "clear", 0 }, { "soft", 0 }, { "narrow", 100 } } },
                { "Maximum Dose", "Please ask a producer first.", { { "dose", 100 }, { "thick", 100 }, { "small", 85 }, { "narrow", 100 }, { "clear", 80 }, { "keep", 0 } } },
                { "Side Effects", "Sparkles. Nobody knows why.", { { "extra", 70 }, { "small", 40 } } },
                { "Before The Autotune", "Use this with Ezempic boost in MSG. The boost makes the throat smaller.", { { "dose", 70 }, { "thick", 50 }, { "narrow", 95 }, { "small", 0 } } },
            }, { "Controls" }, false, 0, 206 };
        return i;
    }

    // What the scales say about a sound. 0 is a feather and 100 is a wardrobe.
    static float weightOf (const std::array<float, kBands>& e, float sides)
    {
        float low = 0, high = 0; for (int k = 0; k < kBands; ++k) (hzOf (k) < 900.0f ? low : high) += e[(size_t) k]; if (low + high < 1.0e-9f) return 0;
        return juce::jlimit (0.0f, 100.0f, juce::jmap (10.0f * std::log10 ((low + 1.0e-9f) / (high + 1.0e-9f)), -9.0f, 18.0f, 0.0f, 80.0f) + 40.0f * std::min (0.5f, sides));
    }

    void prepare (double rate) override
    {
        box.prepare (rate, 4); const auto bins = (size_t) box.size / 2 + 1; const float per = (float) rate / (float) box.size; hopSeconds = (float) box.hop / (float) rate;
        sum.assign (bins + 1, 0.0f); where.resize (bins); gain.assign (bins, 1.0f); sideGain.assign (bins, 1.0f);
        for (size_t b = 0; b < bins; ++b) where[b] = juce::jlimit (0.0f, (float) kPoints - 1.001f, 5.0f * std::log2 (std::max (1.0f, (float) b * per) / 90.0f));
        for (int k = 0; k < kPoints; ++k)
        {
            const float f = pointHz (k), half = std::max (85.0f, 0.15f * f); from[k] = juce::jlimit (1, (int) bins - 1, juce::roundToInt ((f - half) / per)); to[k] = juce::jlimit (from[k] + 1, (int) bins, juce::roundToInt ((f + half) / per) + 1); usable[k] = f < (float) rate * 0.45f; aim[k] = slimVoice (f);
        }
        for (auto* a : { &level, &cut, &lift, &throat, &tame }) a->fill (0.0f);
        fresh = true; loudest = 1.0e-7f; energyL = energyR = energyBoth = 0; lean = 0; leftSide = true; pick = 1; dry[0].prepare (box.size + 64); dry[1].prepare (box.size + 64); fair.prepare (rate); up.prepare (rate, 30.0f); upHp.reset(); twinkle = 0; for (int k = 0; k < 2; ++k) for (int c = 0; c < 2; ++c) { earHp[k][c].reset(); earTop[k][c].reset(); earHp[k][c].set (rate, 100.0f, 0.7f); earTop[k][c].set (rate, 1500.0f, 0.7f); }
    }
    int latency() const override { return sr > 100000.0 ? 8192 : sr > 50000.0 ? 4096 : 2048; }

    void process (float* l, float* r, int n, const float* v, const Transport&) override
    {
        float dl[kChunk], dr[kChunk]; for (int i = 0; i < n; ++i) { dry[0].push (l[i]); dry[1].push (r[i]); dl[i] = dry[0].at (latency()); dr[i] = dry[1].at (latency()); }
        box.process (l, r, n, [&] (SpectrumBox::Bins& a, SpectrumBox::Bins& b) { slim (a, b, v); });
        const float on = std::min (1.0f, v[dose] / 8.0f), ex = v[extra] / 100.0f * std::min (1.0f, v[dose] / 60.0f); upHp.set (sr, 2500.0f, 0.7f);
        for (int i = 0; i < n; ++i)
        {
            float x = l[i], y = r[i]; if (ex > 0.001f) { twinkle = wrap1 (twinkle + 7.3 / sr); const float z = ex * upHp.highpass (up.process (0.5f * (x + y), 2.0f)) * (0.8f + 0.6f * std::sin (kTau * (float) twinkle)); x += z; y += z; }
            const float g = fair.process (heard (0, dl[i], dr[i]), heard (1, x, y), v[match] > 0.5f, 5.0f); l[i] = lerp (dl[i], softCeiling (x * g), on); r[i] = lerp (dr[i], softCeiling (y * g), on);
        }
    }

    std::atomic<float> before { 0 }, after { 0 }, shownSides { 0 }, shownSidesOut { 0 }, thickHz { 0 }, thickCut { 0 }; std::array<std::atomic<float>, kBands> shownIn {}, shownOut {};
    std::unique_ptr<juce::Component> createExtra (FxProcessor&) override { return std::make_unique<Scales> (*this); }

private:
    // The balance of a slim, clear lead vocal, in dB for each third of an octave.
    static float slimVoice (float hz)
    {
        static const float f[] { 90, 160, 250, 400, 630, 1000, 1600, 2500, 4000, 6300, 10000, 16000 }, d[] { -24, -15, -9.5f, -8, -7.5f, -9, -9.5f, -10, -10.5f, -12.5f, -16, -24 };
        if (hz <= f[0]) return d[0];
        for (int k = 1; k < 12; ++k) if (hz <= f[k]) return d[k - 1] + (d[k] - d[k - 1]) * std::log (hz / f[k - 1]) / std::log (f[k] / f[k - 1]);
        return d[11];
    }
    static float hill (float hz, float lo, float hi, float soft_) { return clamp01 (1.0f + std::log2 (hz / lo) / soft_) * clamp01 (1.0f + std::log2 (hi / hz) / soft_); }
    static float levelDb (float p) { return 10.0f * std::log10 (p + 1.0e-13f); }
    float ease (float ms) const { return 1.0f - std::exp (-hopSeconds * 1000.0f / ms); }
    static float readAt (const std::array<float, kPoints>& a, float x) { x = juce::jlimit (0.0f, (float) kPoints - 1.001f, x); const auto k = (size_t) x; return lerp (a[k], a[k + 1], x - (float) k); }

    // How loud it is to an ear: bright sound counts for more and deep sound for less. Otherwise a slimmer voice comes out louder and sharper.
    float heard (int k, float x, float y)
    {
        const float a = 0.5f * (x + y), b = 0.5f * (x - y), p = earHp[k][0].highpass (a), q = earHp[k][1].highpass (b), u = p + 0.6f * earTop[k][0].highpass (p), w = q + 0.6f * earTop[k][1].highpass (q); return u * u + w * w;
    }

    void slim (SpectrumBox::Bins& l, SpectrumBox::Bins& r, const float* v)
    {
        const float d = v[dose] / 60.0f, stay = 1.0f - 0.6f * v[keep] / 100.0f, th = v[thick] / 60.0f * d * stay, sm = std::min (1.0f, v[small] / 100.0f * d), na = v[narrow] / 100.0f * std::min (1.0f, d * 1.3f), cl = v[clear] / 50.0f * d, so = v[soft] / 40.0f * std::min (1.2f, d); const size_t bins = l.size();
        // How loud each part of the voice is now.
        float el = 0, er = 0, both = 0; sum[0] = 0; for (size_t b = 0; b < bins; ++b) { const float pl = std::norm (l[b]), pr = std::norm (r[b]); sum[b + 1] = sum[b] + pl + pr; el += pl; er += pr; both += (l[b] * std::conj (r[b])).real(); }
        const float total = el + er; loudest = std::max (total, loudest * (1.0f - ease (4000.0f))); const bool singing = total > 1.0e-5f * (float) box.size && total > loudest * 0.0006f;
        std::array<float, kPoints> now {}; for (size_t k = 0; k < kPoints; ++k) now[k] = usable[k] ? levelDb (std::max (0.0f, sum[(size_t) to[k]] - sum[(size_t) from[k]]) / (float) (to[k] - from[k]) * pointHz ((int) k) / (total + 1.0e-12f)) : -60.0f;
        if (singing)
        {
            // S sounds and breaths have no low part. They must not be treated as a dull voice.
            const float low = sum[(size_t) to[18]] - sum[0], high = sum[bins] - sum[(size_t) from[27]], voiced = clamp01 ((levelDb (low) - levelDb (high) + 2.0f) / 10.0f);
            const float follow = fresh ? 1.0f : ease (lerp (400.0f, 90.0f, voiced)); for (size_t k = 0; k < kPoints; ++k) level[k] += (now[k] - level[k]) * follow;
            // Lay the slim voice over yours. What sticks out in the low middle is the thick part.
            float off = 0, all = 0; for (size_t k = 0; k < kPoints; ++k) { const float w = hill (pointHz ((int) k), 250.0f, 4000.0f, 0.8f); off += w * (level[k] - aim[k]); all += w; } off /= all;
            float worst = 0, worstHz = 0; const float quick = fresh ? 1.0f : ease (45.0f), calmly = fresh ? 1.0f : ease (120.0f);
            for (size_t k = 0; k < kPoints; ++k)
            {
                const float hz = pointHz ((int) k), over = level[k] - aim[k] - off, belly = hill (hz, 210.0f, 760.0f, 0.75f), face = hill (hz, 3600.0f, 9000.0f, 0.6f), chest = clamp01 (0.5f + std::log2 (190.0f / hz)), nose = hill (hz, 950.0f, 2600.0f, 0.5f), top = hill (hz, 4500.0f, 14000.0f, 0.5f);
                const float want = -std::min (15.0f, th * (belly * (7.5f + std::max (0.0f, over + 1.0f) * 1.0f) + chest * 8.0f)); cut[k] += (want - cut[k]) * calmly; if (-cut[k] > worst) { worst = -cut[k]; worstHz = hz; }
                lift[k] += (voiced * std::min (3.0f, cl * face * (0.5f + 0.25f * std::max (0.0f, -over))) - th * nose * (2.0f + 0.5f * std::max (0.0f, over)) - lift[k]) * calmly;
                // S sounds: the top compared with your normal voice, not with the S itself.
                const float hiss = now[k] - aim[k] + levelDb (total) - levelDb (loudest) - 5.5f; tame[k] += (-std::min (10.0f, so * top * std::max (0.0f, hiss) * 0.6f) - (1.0f - voiced) * std::min (1.0f, so) * std::max (0.0f, gainToDb (fair.make)) - tame[k]) * (fresh ? 1.0f : ease (12.0f));
            }
            // Narrow is not the same as sharp. With everything added up, the edge of the voice may only come up a little.
            const float ceiling_ = std::max (0.0f, 1.0f + 1.5f * std::min (1.0f, cl * 0.6f) - std::max (0.0f, gainToDb (fair.make)));
            // A smaller throat: the same outline, moved a little higher. Only the loudness of each part changes, so nothing can break.
            const float move = 5.0f * std::log2 (1.0f + 0.26f * sm); for (size_t k = 0; k < kPoints; ++k) { const float hz = pointHz ((int) k), w = voiced * hill (hz, 320.0f, 5000.0f, 0.7f); throat[k] += (w * juce::jlimit (-7.0f, lerp (7.0f, 2.5f, clamp01 (std::log2 (hz / 1700.0f))), readAt (level, (float) k - move) - level[k]) - throat[k]) * quick; const float edge = clamp01 (2.0f * std::log2 (hz / 2100.0f)), most = lerp (20.0f, ceiling_, edge), up_ = lift[k] + throat[k]; if (up_ > most) throat[k] -= up_ - most; }
            const float slow = fresh ? 1.0f : ease (1200.0f); energyL += (el - energyL) * slow; energyR += (er - energyR) * slow; energyBoth += (both - energyBoth) * slow; fresh = false; thickHz = worstHz; thickCut = worst;
        }
        // If left and right are two different voices, adding them makes holes. So then one of them becomes the middle.
        const float same = energyBoth / (0.5f * (energyL + energyR) + 1.0e-9f), want = clamp01 ((0.85f - same) / 0.55f); lean += (want - lean) * ease (400.0f); if (leftSide ? energyR > energyL * 2.0f : energyL > energyR * 2.0f) leftSide = ! leftSide; pick += ((leftSide ? 1.0f : -1.0f) - pick) * ease (300.0f);
        const float a = 0.5f * (1.0f + lean * pick), c = 1.0f - a, power = a * a * energyL + c * c * energyR + 2.0f * a * c * energyBoth, fill = juce::jlimit (0.7f, 2.0f, std::sqrt ((0.5f * (energyL + energyR) + 1.0e-9f) / (power + 1.0e-9f)));
        float mids = 0, sides = 0, midsOut = 0, sidesOut = 0;
        for (size_t b = 0; b < bins; ++b)
        {
            const float x = where[b], g = dbToGain (readAt (cut, x) + readAt (lift, x) + readAt (throat, x) + readAt (tame, x));
            // The very top may stay a little wide, so the voice does not sound like an old radio.
            const float w = 1.0f - na * (x > 26.0f ? 0.8f : 1.0f); const auto one = (a * l[b] + c * r[b]) * lerp (1.0f, fill, 1.0f - w), oldMid = 0.5f * (l[b] + r[b]), oldSide = 0.5f * (l[b] - r[b]), m = lerpC (one, oldMid, w) * g, s = oldSide * w * g; mids += std::norm (oldMid); sides += std::norm (oldSide); midsOut += std::norm (m); sidesOut += std::norm (s); l[b] = m + s; r[b] = m - s;
        }
        // For the picture.
        const float show = ease (300.0f), size = 1.0f / ((float) box.size * 90.0f); std::array<float, kBands> eIn {}, eOut {}; for (int k = 0; k < kBands; ++k) { const float x = (float) k * 2.5f, p = std::pow (10.0f, 0.1f * readAt (now, x)) * total * size, q = p * std::pow (10.0f, 0.1f * (readAt (cut, x) + readAt (lift, x) + readAt (throat, x))); const auto u = (size_t) k; eIn[u] = shownIn[u] + (p - shownIn[u]) * show; eOut[u] = shownOut[u] + (q - shownOut[u]) * show; shownIn[u] = eIn[u]; shownOut[u] = eOut[u]; }
        if (singing) { const float sIn = std::sqrt (sides / (sides + mids + 1.0e-9f)), sOut = std::sqrt (sidesOut / (sidesOut + midsOut + 1.0e-9f)); shownSides = shownSides + (sIn - shownSides) * show; shownSidesOut = shownSidesOut + (sOut - shownSidesOut) * show; before = weightOf (eIn, shownSides); after = weightOf (eOut, shownSidesOut); }
    }
    static std::complex<float> lerpC (std::complex<float> x, std::complex<float> y, float t) { return x + (y - x) * t; }

    // A picture of your voice from the front, on the scales. Low sounds are the feet and high sounds are the head.
    class Scales : public juce::Component, private juce::Timer
    {
    public:
        explicit Scales (Ezempic& e) : engine (e) { follow (1.0f); startTimerHz (30); }
        void paint (juce::Graphics& g) override
        {
            auto r = getLocalBounds().toFloat().withTrimmedRight (4.0f); const auto a = r.removeFromLeft (std::floor (r.getWidth() * 0.52f)).reduced (1.5f); r.removeFromLeft (10.0f); const auto b = r.reduced (1.5f);
            g.setColour (colours::soft); g.fillRoundedRectangle (a, 12); g.setColour (colours::ink); g.drawRoundedRectangle (a, 12, 2.5f); { juce::Graphics::ScopedSaveState save (g); g.reduceClipRegion (a.reduced (2).toNearestInt()); figure (g, a, wasIn, sideIn, colours::teal.withAlpha (0.4f), false); figure (g, a, wasOut, sideOut, colours::pink, true); }
            g.setColour (colours::ink); g.setFont (font (13.0f, true)); g.drawText ("Pale: before. Pink: now.", a.reduced (12, 7), juce::Justification::topLeft); g.drawText ("high", a.reduced (12, 24), juce::Justification::topRight); g.drawText ("low", a.reduced (12, 8), juce::Justification::bottomRight);
            g.setColour (colours::yellow); g.fillRoundedRectangle (b, 12); g.setColour (colours::ink); g.drawRoundedRectangle (b, 12, 2.5f); auto c = b.reduced (14, 10); g.setFont (font (14.0f, true)); g.drawText ("Weight of the sound", c.removeFromTop (18), juce::Justification::left); auto nums = c.removeFromTop (58); g.setFont (font (46.0f, true)); g.drawText (juce::String (juce::roundToInt (kgIn)), nums.removeFromLeft (nums.getWidth() * 0.4f), juce::Justification::centred);
            { const float y = nums.getCentreY(); juce::Path p; p.addArrow ({ nums.getX() + 2, y, nums.getX() + 34, y }, 5.0f, 16.0f, 13.0f); g.fillPath (p); nums.removeFromLeft (38); } g.setColour (colours::pink.darker (0.4f)); g.drawText (juce::String (juce::roundToInt (kgOut)), nums, juce::Justification::centred); g.setColour (colours::ink); g.setFont (font (13.5f)); g.drawFittedText ("0 is a feather. 100 is a wardrobe.", c.removeFromTop (24).toNearestInt(), juce::Justification::centredLeft, 1, 1.0f);
            c.removeFromTop (6); g.setFont (font (14.0f, true)); g.drawFittedText (cutNow < 0.5f ? juce::String ("Press play. It finds the thick part by itself.") : "Thickest at " + juce::String (juce::roundToInt (hzNow / 10.0f) * 10) + " Hz. Now " + juce::String (juce::roundToInt (cutNow)) + " dB slimmer.", c.toNearestInt(), juce::Justification::topLeft, 3, 1.0f);
        }
    private:
        void figure (juce::Graphics& g, juce::Rectangle<float> a, const std::array<float, kBands>& e, float wide, juce::Colour fill, bool line)
        {
            const float mid = a.getCentreX(), most = a.getWidth() * 0.36f; juce::Path p; std::array<juce::Point<float>, kBands> q; for (int k = 0; k < kBands; ++k) q[(size_t) k] = { 7.0f + most * e[(size_t) k] * (0.75f + 0.6f * wide), juce::jmap ((float) k, 0.0f, (float) kBands - 1.0f, a.getBottom() + 4.0f, a.getY() + 38.0f) };
            p.startNewSubPath (mid + q[0].x, q[0].y); for (int k = 1; k < kBands; ++k) { const auto u = q[(size_t) k - 1], w = q[(size_t) k]; const float h = 0.5f * (u.y + w.y); p.cubicTo (mid + u.x, h, mid + w.x, h, mid + w.x, w.y); } p.quadraticTo (mid, a.getY() + 27.0f, mid - q[kBands - 1].x, q[kBands - 1].y); for (int k = kBands - 1; k > 0; --k) { const auto u = q[(size_t) k], w = q[(size_t) k - 1]; const float h = 0.5f * (u.y + w.y); p.cubicTo (mid - u.x, h, mid - w.x, h, mid - w.x, w.y); } p.closeSubPath();
            g.setColour (fill); g.fillPath (p); if (line) { g.setColour (colours::ink); g.strokePath (p, juce::PathStrokeType (2.5f)); }
        }
        void timerCallback() override { follow (calm::on() ? 0.04f : 0.16f); }
        void follow (float s)
        {
            float most = 1.0e-6f; for (auto& e : engine.shownIn) most = std::max (most, e.load()); auto size = [most] (float e) { return clamp01 (1.0f + levelDb (e / most) / 24.0f); }; for (size_t k = 0; k < kBands; ++k) { wasIn[k] += (size (engine.shownIn[k].load()) - wasIn[k]) * s; wasOut[k] += (size (engine.shownOut[k].load()) - wasOut[k]) * s; } sideIn += (engine.shownSides.load() - sideIn) * s; sideOut += (engine.shownSidesOut.load() - sideOut) * s; kgIn += (engine.before.load() - kgIn) * s; kgOut += (engine.after.load() - kgOut) * s;
            hzNow = engine.thickHz.load(); cutNow = engine.thickCut.load();
            if (! calm::on() || ++tick % 4 == 0) repaint();
        }
        Ezempic& engine; float hzNow = 0, cutNow = 0; std::array<float, kBands> wasIn {}, wasOut {}; float sideIn = 0, sideOut = 0, kgIn = 0, kgOut = 0; int tick = 0;
    };

    SpectrumBox box; Delay dry[2]; Fair fair; QuickShifter up; Filter upHp, earHp[2][2], earTop[2][2]; std::vector<float> sum, where, gain, sideGain; int from[kPoints] {}, to[kPoints] {}; bool usable[kPoints] {}; float aim[kPoints] {}; std::array<float, kPoints> level {}, cut {}, lift {}, throat {}, tame {};
    float hopSeconds = 0.011f, loudest = 0, energyL = 0, energyR = 0, energyBoth = 0, lean = 0, pick = 1; bool fresh = true, leftSide = true; double twinkle = 0;
};
} // namespace msg::fx
