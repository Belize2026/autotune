#pragma once
#include "fx/Tools.h"
#include "master/MasterParams.h"
#include "msg/Theme.h"

namespace msg::fx
{
// Listens to your song and says in plain words what to fix. It does not change the sound.
class MixBuddy : public Engine
{
public:
    enum { goal, genre, listen };

    static const Info& info()
    {
        static const std::vector<const char*> genres = [] { std::vector<const char*> g; for (auto& x : msg::master::kGenres) g.push_back (x.name); return g; }();
        static const Info i {
            "Mix Buddy", "Listens to your song and tells you what to fix, in plain words. It never changes your sound. Put it last on your master.",
            {
                { "goal", "Loudness goal", "How loud you want the song, in LUFS. Hyperpop is about -7 to -8.", -16, -5, -8 },
                choice ("genre", "Genre", "What your song should sound like. The tips compare your song with this genre.", genres, 1),
                choice ("listen", "Listen to", "Hear only one part of your mix, to find problems. Set it back to Everything when you are done.",
                        { "Everything", "Only the bass", "Only the middle", "Only the top", "Phone speaker", "In mono", "Only the sides" }, 0),
            },
            {
                { "Hyperpop", "Loud and bright.", {} },
                { "Scenecore", "Bright and thick.", { { "genre", 2 }, { "goal", -8 } } },
                { "Ravecore", "Very loud with a big low end.", { { "genre", 3 }, { "goal", -6 } } },
                { "Trap and Rap", "Big 808 and clear voice.", { { "genre", 5 }, { "goal", -8 } } },
                { "Streaming Safe", "Quieter, with more punch.", { { "genre", 0 }, { "goal", -13 } } },
            }, { "Controls" }, false, 0, 372, 0, false };
        return i;
    }

    void prepare (double rate) override
    {
        order = rate > 100000.0 ? 14 : rate > 50000.0 ? 13 : 12;
        fft = std::make_unique<juce::dsp::FFT> (order);
        size = 1 << order;
        ring.assign ((size_t) size, 0.0f); work.assign ((size_t) size * 2, 0.0f);
        pos = 0; count = 0;
        // The standard loudness filter: a small lift on top and a cut at the bottom.
        for (int c = 0; c < 2; ++c)
        {
            // (ITU-R BS.1770, worked out for any sample rate.)
            double t = std::tan (3.14159265358979 * 1681.974450955533 / rate), q = 0.7071752369554196;
            const double vh = std::pow (10.0, 3.999843853973347 / 20.0), vb = std::pow (vh, 0.4996667741545416);
            const juce::IIRCoefficients a (vh + vb * t / q + t * t, 2.0 * (t * t - vh), vh - vb * t / q + t * t, 1.0 + t / q + t * t, 2.0 * (t * t - 1.0), 1.0 - t / q + t * t);
            t = std::tan (3.14159265358979 * 38.13547087602444 / rate); q = 0.5003270373238773;
            const double n0 = 1.0 + t / q + t * t;
            const juce::IIRCoefficients b (n0, -2.0 * n0, n0, n0, 2.0 * (t * t - 1.0), 1.0 - t / q + t * t);
            shelf[c].setCoefficients (a); cut[c].setCoefficients (b); shelf[c].reset(); cut[c].reset();
            for (auto& f : solo[c]) f.reset();
        }
        blockPower = 0.0; blockN = 0; powers.fill (0.0); powerAt = 0; sum = 0.0; sumN = 0;
        smooth.fill (0.0f); heard = 0; ll = rr = lr = 0.0f; peakHold = 0.0f;
        loudness.store (-100.0f); average.store (-100.0f); peak.store (-100.0f); same.store (1.0f); ready.store (false);
    }

    void process (float* l, float* r, int n, const float* v, const Transport&) override
    {
        if (reset.exchange (false)) { sum = 0.0; sumN = 0; peakHold = 0.0f; heard = 0; smooth.fill (0.0f); ready.store (false); average.store (-100.0f); peak.store (-100.0f); }
        for (int i = 0; i < n; ++i)
        {
            const float a = cut[0].processSingleSampleRaw (shelf[0].processSingleSampleRaw (l[i]));
            const float b = cut[1].processSingleSampleRaw (shelf[1].processSingleSampleRaw (r[i]));
            blockPower += a * a + b * b;
            if (++blockN >= (int) (sr * 0.1))
            {
                powers[(size_t) powerAt] = blockPower / blockN;
                powerAt = (powerAt + 1) % (int) powers.size();
                double p = 0.0;
                for (double x : powers) p += x;
                const double now = -0.691 + 10.0 * std::log10 (p / (double) powers.size() + 1.0e-12);
                loudness.store ((float) now);
                if (now > -45.0) { sum += p / (double) powers.size(); ++sumN; average.store ((float) (-0.691 + 10.0 * std::log10 (sum / sumN + 1.0e-12))); }
                blockPower = 0.0; blockN = 0;
            }
            peakHold = std::max (peakHold, std::max (std::abs (l[i]), std::abs (r[i])));
            ll += (l[i] * l[i] - ll) * 0.00002f; rr += (r[i] * r[i] - rr) * 0.00002f; lr += (l[i] * r[i] - lr) * 0.00002f;
            ring[(size_t) pos] = 0.5f * (l[i] + r[i]);
            pos = (pos + 1) & (size - 1);
            if (++count >= size / 2) { count = 0; analyse(); }
        }
        peak.store (gainToDb (peakHold));
        same.store (ll + rr > 1.0e-8f ? 2.0f * lr / (ll + rr) : 1.0f);
        const int k = (int) v[listen];
        if (k == 0) return;
        float* io[2] = { l, r };
        for (int c = 0; c < 2; ++c)
        {
            auto& f = solo[c];
            f[0].set (sr, k == 1 ? 150.0f : k == 3 ? 5000.0f : k == 4 ? 350.0f : 200.0f); f[1].set (sr, k == 1 ? 150.0f : k == 3 ? 5000.0f : k == 4 ? 350.0f : 200.0f); f[2].set (sr, k == 4 ? 7000.0f : 5000.0f);
        }
        for (int i = 0; i < n; ++i)
        {
            const float m = 0.5f * (l[i] + r[i]), s = 0.5f * (l[i] - r[i]);
            if (k >= 4) { l[i] = k == 6 ? s : m; r[i] = k == 6 ? -s : m; }
            if (k <= 4)
                for (int c = 0; c < 2; ++c)
                {
                    float& x = io[c][i];
                    auto& f = solo[c];
                    x = k == 1 ? f[1].lowpass (f[0].lowpass (x)) : f[1].highpass (f[0].highpass (x));
                    if (k == 2 || k == 4) x = f[2].lowpass (x);
                }
        }
    }

    struct Tip { int level; juce::String text; };   // 0 good, 1 look at this, 2 fix this

    // The advice. Public so the tests can read it.
    std::vector<Tip> tips (float goalLufs, int genreIndex) const
    {
        std::vector<Tip> out;
        if (! ready.load()) return out;
        const auto& target = msg::master::kGenres[(size_t) genreIndex].target;
        static const char* areas[] = { "very deep bass (30 Hz)", "bass (60 Hz)", "low warmth (125 Hz)", "mud area (250 Hz)", "low middle (500 Hz)",
                                       "middle (1 kHz)", "presence (2 kHz)", "bite (4 kHz)", "sharp top (8 kHz)", "air (16 kHz)" };
        // Compare shapes, not loudness: line both curves up on their average first.
        float shift = 0.0f;
        std::array<float, 10> diff {};
        for (size_t b = 0; b < 10; ++b) { diff[b] = bands[b].load() - target[b]; if (b >= 1 && b <= 8) shift += diff[b] / 8.0f; }
        std::array<size_t, 10> order_ {};
        for (size_t b = 0; b < 10; ++b) { diff[b] -= shift; order_[b] = b; }
        std::sort (order_.begin(), order_.end(), [&] (size_t a, size_t b) { return std::abs (diff[a]) > std::abs (diff[b]); });
        int shown = 0;
        for (size_t b : order_)
        {
            const float d = diff[b];
            if (std::abs (d) < 4.0f || shown >= 2) break;
            ++shown;
            out.push_back ({ std::abs (d) > 8.0f ? 2 : 1, juce::String (d > 0.0f ? "Too much " : "Not enough ") + areas[b] + ". Try "
                             + (d > 0.0f ? "cutting" : "boosting") + " it by about " + juce::String (juce::jlimit (1, 6, juce::roundToInt (std::abs (d) * 0.5f))) + " dB." });
        }
        if (shown == 0) out.push_back ({ 0, "The balance of bass, middle and top fits this genre." });
        const float loud = average.load(), off = loud - goalLufs;
        if (off < -1.5f) out.push_back ({ off < -5.0f ? 2 : 1, "It is " + juce::String (juce::roundToInt (-off)) + " dB quieter than your goal. Turn up Loudness in Master Enhancer." });
        else if (off > 1.5f) out.push_back ({ 1, "It is " + juce::String (juce::roundToInt (off)) + " dB louder than your goal. Turn the master down a little." });
        else out.push_back ({ 0, "The loudness is right on your goal." });
        const float pk = peak.load(), s = same.load();
        if (pk > -0.1f) out.push_back ({ 2, "It is clipping. Put Master Enhancer last, or turn the master down." });
        if (s < 0.0f) out.push_back ({ 2, "Left and right cancel out. On a phone parts will vanish. Make wide sounds narrower." });
        else if (s < 0.3f) out.push_back ({ 1, "Very wide. Pick In mono and check nothing goes missing." });
        else if (s > 0.985f) out.push_back ({ 1, "Almost mono. Wide Eyes or doubles would open it up." });
        if (pk - loud < 6.0f && loud > -20.0f) out.push_back ({ 1, "Very squashed. If the drums feel weak, use less limiting." });
        std::stable_sort (out.begin(), out.end(), [] (auto& a, auto& b) { return a.level > b.level; });
        return out;
    }

    std::unique_ptr<juce::Component> createExtra (FxProcessor& p) override { return std::make_unique<Panel> (*this, p); }

    bool draw (juce::Graphics& g, juce::Rectangle<float> r) override
    {
        auto row = [&] (const juce::String& name, const juce::String& value)
        {
            auto line = r.removeFromTop (r.getHeight() > 60.0f ? 46.0f : r.getHeight());
            g.setColour (colours::ink);
            g.setFont (font (14.0f, true)); g.drawText (name, line, juce::Justification::centredLeft);
            g.setFont (font (22.0f, true)); g.drawText (value, line, juce::Justification::centredRight);
        };
        auto show = [] (float x, const char* unit) { return x < -90.0f ? juce::String ("-") : juce::String (x, 1) + unit; };
        row ("Loudness now", show (loudness.load(), ""));
        row ("Average so far", show (average.load(), ""));
        row ("Highest peak", show (peak.load(), " dB"));
        g.setFont (font (13.0f)); g.drawFittedText ("Play the loudest part of your song for 10 seconds.", r.toNearestInt(), juce::Justification::centredLeft, 2, 1.0f);
        return true;
    }

    std::atomic<float> loudness { -100.0f }, average { -100.0f }, peak { -100.0f }, same { 1.0f };
    std::array<std::atomic<float>, 10> bands {};
    std::atomic<bool> ready { false }, reset { false };

private:
    void analyse()
    {
        for (int i = 0; i < size; ++i)
            work[(size_t) i] = ring[(size_t) ((pos + i) & (size - 1))] * (0.5f - 0.5f * std::cos (kTau * (float) i / (float) size));
        std::fill (work.begin() + size, work.end(), 0.0f);
        fft->performFrequencyOnlyForwardTransform (work.data(), true);
        std::array<float, 10> now {};
        float total = 0.0f;
        for (size_t b = 0; b < 10; ++b)
        {
            const float lo = kBandHz[b] / 1.4142f, hi = kBandHz[b] * 1.4142f, per = (float) (sr / size);
            const int from = std::max (1, (int) std::ceil (lo / per)), to = std::min (size / 2, std::max (from + 1, (int) std::ceil (hi / per)));
            for (int k = from; k < to; ++k) now[b] += work[(size_t) k] * work[(size_t) k];
            total += now[b];
        }
        if (total / (float) size / (float) size < 1.0e-8f) return;    // ignore silence
        ++heard;
        const float blend = std::max (0.03f, 1.0f / (float) heard);
        for (size_t b = 0; b < 10; ++b) { smooth[b] += (now[b] - smooth[b]) * blend; bands[b].store (10.0f * std::log10 (smooth[b] / (smooth[5] + 1.0e-12f) + 1.0e-9f)); }
        if (heard * (size / 2) > sr * 3.0) ready.store (true);
    }

    class Panel : public juce::Component, private juce::Timer
    {
    public:
        Panel (MixBuddy& e, FxProcessor& p) : engine (e), proc (p)
        {
            again.onClick = [this] { engine.reset.store (true); };
            again.setTooltip ("Forget what it heard and listen again. Use this after you change something.");
            addAndMakeVisible (again);
            startTimerHz (4);
        }
        void resized() override { again.setBounds (getWidth() - 164, 14, 144, 34); }
        void paint (juce::Graphics& g) override
        {
            drawCard (g, getLocalBounds().toFloat());
            const int gi = juce::roundToInt (proc.apvts.getRawParameterValue ("genre")->load());
            const float goalLufs = proc.apvts.getRawParameterValue ("goal")->load();
            g.setColour (colours::ink);
            g.setFont (font (20.0f, true));
            g.drawText ("What to do next", 18, 14, 300, 30, juce::Justification::left);
            const auto list = engine.tips (goalLufs, gi);
            int y = 54;
            if (list.empty())
            {
                g.setFont (font (16.0f)); g.setColour (colours::mute);
                g.drawText ("Press play. I need about 3 seconds of music to listen to.", 18, y, getWidth() - 40, 28, juce::Justification::left);
            }
            for (size_t i = 0; i < std::min<size_t> (5, list.size()); ++i, y += 32)
            {
                g.setColour (list[i].level == 0 ? colours::teal : list[i].level == 1 ? colours::yellow : colours::pink);
                g.fillEllipse (18.0f, (float) y + 5.0f, 16.0f, 16.0f);
                g.setColour (colours::ink); g.drawEllipse (18.0f, (float) y + 5.0f, 16.0f, 16.0f, 2.0f);
                g.setFont (font (15.0f, list[i].level == 2));
                g.drawFittedText (list[i].text, 44, y, getWidth() - 66, 28, juce::Justification::centredLeft, 1, 0.8f);
            }
            // Your song (pink bars) next to the genre (black line).
            auto area = juce::Rectangle<float> (18.0f, 222.0f, (float) getWidth() - 42.0f, 116.0f);
            g.setColour (colours::soft); g.fillRoundedRectangle (area, 10.0f);
            static const char* names[] = { "30", "60", "125", "250", "500", "1k", "2k", "4k", "8k", "16k" };
            const auto& target = msg::master::kGenres[(size_t) gi].target;
            auto yFor = [&] (float db) { return area.getBottom() - area.getHeight() * juce::jlimit (0.02f, 1.0f, (db + 24.0f) / 42.0f); };
            const float w = area.getWidth() / 10.0f;
            juce::Path line;
            for (int b = 0; b < 10; ++b)
            {
                const float x = area.getX() + w * (float) b;
                if (engine.ready.load())
                {
                    const float top = yFor (engine.bands[(size_t) b].load());
                    g.setColour (colours::pink); g.fillRoundedRectangle (x + 6.0f, top, w - 12.0f, area.getBottom() - top, 5.0f);
                }
                const float ty = yFor (target[(size_t) b]);
                if (b == 0) line.startNewSubPath (x + w * 0.5f, ty); else line.lineTo (x + w * 0.5f, ty);
                g.setColour (colours::mute); g.setFont (font (12.0f));
                g.drawText (names[b], juce::Rectangle<float> (x, area.getBottom() + 1.0f, w, 16.0f), juce::Justification::centred);
            }
            g.setColour (colours::ink); g.strokePath (line, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved));
            g.setFont (font (12.5f, true));
            g.drawText ("Pink: your song. Black line: the genre.", area.withTrimmedLeft (10.0f).withHeight (20.0f), juce::Justification::right);
        }
    private:
        void timerCallback() override { repaint(); }
        MixBuddy& engine; FxProcessor& proc;
        juce::TextButton again { "Listen again" };
    };

    std::unique_ptr<juce::dsp::FFT> fft;
    std::vector<float> ring, work;
    int order = 12, size = 4096, pos = 0, count = 0, heard = 0, blockN = 0, powerAt = 0, sumN = 0;
    juce::IIRFilter shelf[2], cut[2];
    std::array<Filter, 3> solo[2];
    std::array<double, 30> powers {};
    double blockPower = 0.0, sum = 0.0;
    std::array<float, 10> smooth {};
    float ll = 0, rr = 0, lr = 0, peakHold = 0;
};
} // namespace msg::fx
