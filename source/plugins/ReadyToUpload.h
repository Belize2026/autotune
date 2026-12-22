#pragma once
#include "fx/More.h"
#include "msg/AutoEQ.h"

namespace msg::fx
{
// The highest point of the wave, also between the samples. Streaming sites measure it like this.
struct TruePeak
{
    static constexpr int kTaps = 24, kSteps = 4;
    static const std::array<std::array<float, kTaps>, kSteps>& table() { static const auto t = [] { std::array<std::array<float, kTaps>, kSteps> o {}; for (size_t s = 0; s < kSteps; ++s) { double sum = 0; std::array<double, kTaps> h {}; for (size_t k = 0; k < kTaps; ++k) { const double x = (double) k - (kTaps / 2 - 1) - (double) s / kSteps, w = 0.5 + 0.5 * std::cos (juce::MathConstants<double>::pi * x / (kTaps / 2 + 0.5)); h[k] = (std::abs (x) < 1.0e-9 ? 1.0 : std::sin (juce::MathConstants<double>::pi * x) / (juce::MathConstants<double>::pi * x)) * w; sum += h[k]; } for (size_t k = 0; k < kTaps; ++k) o[s][k] = (float) (h[k] / sum); } return o; }(); return t; }
    static constexpr int late() { return kTaps / 2; }
    void reset() { mem.fill (0); at = 0; }
    float process (float x)     // the peak around the sample that came in late() samples ago
    {
        mem[(size_t) at] = mem[(size_t) (at + kTaps)] = x; at = (at + 1) % kTaps; const float* z = mem.data() + at; float m = 0; for (auto& h : table()) { float s = 0; for (int k = 0; k < kTaps; ++k) s += z[k] * h[(size_t) k]; m = std::max (m, std::abs (s)); } return m;
    }
    std::array<float, kTaps * 2> mem {}; int at = 0;
};
// Turns down just before every peak, so nothing goes over, not even between the samples.
class PeakGuard
{
public:
    void prepare (double rate, float limitDb) { top = msg::dbToGain (limitDb); look = juce::jlimit (32, 1024, (int) (rate * 0.002)); for (auto& d : wait) d.prepare (latency()); for (auto& p : peak) p.reset(); lows.assign ((size_t) look + 2, { 0, 1.0f }); head = tail = 0; line.assign ((size_t) look, 1.0f); at = 0; sum = look; count = 0; slow = 1; up = 1.0f - (float) std::exp (-1.0 / (rate * 0.09)); }
    int latency() const { return look + TruePeak::late(); }
    void process (float& l, float& r)
    {
        const float m = std::max (peak[0].process (l), peak[1].process (r)), need = m > top ? top / m : 1.0f; const int cap = (int) lows.size(); auto step = [cap] (int k) { return (k + 1) % cap; };
        while (tail != head && lows[(size_t) ((tail + cap - 1) % cap)].second >= need) tail = (tail + cap - 1) % cap;
        lows[(size_t) tail] = { count, need }; tail = step (tail); while (lows[(size_t) head].first <= count - look - 1) head = step (head);
        ++count; const float low = lows[(size_t) head].second; slow = low < slow ? low : slow + (low - slow) * up; sum += slow - line[(size_t) at]; line[(size_t) at] = slow; at = (at + 1) % look; if (at == 0) { sum = 0; for (float q : line) sum += q; }
        const float g = (float) (sum / look); l = juce::jlimit (-top, top, wait[0].process (l) * g); r = juce::jlimit (-top, top, wait[1].process (r) * g);
    }
private:
    TruePeak peak[2]; msg::FixedDelay wait[2]; std::vector<std::pair<juce::int64, float>> lows; std::vector<float> line; int look = 96, head = 0, tail = 0, at = 0; juce::int64 count = 0; double sum = 0; float top = 0.89f, slow = 1, up = 0.001f;
};

// Checks a finished song before the world hears it.
class ReadyToUpload : public Engine
{
public:
    enum { push, safe, hearAs };

    static const Info& info()
    {
        static const Info i {
            "Ready To Upload", "Put this at the end of your master and play your whole song once. It checks everything and tells you if the song is ready.",
            {
                { "push", "Louder", "Pushes the whole song. Watch the list while you turn it.", 0, 12, 0, "dB" },
                onOff ("safe", "Safe peaks", "Stops the song from going over -1 dB, so MP3 files do not crackle.", true),
                choice ("hearas", "Hear it on", "Plays your song as loud as that place will. It never changes your export.", { "My speakers", "Spotify", "YouTube", "Apple Music", "A phone" }, 0),
            },
            {
                { "Just Check", "Only keeps the peaks safe.", {} },
                { "Only Look", "Changes nothing at all.", { { "safe", 0 } } },
                { "A Bit Louder", "3 dB more.", { { "push", 3 } } },
                { "Hyperpop Loud", "6 dB more. For songs that are meant to hurt a little.", { { "push", 6 } } },
            }, { "Controls" }, false, 0, 352, 0, false };
        return i;
    }
    void prepare (double rate) override { limit.prepare (rate, -1.1f); for (auto& d : wait) d.prepare (limit.latency()); for (auto& p : peaks) p.reset(); meter.prepare (rate); clear(); was = false; blend = -1; level = 1; small[0].set (rate, 320); small[1].set (rate, 9000); }
    int latency() const override { return limit.latency(); }
    void clear() { meter.reset(); top = 0; clips = 0; run = 0; heard = 0; silence = 0; begun = false; mono = stereo = low = lowSide = 0; lowM.reset(); lowS.reset(); loud = -70; }
    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        if (again.exchange (false) || (t.playing && ! was && t.ppq < 8.0)) clear();
        was = t.playing; const float g = dbToGain (v[push]), want = v[safe] > 0.5f ? 1.0f : 0.0f;
        if (blend < 0) blend = want;
        lowM.set (sr, 120); lowS.set (sr, 120);
        for (int i = 0; i < n; ++i) { float a = l[i] * g, b = r[i] * g; const float x = wait[0].process (a), y = wait[1].process (b); limit.process (a, b); blend += (want - blend) * 0.002f; l[i] = lerp (x, a, blend); r[i] = lerp (y, b, blend); }
        for (int i = 0; i < n; ++i) { const float m = std::max (peaks[0].process (l[i]), peaks[1].process (r[i])); if (t.playing) top = std::max (top, m); }
        if (t.playing) for (int i = 0; i < n; ++i)
        {
            meter.process (l[i], r[i]); const float m = std::max (std::abs (l[i]), std::abs (r[i])); if (! begun) { if (m > 0.003f) begun = true; else ++silence; } ++heard; run = m >= 0.9995f ? run + 1 : 0; if (run == 3) ++clips;
            const float mid = 0.5f * (l[i] + r[i]), s = 0.5f * (l[i] - r[i]); mono += mid * mid; stereo += 0.5 * (l[i] * l[i] + r[i] * r[i]); const float lm = lowM.lowpass (mid), ls = lowS.lowpass (s); low += lm * lm; lowSide += ls * ls;
        }
        loud = meter.integrated.load (std::memory_order_relaxed); publish(); if (exporting) return;
        // Only for your ears.
        const int as = (int) v[hearAs]; float goal = 1; if (loud > -60) { const float d = target (as) - loud, room = -1.0f - gainToDb (std::max (0.01f, top)); if (as == 1) goal = dbToGain (d < 0 ? d : std::min (d, std::max (0.0f, room))); if (as == 2) goal = dbToGain (std::min (0.0f, d)); if (as == 3) goal = dbToGain (d < 0 ? d : std::min (d, std::max (0.0f, room))); }
        for (int i = 0; i < n; ++i) { level += (goal - level) * 0.0005f; l[i] *= level; r[i] *= level; if (as == 4) { const float m = small[1].lowpass (small[0].highpass (0.5f * (l[i] + r[i]))) * 0.9f; l[i] = r[i] = m; } }
    }
    static float target (int as) { return as == 3 ? -16.0f : -14.0f; }

    struct Row { juce::String name, value, advice; int light; };        // light 0: wait, 1: good, 2: look, 3: fix
    juce::Array<Row> rows() const
    {
        juce::Array<Row> o; const double sec = shownTime.load(); const float lu = shownLoud.load(), pk = shownPeak.load(); const bool ok = sec > 3 && lu > -60; auto add = [&] (const juce::String& n, const juce::String& v, const juce::String& a, int c) { o.add ({ n, ok ? v : juce::String ("..."), ok ? a : juce::String (n == "Loudness" ? "Play your song from the start." : ""), ok ? c : 0 }); };
        add ("Loudness", juce::String (lu, 1) + " LUFS", lu < -16 ? "Quiet. Turn up Louder until it says -14 or more." : lu > -5 ? "Extremely loud. It may sound flat. Try less." : lu > -9.5f ? "Very loud, normal for hyperpop." : "A good loudness.", lu < -16 || lu > -5 ? 2 : 1);
        add ("Peaks", juce::String (pk, 1) + " dB", pk > -0.05f ? "Too high. Turn on Safe peaks." : pk > -0.9f ? "A little high. Safe peaks fixes it." : "Safe for every website.", pk > -0.05f ? 3 : pk > -0.9f ? 2 : 1);
        add ("Broken bits", juce::String (shownClips.load()), shownClips.load() > 0 ? "The wave is cut flat in places. Turn your master down before this plugin." : "None. Clean.", shownClips.load() > 20 ? 3 : shownClips.load() > 0 ? 2 : 1);
        const float st = shownSilence.load(); add ("Silence at the start", juce::String (st, 1) + " s", st > 1.5f ? "People skip quickly. Cut some silence." : "Starts quickly.", st > 1.5f ? 2 : 1);
        const float mo = shownMono.load(); add ("On a phone", mo > -1.5f ? "Fine" : juce::String (mo, 1) + " dB", mo > -4.5f ? "Works in mono." : "Parts disappear in mono. Make wide sounds less wide.", mo > -4.5f ? 1 : mo > -8 ? 2 : 3);
        const float lw = shownLow.load(); add ("Bass", lw < 0.12f ? "In the middle" : "Wide", lw < 0.12f ? "Strong on every speaker." : "Put your bass in the middle, or clubs lose it.", lw < 0.12f ? 1 : 2);
        add ("Length", juce::String ((int) sec / 60) + ":" + juce::String ((int) sec % 60).paddedLeft ('0', 2), sec < 31 ? "Spotify only pays for plays over 30 seconds. Play it all." : "Long enough.", sec < 31 ? 2 : 1); return o;
    }
    juce::String places() const { const float lu = shownLoud.load(); if (lu < -60) return {}; auto one = [&] (const char* n, float to) { const float d = to - lu; return juce::String (n) + (d < -0.5f ? " turns it down " + juce::String (juce::roundToInt (-d)) + " dB.  " : " leaves it alone.  "); }; return one ("Spotify", -14) + one ("YouTube", -14) + one ("Apple Music", -16) + "SoundCloud leaves it alone."; }
    std::unique_ptr<juce::Component> createExtra (FxProcessor&) override { return std::make_unique<Panel> (*this); }
    std::atomic<bool> again { false }; std::atomic<float> shownLoud { -70 }, shownPeak { -90 }, shownSilence { 0 }, shownMono { 0 }, shownLow { 0 }; std::atomic<int> shownClips { 0 }; std::atomic<double> shownTime { 0 };
private:
    void publish() { shownLoud.store (loud, std::memory_order_relaxed); shownPeak.store (gainToDb (std::max (1.0e-5f, top)), std::memory_order_relaxed); shownClips.store (clips, std::memory_order_relaxed); shownSilence.store ((float) ((double) silence / sr), std::memory_order_relaxed); shownTime.store ((double) heard / sr, std::memory_order_relaxed); shownMono.store ((float) (10.0 * std::log10 (std::max (1.0e-9, mono) / std::max (1.0e-9, stereo))), std::memory_order_relaxed); shownLow.store ((float) (lowSide / std::max (1.0e-9, low + lowSide)), std::memory_order_relaxed); }
    class Panel : public juce::Component, private juce::Timer
    {
    public:
        explicit Panel (ReadyToUpload& e) : engine (e) { redo.setTooltip ("Forgets everything. Then play your song from the start."); redo.onClick = [this] { engine.again = true; }; addAndMakeVisible (redo); startTimerHz (8); }
        void resized() override { redo.setBounds (getWidth() - 146, 10, 126, 30); }
        void paint (juce::Graphics& g) override
        {
            const auto rows = engine.rows(); int worst = 1; for (auto& q : rows) { if (q.light == 0) worst = 0; if (worst > 0) worst = std::max (worst, q.light); } const auto b = getLocalBounds().toFloat().withTrimmedRight (4).reduced (1.5f); const juce::Colour lights[] = { colours::soft, colours::teal, colours::yellow, colours::pink }; g.setColour (colours::paper); g.fillRoundedRectangle (b, 14); auto headBox = b.withHeight (48); g.setColour (lights[worst]); g.fillRoundedRectangle (headBox, 14); g.fillRect (headBox.withTrimmedTop (20)); g.setColour (colours::ink); g.drawRoundedRectangle (b, 14, 2.5f); g.fillRect (b.getX(), 48.0f, b.getWidth(), 2.5f);
            g.setFont (font (22, true)); static const char* heads[] = { "Listening...", "Ready to upload!", "Almost ready. Look at the yellow lines.", "Not yet. Fix the pink lines." }; g.drawText (heads[worst], 18, 8, getWidth() - 180, 34, juce::Justification::left); float y = 58; for (auto& q : rows) { g.setColour (lights[q.light]); g.fillEllipse (18, y + 6, 18, 18); g.setColour (colours::ink); g.drawEllipse (18, y + 6, 18, 18, 2); g.setFont (font (15, true)); g.drawText (q.name, 48, (int) y, 150, 30, juce::Justification::left); g.drawText (q.value, 200, (int) y, 110, 30, juce::Justification::left); g.setFont (font (14)); g.drawFittedText (q.advice, 316, (int) y, getWidth() - 334, 30, juce::Justification::left, 2, 0.8f); y += 35; }
            g.setFont (font (13.5f, true)); g.drawFittedText (engine.places(), 18, (int) y + 4, getWidth() - 40, 32, juce::Justification::left, 2, 0.8f);
        }
    private:
        void timerCallback() override { repaint(); }
        ReadyToUpload& engine; juce::TextButton redo { "Check again" };
    };
    PeakGuard limit; msg::FixedDelay wait[2]; TruePeak peaks[2]; msg::LoudnessMeter meter; Filter lowM, lowS, small[2]; float top = 0, loud = -70, blend = -1, level = 1; int clips = 0, run = 0; juce::int64 heard = 0, silence = 0; bool begun = false, was = false; double mono = 0, stereo = 0, low = 0, lowSide = 0;
};
} // namespace msg::fx
