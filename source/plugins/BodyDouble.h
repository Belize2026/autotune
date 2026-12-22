#pragma once
#include "fx/More.h"

namespace msg::fx
{
// Somebody to sit next to you while you make music. It keeps you company, shows one small step at a time, and tells you when to rest.
class BodyDouble : public Engine
{
public:
    enum { company, place, goal, work, rest, chime };
    enum State { waiting, working, resting, paused };
    static const Info& info()
    {
        static const Info i {
            "Body Double", "Some things are easier when somebody sits next to you. Press Start. It stays with you, shows one small step, and tells you when to rest.",
            {
                { "company", "Company", "How loud the soft background sound is. You never hear it in the song you save.", 0, 100, 40 },
                choice ("place", "Where we sit", "The sound around us.", { "A quiet room", "A cafe", "Rain on the window", "Somebody typing", "A soft fan" }, 1),
                choice ("goal", "What we do", "You get small steps for this, one at a time.", { "Start a new song", "Write the words", "Record my voice", "Finish a song", "Mix a song", "I do not know" }, 0),
                { "work", "Work for", "How long before we rest. Short is fine.", 5, 60, 20, "min" },
                { "rest", "Rest for", "How long the break is.", 1, 20, 5, "min" },
                { "chime", "Chime", "How loud the soft bell is when it is time. Zero is no bell.", 0, 100, 40 },
            },
            {
                { "Sit With Me", "20 minutes of music, 5 minutes of rest.", {} },
                { "Only Ten Minutes", "Very small. You can stop after it.", { { "work", 10 }, { "rest", 3 } } },
                { "Rainy Afternoon", "Slow and cosy.", { { "place", 2 }, { "work", 30 }, { "rest", 10 }, { "company", 50 } } },
                { "Library Friend", "Somebody types next to you.", { { "place", 3 }, { "work", 25 }, { "company", 35 } } },
                { "Long Focus", "For a day when it is easy.", { { "work", 50 }, { "rest", 10 }, { "place", 4 }, { "company", 30 } } },
                { "No Sound", "Only the steps and the clock.", { { "company", 0 }, { "chime", 25 } } },
            }, { "Controls" }, false, 0, 282, 0, false };
        return i;
    }
    static const juce::StringArray& steps (int goal)
    {
        static const juce::StringArray all[] = {
            { "Pick a speed. 140 to 170 is good for hyperpop. Any number is fine.", "Put one sound in that you like. Only one.", "Make a loop of 4 bars. It can be bad.", "Add a kick. Hard Kick or Drum Lab can help.", "Add a bass that follows the kick.", "Copy the loop 4 times. Take something away in the first one.", "Save it with a silly name.", "You made a song start. That is the hard part." },
            { "Write down one thing you felt today. One line.", "Say it out loud. Change a word if it feels wrong.", "Write a line that ends with the same sound. Lyric Pad finds rhymes.", "Write two more lines. They do not need to be good.", "Pick the line you like the most. That is your chorus.", "Say the chorus three times. Does it stick?", "Save the words where you can find them.", "You wrote something. Well done." },
            { "Drink some water.", "Put your headphones on and close the window.", "Sing one line to test the volume. Level Buddy helps.", "Record one full take. Do not stop if you make a mistake.", "Record a second take. Move your body.", "Pick the better take. Only by feeling.", "Put MSG on it and pick a preset you like.", "Your voice is in the song now." },
            { "Play the song from start to end. Do not touch anything.", "Write down three things to fix. Only three.", "Fix the smallest one first.", "Fix the next one.", "Fix the last one, or decide it is fine.", "Does it need an end? Echo Idol and a hard stop both work.", "Save it as a sound file.", "It is finished. Finished is better than perfect." },
            { "Turn everything down to zero.", "Turn up the voice until it feels right.", "Turn up the kick, then the bass.", "Turn up everything else, one by one. Mix Buddy can check it.", "Is it muddy? Cut the lows from things that are not bass.", "Put MSG Master on the main track.", "Listen in Car Test on small speakers.", "Your mix is done for today." },
            { "That is okay. Open any old song of yours.", "Listen to one minute of it.", "Is there one sound you like? Copy it into a new song.", "Press Surprise me on any plugin. Keep it if you smile.", "Record yourself humming for 20 seconds.", "Put one effect on it that is too much.", "Save it. You do not need to do more.", "You showed up. That counts." } };
        return all[juce::jlimit (0, 5, goal)];
    }
    //==== the clock. Everything here runs on the screen thread. ====
    void start (double now) { state = working; began = now; before = 0; ring (1); }
    void pause (double now) { if (state == paused) { state = back; began = now; } else if (state == working || state == resting) { back = state.load(); before += now - began; state = paused; } }
    void stop() { state = waiting; before = 0; }
    void restNow (double now) { state = resting; began = now; before = 0; ring (2); }
    double spent (double now) const { return state == waiting ? 0.0 : before + (state == paused ? 0.0 : now - began); }
    // Seconds that are left. It moves to the next part by itself.
    double look (double now, float workMin, float restMin)
    {
        if (state == waiting) return workMin * 60.0;
        const int s = state == paused ? back : state.load(); const double left = (s == resting ? restMin : workMin) * 60.0 - spent (now);
        if (left > 0 || state == paused) return std::max (0.0, left);
        if (s == working) { restNow (now); ++rounds; return restMin * 60.0; } start (now); return workMin * 60.0;
    }
    void ring (int kind) { bell = kind; bells.fetch_add (1); }
    std::atomic<int> state { waiting }; int back = working, rounds = 0; std::array<std::atomic<int>, 6> at {};
    void save (juce::ValueTree& t) override { juce::String s; for (auto& q : at) s << q.load() << ","; t.setProperty ("steps", s, nullptr); }
    void load (const juce::ValueTree& t) override { const auto s = juce::StringArray::fromTokens (t["steps"].toString(), ",", ""); if (s.size() >= 6) for (int k = 0; k < 6; ++k) at[(size_t) k] = juce::jlimit (0, 7, s[k].getIntValue()); }

    //==== the sound ====
    void prepare (double rate) override { for (int c = 0; c < 2; ++c) { a[c].reset(); b[c].reset(); d[c].reset(); } rm.prepare (rate); level = 0; ringAt = 99; seen = bells.load(); next = 0; tickE = 0; noise = {}; for (auto& t : talk) t = {}; for (auto& c : cup) c = {}; }
    void process (float* l, float* r, int n, const float* v, const Transport&) override
    {
        const int b0 = bells.load(); if (b0 != seen) { seen = b0; ringAt = 0; ringKind = bell.load(); } if (exporting.load (std::memory_order_relaxed)) { level = 0; ringAt = 99; return; } const int s = state.load(); const float want = s == working || s == resting ? v[company] / 100.0f : 0.0f, go = glideFor (sr, 700.0), dt = 1.0f / (float) sr, ch = v[chime] / 100.0f; const int w = (int) v[place]; if (level < 1.0e-5f && want <= 0 && ringAt > 6.0f) return;
        for (int c = 0; c < 2; ++c) { a[c].set (sr, w == 0 ? 160.0f : w == 2 ? 2600.0f : w == 4 ? 380.0f : 420.0f, 0.6f); b[c].set (sr, w == 2 ? 7000.0f : 2200.0f, 0.8f); }
        for (int i = 0; i < n; ++i)
        {
            level += (want - level) * go; float y[2] {}, z[2] {};
            if (level > 1.0e-5f)
            {
                const float hiss[2] = { noise.next(), noise.next() }; slow = wrapF (slow + 0.07f * dt);
                switch (w)
                {
                    case 0: for (int c = 0; c < 2; ++c) y[c] = a[c].lowpass (hiss[c]) * 0.55f; break;
                    // A cafe: voices far away that you can not understand, and now and then a cup.
                    case 1: for (int c = 0; c < 2; ++c) y[c] = a[c].lowpass (hiss[c]) * 0.16f; for (auto& t : talk) { t.t -= dt; if (t.t <= 0) { t.t = 0.09f + 0.16f * noise.next01(); t.to = noise.next01() < 0.3f ? 0.0f : 0.4f + 0.6f * noise.next01(); t.hz = (&t - &talk[0]) % 2 == 0 ? 105.0f + 40.0f * noise.next01() : 180.0f + 60.0f * noise.next01(); t.f.set (sr, 350.0f + 900.0f * noise.next01(), 3.5f); t.pan = (float) (&t - &talk[0]) / 4.0f * 1.6f - 0.6f; } t.e += (t.to - t.e) * 0.0012f; t.ph = wrapF (t.ph + t.hz * dt); const float q = t.f.bandpass (2.0f * t.ph - 1.0f + 0.3f * hiss[0]) * t.e * 0.1f; z[0] += q * std::min (1.0f, 1.0f - t.pan); z[1] += q * std::min (1.0f, 1.0f + t.pan); }
                            next -= dt; if (next <= 0) { next = 2.5f + 7.0f * noise.next01(); auto& c = cup[(size_t) (turn++ % 2)]; c.e = 0.03f + 0.05f * noise.next01(); c.hz = 2100 + 1700 * noise.next01(); c.pan = noise.next() * 0.7f; } for (auto& c : cup) if (c.e > 1.0e-4f) { c.ph = wrapF (c.ph + c.hz * dt); c.e *= 1.0f - 16.0f * dt; const float q = c.e * (std::sin (kTau * c.ph) + 0.4f * std::sin (kTau * wrapF (c.ph * 2.0f) + 1.0f)); z[0] += q * std::min (1.0f, 1.0f - c.pan); z[1] += q * std::min (1.0f, 1.0f + c.pan); } break;
                    case 2: for (int c = 0; c < 2; ++c) { y[c] = a[c].lowpass (hiss[c]) * 0.11f * (0.85f + 0.15f * std::sin (kTau * wrapF (slow + 0.3f * (float) c))); if (noise.next01() < dt * 26.0f) drop[c] = 0.15f + 0.3f * noise.next01() * noise.next01(); drop[c] *= 1.0f - 700.0f * dt; y[c] += b[c].bandpass (hiss[c] * drop[c]) * 0.8f; } break;
                    // Somebody who types a few words, thinks, and types again.
                    case 3: { for (int c = 0; c < 2; ++c) y[c] = a[c].lowpass (hiss[c]) * 0.1f; next -= dt; if (next <= 0) { if (--keys > 0) { next = 0.07f + 0.13f * noise.next01(); tickE = 0.35f + 0.35f * noise.next01(); keyHz = 260.0f + 120.0f * noise.next01(); } else { keys = 6 + (int) (noise.next01() * 26.0f); next = 1.0f + 4.5f * noise.next01(); } } tickE *= 1.0f - 130.0f * dt; keyPh = wrapF (keyPh + keyHz * dt); const float q = b[0].bandpass (hiss[0] * tickE) * 0.5f + 0.18f * tickE * std::sin (kTau * keyPh); z[0] += q * 0.55f; z[1] += q; break; }
                    default: for (int c = 0; c < 2; ++c) y[c] = a[c].lowpass (hiss[c]) * 0.3f * (0.93f + 0.07f * std::sin (kTau * wrapF (slow * 9.0f)));
                }
            }
            float ring_ = 0; if (ringAt < 6.0f) { const float t = ringAt; ringAt += dt; static const float notes[3][3] = { { 0, 0, 0 }, { 523.25f, 659.25f, 783.99f }, { 783.99f, 659.25f, 523.25f } }; for (int k = 0; k < 3; ++k) { const float q = t - 0.32f * (float) k; if (q > 0) ring_ += std::sin (kTau * wrapF (std::fmod (q * notes[ringKind][k], 1.0f))) * std::exp (-q * 2.4f) * std::min (1.0f, q * 60.0f); } ring_ *= 0.11f * ch; }
            const float k = level * level * 0.8f + level * 0.2f; float p, q; rm.process (z[0] * k + ring_ * 0.5f, z[1] * k + ring_ * 0.5f, 1.3f, 0.5f, 0.4f, p, q); l[i] = softCeiling (l[i] + (y[0] + 0.5f * z[0]) * k + ring_ + p * 1.3f); r[i] = softCeiling (r[i] + (y[1] + 0.5f * z[1]) * k + ring_ + q * 1.3f);
        }
    }
    std::unique_ptr<juce::Component> createExtra (FxProcessor& p) override { return std::make_unique<Desk> (*this, p); }
    static double clock() { return juce::Time::getMillisecondCounterHiRes() * 0.001; }
private:
    class Desk : public juce::Component, private juce::Timer
    {
    public:
        Desk (BodyDouble& e, FxProcessor& p) : engine (e), proc (p)
        {
            go.onClick = [this] { if (engine.state == waiting) engine.start (clock()); else engine.pause (clock()); refresh(); }; rest_.setButtonText ("Rest now"); rest_.onClick = [this] { if (engine.state == resting) engine.start (clock()); else engine.restNow (clock()); refresh(); }; stop_.setButtonText ("Stop"); stop_.onClick = [this] { engine.stop(); refresh(); };
            done.setButtonText ("Done, next step"); done.onClick = [this] { auto& a = step(); a = a.load() >= 7 ? 0 : a.load() + 1; changed(); }; back_.setButtonText ("Back"); back_.onClick = [this] { auto& a = step(); a = std::max (0, a.load() - 1); changed(); }; for (auto* c : { &go, &rest_, &stop_, &done, &back_ }) addAndMakeVisible (c); refresh(); startTimerHz (10);
        }
        void resized() override { auto r = getLocalBounds().withTrimmedRight (4); auto left = r.removeFromLeft (r.getWidth() * 38 / 100); layRow (left.removeFromBottom (38), { &go, &rest_, &stop_ }, 6); r.removeFromLeft (16); auto row = r.removeFromBottom (38); back_.setBounds (row.removeFromLeft (90)); row.removeFromLeft (8); done.setBounds (row); }
        void paint (juce::Graphics& g) override
        {
            auto r = getLocalBounds().toFloat().withTrimmedRight (4).withTrimmedBottom (46); auto left = r.removeFromLeft (std::floor (r.getWidth() * 0.38f)).reduced (1.5f); r.removeFromLeft (16); r = r.reduced (1.5f); const int s = engine.state, real = s == paused ? engine.back : s; drawCard (g, left, real == resting ? colours::tealLt : colours::paper); drawCard (g, r, colours::soft);
            const double all = 60.0 * (real == resting ? getControl (proc, "rest") : getControl (proc, "work")); const int sec = (int) std::ceil (left_); const auto dial = left.reduced (14, 12).withTrimmedBottom (28); const float size = std::min (dial.getWidth(), dial.getHeight()); const auto c = juce::Rectangle<float> (size, size).withCentre (dial.getCentre()); g.setColour (colours::soft); g.fillEllipse (c); juce::Path pie; pie.addPieSegment (c, 0, kTau * (float) juce::jlimit (0.0, 1.0, left_ / std::max (1.0, all)), 0.72f); g.setColour (real == resting ? colours::teal : colours::pink); g.fillPath (pie); g.setColour (colours::ink); g.drawEllipse (c, 2.5f); g.setFont (font (28, true)); g.drawText (juce::String (sec / 60) + ":" + juce::String (sec % 60).paddedLeft ('0', 2), c, juce::Justification::centred);
            g.setFont (font (14, true)); g.drawText (s == waiting ? "Ready when you are" : s == paused ? "Paused. No rush." : s == resting ? "Rest. Stand up, drink water." : "We are working", left.withTop (left.getBottom() - 30).withTrimmedBottom (6), juce::Justification::centred);
            const int k = juce::roundToInt (getControl (proc, "goal")), at = engine.at[(size_t) k]; auto t = r.reduced (18, 12); auto friend_ = t.removeFromRight (104); g.setFont (font (14, true)); g.setColour (colours::ink); g.drawText (at >= 7 ? juce::String ("All done") : "Step " + juce::String (at + 1) + " of 7", t.removeFromTop (22), juce::Justification::left); auto dots = t.removeFromBottom (18); for (int q = 0; q < 7; ++q) { const auto e = juce::Rectangle<float> (dots.getX() + 20.0f * (float) q, dots.getY() + 2, 13, 13); g.setColour (q < at ? colours::teal : q == at ? colours::yellow : colours::paper); g.fillEllipse (e); g.setColour (colours::ink); g.drawEllipse (e, 1.8f); }
            g.setColour (colours::ink); g.setFont (font (22, true)); g.drawFittedText (steps (k)[at], t.toNearestInt(), juce::Justification::centredLeft, 5, 0.9f); person (g, friend_, s);
        }
    private:
        // The friend. It breathes slowly and sometimes blinks. In Calm View it sits still.
        void person (juce::Graphics& g, juce::Rectangle<float> r, int s)
        {
            const float b = calm::on() ? 0.0f : std::sin ((float) std::fmod (clock() * 1.2, 6.283185307)) * 1.6f; const float w = std::min (r.getWidth(), 96.0f), x = r.getCentreX(), y = r.getBottom() - 8; g.setColour (colours::teal); juce::Path body; body.addRoundedRectangle (x - w * 0.36f, y - w * 0.62f + b, w * 0.72f, w * 0.62f, w * 0.3f, w * 0.3f, true, true, false, false); g.fillPath (body); g.setColour (colours::ink); g.strokePath (body, juce::PathStrokeType (2.5f)); const auto head = juce::Rectangle<float> (w * 0.56f, w * 0.52f).withCentre ({ x, y - w * 0.8f + b }); g.setColour (colours::yellow); g.fillEllipse (head); g.setColour (colours::ink); g.drawEllipse (head, 2.5f); juce::Path phones; phones.addCentredArc (x, head.getCentreY(), w * 0.31f, w * 0.31f, 0, -1.45f, 1.45f, true); g.setColour (colours::pink); g.strokePath (phones, juce::PathStrokeType (6)); g.fillRoundedRectangle (x - w * 0.36f, head.getCentreY() - w * 0.1f, w * 0.12f, w * 0.24f, 5); g.fillRoundedRectangle (x + w * 0.24f, head.getCentreY() - w * 0.1f, w * 0.12f, w * 0.24f, 5);
            const bool shut = s == resting || s == paused || (! calm::on() && std::fmod (clock(), 5.3) < 0.16); g.setColour (colours::ink); for (float q : { -0.1f, 0.1f }) { if (shut) g.fillRect (x + q * w - 4, head.getCentreY(), 8.0f, 2.2f); else g.fillEllipse (x + q * w - 3, head.getCentreY() - 3, 6, 6); } juce::Path smile; smile.addCentredArc (x, head.getCentreY() + w * 0.06f, w * 0.09f, w * 0.07f, 0, kPi * 0.62f, kPi * 1.38f, true); g.strokePath (smile, juce::PathStrokeType (2.2f)); g.setColour (colours::paper); const auto lap = juce::Rectangle<float> (w * 0.7f, w * 0.34f).withCentre ({ x, y - w * 0.14f }); g.fillRoundedRectangle (lap, 5); g.setColour (colours::ink); g.drawRoundedRectangle (lap, 5, 2.5f); g.fillEllipse (juce::Rectangle<float> (7, 7).withCentre (lap.getCentre()));
        }
        std::atomic<int>& step() { return engine.at[(size_t) juce::jlimit (0, 5, juce::roundToInt (getControl (proc, "goal")))]; }
        void changed() { refresh(); proc.updateHostDisplay (juce::AudioProcessor::ChangeDetails().withNonParameterStateChanged (true)); }
        void refresh() { const int s = engine.state; go.setButtonText (s == waiting ? "Start" : s == paused ? "Go on" : "Pause"); rest_.setButtonText (s == resting ? "Back to it" : "Rest now"); rest_.setEnabled (s != waiting); stop_.setEnabled (s != waiting); done.setButtonText (step() >= 7 ? "Start these steps again" : "Done, next step"); back_.setEnabled (step() > 0); left_ = engine.look (clock(), getControl (proc, "work"), getControl (proc, "rest")); repaint(); }
        void timerCallback() override { refresh(); }
        BodyDouble& engine; FxProcessor& proc; juce::TextButton go, rest_, stop_, done, back_; double left_ = 1200;
    };
    struct Talk { float t = 0, e = 0, to = 0, hz = 120, ph = 0, pan = 0; Filter f; }; struct Cup { float e = 0, hz = 2000, ph = 0, pan = 0; };
    double began = 0, before = 0; std::atomic<int> bells { 0 }, bell { 1 }; int seen = 0, ringKind = 1, keys = 8, turn = 0; float level = 0, ringAt = 99, slow = 0, next = 0, tickE = 0, keyHz = 300, keyPh = 0, drop[2] {}; Filter a[2], b[2], d[2]; Room rm; Noise noise; std::array<Talk, 5> talk; std::array<Cup, 2> cup;
};
} // namespace msg::fx
