#pragma once
#include "fx/Squash.h"

namespace msg::fx
{
// Makes a wide, thick vocal skinny: less low middle, a smaller throat, and a narrow place in the song.
class Ezempic : public Engine
{
public:
    enum { dose, thick, where, boxy, small, narrow, bones, keep, extra, match };
    static constexpr int kBands = 14, kFirstThick = 1;
    static float hzOf (int k) { return 90.0f * std::exp2 ((float) k * 0.5f); }      // 90 Hz to 8 kHz

    static const Info& info()
    {
        static const Info i {
            "Ezempic", "For voices that take up too much room. It slims the thick part, tucks in the sides and makes the voice smaller. You still sound like you.",
            {
                { "dose", "Dose", "How skinny it gets. Start low.", 0, 100, 50, "%" },
                { "thick", "Slim the thick part", "Takes weight away, most when there is too much.", 0, 100, 60 },
                { "where", "Where it is thick", "Weigh my voice finds this for you.", 120, 700, 260, "Hz" },
                { "boxy", "Less boxy", "Takes away the sound of a cardboard box.", 0, 100, 35 },
                { "small", "Smaller voice", "A smaller throat. The notes stay the same.", 0, 100, 25 },
                { "narrow", "Tuck in the sides", "Moves a wide vocal to the middle.", 0, 100, 65 },
                { "bones", "Show the bones", "Clear, sharp words.", 0, 100, 40 },
                { "keep", "Keep some weight", "Stops it from getting too thin.", 0, 100, 25 },
                { "extra", "Side effects", "May cause sparkles and a tiny second voice.", 0, 100, 0 },
                onOff ("match", "Same loudness", "Keeps it as loud as before, so you can hear the real difference.", true),
            },
            {
                { "First Dose", "A little slimmer.", {} },
                { "Wide To Skinny", "For a voice that fills the whole room.", { { "dose", 75 }, { "thick", 75 }, { "narrow", 90 }, { "bones", 50 } } },
                { "Hyperpop Skinny", "Tiny, bright and sharp.", { { "dose", 85 }, { "small", 65 }, { "bones", 75 }, { "narrow", 80 }, { "keep", 5 } } },
                { "Just The Low Part", "Only the thick part goes.", { { "small", 0 }, { "narrow", 0 }, { "bones", 10 }, { "thick", 80 } } },
                { "Just The Sides", "Only makes it narrow.", { { "thick", 0 }, { "boxy", 0 }, { "small", 0 }, { "bones", 0 }, { "narrow", 100 }, { "dose", 100 } } },
                { "Maximum Dose", "Please ask a producer first.", { { "dose", 100 }, { "thick", 100 }, { "boxy", 70 }, { "small", 85 }, { "narrow", 100 }, { "bones", 85 }, { "keep", 0 } } },
                { "Side Effects", "Sparkles. Nobody knows why.", { { "extra", 80 }, { "dose", 70 }, { "small", 45 } } },
                { "Before The Autotune", "Use this with Ezempic boost in MSG. The boost makes the throat smaller.", { { "dose", 75 }, { "thick", 75 }, { "narrow", 95 }, { "small", 0 }, { "bones", 30 } } },
            }, { "Controls" }, false, 0, 206 };
        return i;
    }

    // What the scales say about a sound. 0 is a feather and 100 is a wardrobe.
    static float weightOf (const std::array<float, kBands>& e, float sides)
    {
        float low = 0, high = 0; for (int k = 0; k < kBands; ++k) (hzOf (k) < 750.0f ? low : high) += e[(size_t) k]; if (low + high < 1.0e-9f) return 0;
        return juce::jlimit (0.0f, 100.0f, juce::jmap (gainToDb (std::sqrt ((low + 1.0e-9f) / (high + 1.0e-9f))), -9.0f, 21.0f, 0.0f, 80.0f) + 40.0f * std::min (0.5f, sides));
    }

    void prepare (double rate) override
    {
        pitch.prepare (rate, 70.0f, 700.0f); delay = (int) (rate * 0.008); mid.prepare ((int) (rate * 0.1)); side.prepare (delay + 64); period = rate / 200.0; next = 0; now = 0; for (auto& q : grains) q.on = false; fair.prepare (rate); up.prepare (rate, 30.0f); mids = midsOut = 0;
        for (int k = 0; k < kBands; ++k) { in[k].set (rate, hzOf (k), 1.6f); out[k].set (rate, hzOf (k), 1.6f); in[k].reset(); out[k].reset(); eIn[(size_t) k] = eOut[(size_t) k] = 0; heavy[(size_t) k] = 0; } for (auto* q : { &fat, &box, &lowEnd, &bone, &air, &fatEar, &allEar, &upHp }) q->reset(); fatNow.setup (rate, 12.0f, 160.0f); fatNow.reset(); allNow.setup (rate, 12.0f, 160.0f); allNow.reset(); cut = 0; sides = sidesOut = 0; twinkle = 0;
    }
    int latency() const override { return (int) (sr * 0.008); }

    void process (float* l, float* r, int n, const float* v, const Transport&) override
    {
        const float d = v[dose] / 50.0f, th = std::min (1.4f, v[thick] / 100.0f * d), bo = std::min (1.4f, v[boxy] / 100.0f * d), sm = std::min (1.0f, v[small] / 100.0f * d * 0.75f), na = v[narrow] / 100.0f * std::min (1.0f, d), bn = std::min (1.3f, v[bones] / 100.0f * d), ke = v[keep] / 100.0f, ex = v[extra] / 100.0f * std::min (1.0f, d), on = std::min (1.0f, d * 8.0f), hz = v[where], ratio = 1.0f + 0.34f * sm, small_ = std::min (1.0f, sm * 25.0f), lean = 1.0f - 0.55f * ke;
        fat.set (sr, hz, 0.75f); fatEar.set (sr, hz, 0.8f); allEar.set (sr, 1800.0f, 0.3f); box.set (sr, 560.0f, 1.2f); lowEnd.set (sr, 60.0f + 70.0f * th * lean, 0.7f); bone.set (sr, 3300.0f, 0.6f); air.set (sr, 9000.0f, 0.6f); upHp.set (sr, 2500.0f, 0.7f); const float boxGain = dbToGain (-8.0f * bo * lean), boneGain = dbToGain (6.5f * bn), airGain = dbToGain (4.0f * bn) - 1.0f, slow = glideFor (sr, 300.0);
        for (int i = 0; i < n; ++i)
        {
            const float m = 0.5f * (l[i] + r[i]), s = 0.5f * (l[i] - r[i]); mid.push (m); side.push (s); if (pitch.push (m) && pitch.voiced) period = juce::jlimit (sr / 900.0, sr / 75.0, sr / (double) pitch.hz); const float plain = mid.at (delay), wide = side.at (delay);
            // The throat: short pieces, two waves long, played a bit faster but at the same note.
            float tiny = plain; if (small_ > 0.001f) tiny = grain (ratio); else next = now; ++now; float x = lerp (plain, tiny, small_);
            // The thick part goes down more when it is too loud for the rest of the voice.
            const float f = fatNow.process (std::abs (fatEar.bandpass (x))), a = allNow.process (std::abs (allEar.bandpass (x))), much = clamp01 ((gainToDb (f + 1.0e-6f) - gainToDb (a + 1.0e-6f) + 9.0f) / 16.0f), want = -15.0f * th * lean * (0.35f + 0.65f * much); cut += (want - cut) * 0.004f;
            float y = fat.bell (x, dbToGain (cut)); y = box.bell (y, boxGain); if (th > 0.001f) y = lerp (y, lowEnd.highpass (y), std::min (1.0f, th * 3.0f)); y = bone.bell (y, boneGain); y += airGain * air.highpass (y);
            if (ex > 0.001f) { twinkle = wrap1 (twinkle + 7.3 / sr); const float z = upHp.highpass (up.process (y, 2.0f)); y += ex * z * (0.8f + 0.6f * std::sin (kTau * (float) twinkle)); }
            const float t = wide * (1.0f - na), dl = plain + wide, dr = plain - wide, wl = y + t, wr = y - t, g = fair.process (0.5f * (dl * dl + dr * dr), 0.5f * (wl * wl + wr * wr), v[match] > 0.5f); l[i] = lerp (dl, softCeiling (wl * g), on); r[i] = lerp (dr, softCeiling (wr * g), on);
            const float o = 0.5f * (l[i] + r[i]); for (int k = 0; k < kBands; ++k) { const float p = in[k].bandpass (plain), q = out[k].bandpass (o); eIn[(size_t) k] += (p * p - eIn[(size_t) k]) * slow; eOut[(size_t) k] += (q * q - eOut[(size_t) k]) * slow; } const float ts = 0.5f * (l[i] - r[i]); sides += (wide * wide - sides) * slow; sidesOut += (ts * ts - sidesOut) * slow; mids += (plain * plain - mids) * slow; midsOut += (o * o - midsOut) * slow;
        }
        const float sIn = std::sqrt (sides / (sides + mids + 1.0e-9f)), sOut = std::sqrt (sidesOut / (sidesOut + midsOut + 1.0e-9f)); for (size_t k = 0; k < kBands; ++k) { shownIn[k] = eIn[k]; shownOut[k] = eOut[k]; } shownSides = sIn; shownSidesOut = sOut; before = weightOf (eIn, sIn); after = weightOf (eOut, sOut);
        // On the scales: it only counts the moments when you sing.
        if (weighing.load (std::memory_order_acquire) == 1) { float sum = 0; for (float q : eIn) sum += q; if (sum > 2.0e-6f) { for (size_t k = 0; k < kBands; ++k) heavy[k] += eIn[k] * (double) n; heavySide += (double) sIn * n; heard += (double) n / sr; progress = (float) std::min (1.0, heard / kSeconds); if (heard >= kSeconds) weighing.store (2, std::memory_order_release); } }
    }

    static constexpr double kSeconds = 8.0;
    void startWeighing() { if (weighing.load() == 1) return; heavy.fill (0); heavySide = 0; heard = 0; progress = 0; weighing.store (1, std::memory_order_release); }
    struct Advice { float thick, where, boxy, narrow; };
    // Compares your voice with ordinary recorded voices (measured with the same bands).
    Advice advice() const
    {
        static const float slim[kBands] { -18, -16, -12, -10, -9, -8, -8, -10, -11.5f, -13.5f, -16, -20, -23, -26 }; std::array<float, kBands> e {}; double all = 0; for (double q : heavy) all += q; all = std::max (all, 1.0e-12); for (size_t k = 0; k < kBands; ++k) e[k] = 10.0f * (float) std::log10 (heavy[k] / all + 1.0e-7) - slim[k];
        float rest = 0; for (size_t k = 7; k < 12; ++k) rest += e[k] / 5.0f; size_t best = kFirstThick; for (size_t k = kFirstThick; k <= 5; ++k) if (e[k] > e[best]) best = k; float sum = 0, at = 0; for (size_t k = kFirstThick; k <= 5; ++k) { const float w = std::pow (10.0f, (e[k] - e[best]) / 6.0f); sum += w; at += w * (float) k; }
        const float over = e[best] - rest; return { juce::jlimit (15.0f, 100.0f, 30.0f + over * 5.0f), juce::jlimit (120.0f, 700.0f, hzOf (0) * std::exp2 (0.5f * at / sum)), juce::jlimit (10.0f, 90.0f, 30.0f + (e[5] - rest) * 5.0f), juce::jlimit (0.0f, 100.0f, 15.0f + 180.0f * (float) (heavySide / std::max (1.0, heard * sr))) };
    }
    std::atomic<int> weighing { 0 }; std::atomic<float> progress { 0 }, before { 0 }, after { 0 }, shownSides { 0 }, shownSidesOut { 0 }; std::array<std::atomic<float>, kBands> shownIn {}, shownOut {};
    std::unique_ptr<juce::Component> createExtra (FxProcessor& p) override { return std::make_unique<Scales> (*this, p); }

private:
    struct Piece { juce::int64 start = 0; int length = 100; bool on = false; };
    float grain (float ratio)
    {
        if (now >= next) { for (auto& q : grains) if (! q.on) { q.on = true; q.start = now; q.length = std::max (8, (int) std::lround (2.0 * period)); break; } next = now + std::max ((juce::int64) 1, (juce::int64) std::llround (period)); }
        float o = 0, all = 0; for (auto& q : grains) { if (! q.on) continue; const auto p = (int) (now - q.start); if (p >= q.length) { q.on = false; continue; } const float w = 0.5f - 0.5f * std::cos (kTau * (float) p / (float) q.length), half = 0.5f * (float) q.length; const float ago = (float) delay - ((float) p - half) * (ratio - 1.0f); all += w; o += w * mid.read (std::max (1.0f, ago)); }
        return all > 0.3f ? o / all : o;
    }

    // A picture of your voice from the front, on the scales. Low sounds are the feet and high sounds are the head.
    class Scales : public juce::Component, private juce::Timer
    {
    public:
        Scales (Ezempic& e, FxProcessor& p) : engine (e), proc (p) { addAndMakeVisible (go); go.setTooltip ("Press play, sing for 8 seconds, and it sets the knobs for your voice."); go.onClick = [this] { engine.startWeighing(); said = {}; }; follow (1.0f); startTimerHz (30); }
        void resized() override { auto r = getLocalBounds().withTrimmedRight (4); r.removeFromLeft (r.getWidth() * 52 / 100 + 10); go.setBounds (r.removeFromBottom (44).reduced (14, 0).translated (0, -12)); }
        void paint (juce::Graphics& g) override
        {
            auto r = getLocalBounds().toFloat().withTrimmedRight (4.0f); const auto a = r.removeFromLeft (std::floor (r.getWidth() * 0.52f)).reduced (1.5f); r.removeFromLeft (10.0f); const auto b = r.reduced (1.5f);
            g.setColour (colours::soft); g.fillRoundedRectangle (a, 12); g.setColour (colours::ink); g.drawRoundedRectangle (a, 12, 2.5f); { juce::Graphics::ScopedSaveState save (g); g.reduceClipRegion (a.reduced (2).toNearestInt()); figure (g, a, wasIn, sideIn, colours::teal.withAlpha (0.4f), false); figure (g, a, wasOut, sideOut, colours::pink, true); }
            g.setColour (colours::ink); g.setFont (font (13.0f, true)); g.drawText ("Pale: before. Pink: now.", a.reduced (12, 7), juce::Justification::topLeft); g.drawText ("high", a.reduced (12, 24), juce::Justification::topRight); g.drawText ("low", a.reduced (12, 8), juce::Justification::bottomRight);
            g.setColour (colours::yellow); g.fillRoundedRectangle (b, 12); g.setColour (colours::ink); g.drawRoundedRectangle (b, 12, 2.5f); auto c = b.reduced (14, 10); g.setFont (font (14.0f, true)); g.drawText ("Weight of the sound", c.removeFromTop (18), juce::Justification::left); auto nums = c.removeFromTop (58); g.setFont (font (46.0f, true)); g.drawText (juce::String (juce::roundToInt (kgIn)), nums.removeFromLeft (nums.getWidth() * 0.4f), juce::Justification::centred);
            { const float y = nums.getCentreY(); juce::Path p; p.addArrow ({ nums.getX() + 2, y, nums.getX() + 34, y }, 5.0f, 16.0f, 13.0f); g.fillPath (p); nums.removeFromLeft (38); } g.setColour (colours::pink.darker (0.4f)); g.drawText (juce::String (juce::roundToInt (kgOut)), nums, juce::Justification::centred); g.setColour (colours::ink); g.setFont (font (13.5f)); const bool busy = engine.weighing.load() == 1;
            c.removeFromBottom (48); if (busy) { const auto q = c.removeFromTop (18).reduced (0, 2); g.setColour (colours::paper); g.fillRoundedRectangle (q, 7); g.setColour (colours::teal); g.fillRoundedRectangle (q.withWidth (std::max (14.0f, q.getWidth() * engine.progress.load())), 7); g.setColour (colours::ink); g.drawRoundedRectangle (q, 7, 2); } g.drawFittedText (busy ? "Listening. Press play and sing." : said.isNotEmpty() ? said : "0 is a feather. 100 is a wardrobe.", c.toNearestInt(), juce::Justification::centredLeft, 3, 1.0f);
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
            auto size = [] (float e) { return clamp01 ((10.0f * std::log10 (e + 1.0e-9f) + 62.0f) / 46.0f); }; for (size_t k = 0; k < kBands; ++k) { wasIn[k] += (size (engine.shownIn[k].load()) - wasIn[k]) * s; wasOut[k] += (size (engine.shownOut[k].load()) - wasOut[k]) * s; } sideIn += (engine.shownSides.load() - sideIn) * s; sideOut += (engine.shownSidesOut.load() - sideOut) * s; kgIn += (engine.before.load() - kgIn) * s; kgOut += (engine.after.load() - kgOut) * s;
            const int state = engine.weighing.load (std::memory_order_acquire); go.setButtonText (state == 1 ? "Weighing..." : "Weigh my voice");
            if (state == 2) { const auto a = engine.advice(); engine.weighing = 0; setControl (proc, "thick", a.thick); setControl (proc, "where", a.where); setControl (proc, "boxy", a.boxy); setControl (proc, "narrow", a.narrow); said = "Done. Your voice is thickest at " + juce::String (juce::roundToInt (a.where)) + " Hz. The knobs are set. Now turn Dose."; }
            if (! calm::on() || ++tick % 4 == 0) repaint();
        }
        Ezempic& engine; FxProcessor& proc; juce::TextButton go { "Weigh my voice" }; juce::String said; std::array<float, kBands> wasIn {}, wasOut {}; float sideIn = 0, sideOut = 0, kgIn = 0, kgOut = 0; int tick = 0;
    };

    VoicePitch pitch; Delay mid, side; Piece grains[6]; juce::int64 now = 0, next = 0; double period = 200, twinkle = 0; int delay = 400; Filter fat, box, lowEnd, bone, air, fatEar, allEar, upHp, in[kBands], out[kBands]; Envelope fatNow, allNow; QuickShifter up; Fair fair; float cut = 0, sides = 0, sidesOut = 0, mids = 0, midsOut = 0; std::array<float, kBands> eIn {}, eOut {}; std::array<double, kBands> heavy {}; double heavySide = 0, heard = 0;
};
} // namespace msg::fx
