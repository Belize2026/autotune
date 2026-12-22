#pragma once
#include "fx/Tools.h"
#include "msg/Theme.h"

namespace msg::fx
{
// Risers, impacts, sirens and other sounds that join the parts of a song together.
class DropMaker : public Engine
{
public:
    enum { size, kind, when, bars, pitch, noise, dirt, wobble, wide, space };

    static const Info& info()
    {
        static const Info i {
            "Drop Maker", "Makes risers, impacts, sirens and sweeps that join the parts of your song. Click a key, or let it play by itself in time.",
            {
                { "size", "Epic", "How big and bright it is.", 0, 100, 65, "%" },
                choice ("kind", "Sound", "What it makes.", { "Riser", "Falling sweep", "Impact", "Siren", "Reverse cymbal", "Sub drop", "Laser", "Snare build", "Alarm", "Wind" }, 0),
                choice ("when", "When", "Play it with a key, or let it land by itself on the start of a section.",
                        { "When I play a key", "Into every 4 bars", "Into every 8 bars", "Into every 16 bars" }, 0),
                choice ("bars", "Length", "How long it lasts. Risers end exactly on time.", { "1 beat", "2 beats", "1 bar", "2 bars", "4 bars", "8 bars" }, 3),
                { "pitch", "Pitch", "Higher or lower.", -24, 24, 0, "st" },
                { "noise", "Tone or noise", "Left is a pure note, right is all rushing noise.", 0, 100, 50 },
                { "dirt", "Dirt", "Distortion, for rave and scene drops.", 0, 100, 20 },
                { "wobble", "Wobble", "Makes it shake, faster as it goes on.", 0, 100, 20 },
                { "wide", "Wide", "Spreads it left and right.", 0, 100, 75 },
                { "space", "Space", "A huge room behind it.", 0, 100, 35 },
            },
            {
                { "Big Riser", "Two bars up into the drop.", {} },
                { "Boom", "One huge hit for the first beat.", { { "kind", 2 }, { "size", 80 }, { "space", 60 }, { "dirt", 35 } } },
                { "Rave Siren", "The classic hands up siren.", { { "kind", 3 }, { "noise", 5 }, { "wobble", 60 }, { "dirt", 45 } } },
                { "Snare Roll", "Faster and faster, then the drop.", { { "kind", 7 }, { "bars", 3 }, { "noise", 65 }, { "dirt", 30 }, { "space", 20 } } },
                { "Suck In", "A reverse cymbal into the next part.", { { "kind", 4 }, { "bars", 2 }, { "noise", 90 } } },
                { "Floor Falls Out", "An 808 that falls for ever.", { { "kind", 5 }, { "bars", 2 }, { "dirt", 40 }, { "space", 10 }, { "wide", 0 } } },
                { "Pew Pew", "Small lasers for fills.", { { "kind", 6 }, { "bars", 1 }, { "wobble", 0 }, { "space", 25 } } },
                { "Red Alert", "An alarm for breakdowns.", { { "kind", 8 }, { "bars", 2 }, { "noise", 0 }, { "dirt", 35 } } },
                { "After the Drop", "Energy falling away.", { { "kind", 1 }, { "bars", 3 }, { "noise", 75 } } },
                { "Auto Riser", "Plays into every 8 bars by itself. Just press play.", { { "when", 2 }, { "bars", 3 } } },
            }, { "Controls" }, true, 0 };
        return i;
    }

    void prepare (double rate) override
    {
        for (int c = 0; c < 2; ++c) { for (auto& f : filt[c]) f.reset(); dc[c].reset(); for (int k = 0; k < 5; ++k) { room[c][k].prepare ((int) (rate * 0.16)); damp[c][k] = 0.0f; } }
        os.prepare(); on = begin = held = false; key = 60; counter = 0; vel = 1.0f; fade = 0.0f; rnd = {}; snare = 0.0f; p1 = p2 = p3 = sub = shake = 0.0; lastSection = -1;
        shownPos.store (0.0f);
    }
    int latency() const override { return os.latency(); }

    void noteOn (int note, float v) override { key = note; vel = 0.3f + 0.7f * v; begin = true; held = true; }
    void noteOff (int) override { held = false; }
    void allNotesOff() override { held = false; }

    void process (float* l, float* r, int n, const float* v, const Transport& t) override
    {
        static const double lengths[] = { 1, 2, 4, 8, 16, 32 }, sections[] = { 0, 16, 32, 64 };
        const int k = (int) v[kind], w = (int) v[when];
        const double beats = lengths[(int) v[bars]];
        if (begin) { begin = false; restart(); pos = 0.0; }
        if (w > 0)
        {
            // Sounds that build up finish on the section. Sounds that hit start on it.
            const double sec = sections[w], len = std::min (beats, sec);
            const double inSec = t.ppq - std::floor (t.ppq / sec) * sec;
            const auto which = (juce::int64) std::floor (t.ppq / sec);
            const bool build = isBuild (k);
            const double want = build ? inSec - (sec - len) : inSec;
            if (want >= 0.0 && want < len)
            {
                if (! on || lastSection != which) { restart(); key = 60; vel = 1.0f; lastSection = which; }
                pos = want;
            }
            else if (build) on = false;
            held = true;
        }
        const float epic = v[size] / 100.0f, nz = v[noise] / 100.0f, wideAmt = v[wide] / 100.0f, wob = v[wobble] / 100.0f;
        const float tune = std::exp2 ((v[pitch] + (float) (key - 60)) / 12.0f);
        for (int i = 0; i < n; ++i)
        {
            const float target = on && held ? 1.0f : 0.0f;
            fade += (target - fade) * (target > fade ? 0.02f : 0.0012f);
            float x[2] {};
            if (on || fade > 0.0002f)
            {
                const float p = (float) juce::jlimit (0.0, 1.0, pos / beats), sec = (float) (pos / t.beatsPerSample / sr);
                make (k, p, sec, epic, nz, wob, tune, (float) (pos), (float) beats, x);
                pos += t.beatsPerSample;
                if (pos >= beats && isBuild (k)) on = false;
                if (pos >= beats && ! isBuild (k)) { on = false; }
                // A tiny fade at the very end so it stops cleanly on the beat.
                const float endGap = (float) ((beats - pos) / t.beatsPerSample);
                const float g = juce::jlimit (0.0f, 1.0f, endGap / (float) (sr * 0.004)) * vel;
                x[0] *= g; x[1] *= g;
            }
            const float mid = 0.5f * (x[0] + x[1]), side = 0.5f * (x[0] - x[1]) * wideAmt * 1.6f;
            l[i] = (mid + side) * fade; r[i] = (mid - side) * fade;
        }
        shownPos.store (on ? (float) (pos / beats) : 0.0f, std::memory_order_relaxed); shownKind.store (k, std::memory_order_relaxed);
        const float drive = 1.0f + std::pow (v[dirt] / 100.0f, 1.5f) * 18.0f, trim = 1.0f / std::pow (drive, 0.65f);
        os.process (l, r, n, [=] (float s, int) { return drive > 1.001f ? std::tanh (s * drive) * trim : s; });
        const float wet = v[space] / 100.0f;
        static const float ms[2][5] = { { 61.3f, 73.9f, 89.1f, 107.7f, 131.9f }, { 59.7f, 78.1f, 93.7f, 103.3f, 137.1f } };
        for (int i = 0; i < n; ++i)
        {
            float* io[2] = { l + i, r + i }; float sum[2] {};
            for (int c = 0; c < 2; ++c)
                for (int q = 0; q < 5; ++q)
                {
                    const float y = room[c][q].at ((int) (ms[c][q] * 0.001f * (float) sr));
                    damp[c][q] += (y - damp[c][q]) * 0.35f;
                    room[c][q].push (*io[c] * 0.4f + damp[c][q] * 0.86f + (q > 0 ? 0.05f * damp[1 - c][q - 1] : 0.0f));
                    sum[c] += (q & 1) ? -y : y;
                }
            for (int c = 0; c < 2; ++c) *io[c] = softCeiling (dc[c].process (*io[c] + sum[c] * wet * 0.7f) * 0.9f);
        }
    }

    bool draw (juce::Graphics& g, juce::Rectangle<float> r) override
    {
        g.setColour (colours::ink); g.setFont (font (14.0f, true));
        g.drawText (shownPos.load() > 0.0f ? "Playing" : "Ready", r.removeFromTop (20.0f), juce::Justification::left);
        juce::Path p; p.startNewSubPath (r.getBottomLeft());
        const int k = shownKind.load();
        for (int i = 0; i <= 60; ++i) { const float x = (float) i / 60.0f; p.lineTo (r.getX() + r.getWidth() * x, r.getBottom() - r.getHeight() * 0.95f * (isBuild (k) ? std::pow (x, 1.7f) : std::exp (-x * 3.0f))); }
        p.lineTo (r.getBottomRight()); p.closeSubPath();
        g.setColour (colours::pink); g.fillPath (p); g.setColour (colours::ink); g.strokePath (p, juce::PathStrokeType (2.0f));
        g.fillRect (r.getX() + r.getWidth() * shownPos.load(), r.getY(), 3.0f, r.getHeight());
        return true;
    }

    static bool isBuild (int k) { return k == 0 || k == 3 || k == 4 || k == 7 || k == 8 || k == 9; }

private:
    void restart() { on = true; pos = 0.0; p1 = p2 = p3 = sub = shake = 0.0; snare = 0.0f; lastHit = -1; counter = 7; for (auto& c : filt) for (auto& f : c) f.reset(); }
    static float saw (double p) { return (float) (p * 2.0 - 1.0); }

    void make (int k, float p, float sec, float epic, float nz, float wob, float tune, float beat, float beats, float* x)
    {
        const float a = rnd.next(), b = rnd.next();
        const float rate = 2.0f + 14.0f * p * p;
        shake = wrap1 (shake + rate / sr);
        const float shaking = 1.0f - wob * 0.8f * (0.5f + 0.5f * std::sin (kTau * (float) shake));
        auto step = [this] (double& ph, float hz) { ph = wrap1 (ph + std::min ((double) hz, sr * 0.45) / sr); return ph; };
        auto noiseAt = [&] (float hz, float q, float g) { for (int c = 0; c < 2; ++c) { if ((counter & 7) == 0) filt[c][0].set (sr, hz, q); x[c] += filt[c][0].bandpass (c == 0 ? a : b) * g; } };
        ++counter;
        switch (k)
        {
            case 0:     // riser
            {
                const float hz = 110.0f * tune * std::exp2 (p * (2.0f + epic)), up = 0.15f + 0.85f * p * p;
                const float s1 = saw (step (p1, hz)), s2 = saw (step (p2, hz * 1.007f)), s3 = saw (step (p3, hz * 0.993f));
                for (int c = 0; c < 2; ++c) { if ((counter & 7) == 0) filt[c][1].set (sr, 300.0f * std::exp2 (p * 5.0f * (0.5f + 0.5f * epic)) + 200.0f, 1.1f); x[c] += filt[c][1].lowpass (s1 * 0.4f + (c == 0 ? s2 : s3) * 0.5f) * up * (1.0f - nz) * 1.1f; }
                noiseAt (350.0f * std::exp2 (p * 5.2f), 1.2f, up * nz * 2.2f);
                x[0] *= shaking; x[1] *= shaking; break;
            }
            case 1:     // falling sweep
            {
                const float down = std::pow (1.0f - p, 1.5f), hz = 880.0f * tune * std::exp2 (-p * 4.0f);
                const float s1 = saw (step (p1, hz)), s2 = saw (step (p2, hz * 1.01f));
                x[0] += s1 * 0.3f * down * (1.0f - nz); x[1] += s2 * 0.3f * down * (1.0f - nz);
                noiseAt (9000.0f * std::exp2 (-p * 5.0f), 0.9f, down * nz * 1.8f);
                x[0] *= shaking; x[1] *= shaking; break;
            }
            case 2:     // impact
            {
                const float hz = 38.0f * tune + 130.0f * std::exp (-sec * 18.0f), low = std::sin (kTau * (float) step (sub, hz)) * std::exp (-sec * (3.2f - 2.0f * epic));
                const float crack = std::exp (-sec * 26.0f), tail = std::exp (-sec * (3.4f - 1.8f * epic));
                noiseAt (500.0f + 6000.0f * std::exp (-sec * 5.0f), 0.6f, (crack * 1.4f + tail * 0.55f) * (0.3f + nz) * (1.0f - 0.5f * wob * (0.5f + 0.5f * std::sin (kTau * 9.0f * sec))));
                x[0] += low * 0.95f; x[1] += low * 0.95f; break;
            }
            case 3:     // siren
            {
                const float hz = 440.0f * tune * std::exp2 (0.42f + (0.25f + 0.4f * epic) * std::sin (kTau * beat * (0.25f + 0.5f * std::round (wob * 4.0f) / 2.0f)));
                const float s1 = saw (step (p1, hz)), s2 = saw (step (p2, hz * 1.008f)), up = std::min (1.0f, 0.55f + p);
                for (int c = 0; c < 2; ++c) { if ((counter & 7) == 0) filt[c][1].set (sr, 1200.0f + 5000.0f * epic, 1.4f); x[c] += filt[c][1].lowpass (c == 0 ? s1 : s2) * 0.55f * up; }
                noiseAt (3000.0f, 0.8f, nz * 0.5f * up); break;
            }
            case 4:     // reverse cymbal
            {
                const float up = std::pow (p, 3.0f - 1.2f * epic);
                noiseAt (5200.0f * tune, 0.5f, up * (0.5f + nz) * 1.7f);
                const float m = std::sin (kTau * (float) step (p1, 3170.0f * tune)) * std::sin (kTau * (float) step (p2, 4517.0f * tune));
                x[0] += m * up * (1.0f - nz) * 0.5f; x[1] -= m * up * (1.0f - nz) * 0.5f;
                x[0] *= shaking; x[1] *= shaking; break;
            }
            case 5:     // sub drop
            {
                const float hz = (28.0f + 130.0f * std::pow (1.0f - p, 2.2f)) * tune, s = std::sin (kTau * (float) step (sub, hz)), g = std::min (1.0f, (1.0f - p) * 3.0f);
                x[0] += s * g * (0.7f + 0.25f * epic) * shaking; x[1] += s * g * (0.7f + 0.25f * epic) * shaking;
                noiseAt (900.0f, 0.7f, nz * 0.35f * std::exp (-sec * 9.0f)); break;
            }
            case 6:     // laser: one on each half beat
            {
                const float h = std::fmod (beat, 0.5f) / 0.5f, hz = (180.0f + (2200.0f + 4500.0f * epic) * std::exp (-h * 7.0f)) * tune;
                const float s = std::sin (kTau * (float) step (p1, hz)), g = std::exp (-h * 3.5f) * 0.7f, side = ((int) (beat * 2.0f) & 1) ? 0.75f : 0.25f;
                x[0] += s * g * (1.0f - side) * 1.6f * (1.0f - 0.5f * nz); x[1] += s * g * side * 1.6f * (1.0f - 0.5f * nz);
                noiseAt (std::max (200.0f, hz), 3.0f, nz * g); break;
            }
            case 7:     // snare build: 1/4, 1/8, 1/16, then 1/32
            {
                const float per = p < 0.5f ? 0.5f : p < 0.75f ? 0.25f : p < 0.94f ? 0.125f : 0.0625f;
                const int hit = (int) std::floor (beat / per + 0.0005f) + (int) (1000.0f / per);
                if (hit != lastHit) { lastHit = hit; snare = 1.0f; p1 = 0.0; }
                snare *= 1.0f - (26.0f / (float) sr);
                const float up = 0.4f + 0.6f * p, body = std::sin (kTau * (float) step (p1, (185.0f + 130.0f * p * epic) * tune * (1.0f + snare * 0.8f))) * snare * snare;
                noiseAt (1800.0f + 5000.0f * p, 0.6f, snare * up * (0.35f + nz) * 1.5f);
                x[0] += body * 0.55f * up; x[1] += body * 0.55f * up; break;
            }
            case 8:     // alarm: two notes swapping
            {
                const float hz = (std::fmod (beat, 1.0f) < 0.5f ? 880.0f : 660.0f) * tune;
                const float s = p1 < 0.5 ? 1.0f : -1.0f; step (p1, hz); const float s2 = p2 < 0.5 ? 1.0f : -1.0f; step (p2, hz * 1.004f);
                for (int c = 0; c < 2; ++c) { if ((counter & 7) == 0) filt[c][1].set (sr, 1500.0f + 6000.0f * epic, 0.9f); x[c] += filt[c][1].lowpass (c == 0 ? s : s2) * 0.4f * shaking; }
                noiseAt (2500.0f, 1.0f, nz * 0.5f); break;
            }
            default:    // wind
            {
                const float swell = std::sin (kPi * p), hz = 500.0f * tune * std::exp2 (1.8f * swell * epic + 0.7f * wob * std::sin (kTau * (float) shake * 0.5f));
                noiseAt (hz, 2.5f, swell * 2.2f); 
                const float s = std::sin (kTau * (float) step (p1, hz)); x[0] += s * swell * (1.0f - nz) * 0.25f; x[1] += s * swell * (1.0f - nz) * 0.25f; break;
            }
        }
        juce::ignoreUnused (beats);
    }

    Filter filt[2][2];
    DcBlock dc[2];
    Oversampled os;
    Delay room[2][5];
    Noise rnd;
    float damp[2][5] {}, fade = 0.0f, vel = 1.0f, snare = 0.0f;
    bool on = false, held = false, begin = false;
    int key = 60, lastHit = -1;
    unsigned counter = 0;
    double pos = 0.0, p1 = 0, p2 = 0, p3 = 0, sub = 0, shake = 0;
    juce::int64 lastSection = -1;
    std::atomic<float> shownPos { 0.0f };
    std::atomic<int> shownKind { 0 };
};
} // namespace msg::fx
