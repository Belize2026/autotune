#include <limits>
// Tests for every plugin built on source/fx.
//   FxTests <output folder> [plugin key, or "list"]
#include "fx/Strings.h"
#include "plugins/All.h"
#include "msg/Theme.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include "Window.h"
#include "Review.h"
#include <iostream>
#include <set>
#include <thread>

using namespace msg;
using namespace msg::fx;

static constexpr double SR = 48000.0;
static int failures = 0;
static juce::File outDir;

static void check (bool ok, const juce::String& what)
{
    std::cout << (ok ? "  PASS  " : "  FAIL  ") << what << std::endl;
    if (! ok) ++failures;
}

struct Head : juce::AudioPlayHead
{
    double bpm = 120.0, ppq = 0.0; bool playing = true;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p; p.setBpm (bpm); p.setPpqPosition (ppq); p.setIsPlaying (playing);
        p.setTimeSignature (juce::AudioPlayHead::TimeSignature { 4, 4 });
        return p;
    }
};

using Buf = juce::AudioBuffer<float>;
static double db (double g) { return 20.0 * std::log10 (std::max (g, 1.0e-9)); }
static double rms (const Buf& b, double from = 0.0, double to = 1.0e9, int ch = 0, double rate = SR)
{
    const int s = std::min (b.getNumSamples() - 1, (int) (from * rate)), e = std::min (b.getNumSamples(), (int) std::min (1.0e9, to * rate));
    return db (b.getRMSLevel (ch, s, std::max (1, e - s)));
}
static bool finite (const Buf& b)
{
    for (int c = 0; c < b.getNumChannels(); ++c) for (int i = 0; i < b.getNumSamples(); ++i) if (! std::isfinite (b.getSample (c, i))) return false;
    return true;
}
static double diffDb (const Buf& a, const Buf& b, int shift = 0)     // how different, compared with a
{
    double d = 0.0, s = 1.0e-12;
    for (int c = 0; c < 2; ++c) for (int i = 0; i + shift < b.getNumSamples() && i < a.getNumSamples(); ++i)
    { const double x = a.getSample (c, i), y = b.getSample (c, i + shift); d += (x - y) * (x - y); s += x * x; }
    return 10.0 * std::log10 (d / s + 1.0e-14);
}
static double tone (const Buf& b, double hz, double from, double to, int ch = 0)
{
    double re = 0.0, im = 0.0; const int s = (int) (from * SR), e = std::min (b.getNumSamples(), (int) (to * SR));
    for (int i = s; i < e; ++i)
    {
        const double w = 0.5 - 0.5 * std::cos (6.283185307 * (i - s) / (e - s)), a = 6.283185307 * hz * i / SR;
        re += w * b.getSample (ch, i) * std::cos (a); im += w * b.getSample (ch, i) * std::sin (a);
    }
    return db (4.0 * std::sqrt (re * re + im * im) / (e - s));
}
static void writeWav (const Buf& b, const juce::String& name)
{
    auto f = outDir.getChildFile (name + ".wav");
    f.deleteFile();
    auto stream = std::make_unique<juce::FileOutputStream> (f);
    std::unique_ptr<juce::OutputStream> os (std::move (stream));
    auto w = juce::WavAudioFormat().createWriterFor (os, juce::AudioFormatWriterOptions().withSampleRate (SR).withNumChannels (2).withBitsPerSample (16));
    if (w) w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
}

static Buf sine (double sec, double hz, float amp) { Buf b (2, (int) (sec * SR)); for (int c = 0; c < 2; ++c) for (int i = 0; i < b.getNumSamples(); ++i) b.setSample (c, i, amp * (float) std::sin (6.283185307 * hz * i / SR)); return b; }
static Buf noiseBuf (double sec, float amp) { Buf b (2, (int) (sec * SR)); juce::Random r (4); for (int c = 0; c < 2; ++c) for (int i = 0; i < b.getNumSamples(); ++i) b.setSample (c, i, amp * (r.nextFloat() * 2 - 1)); return b; }

// A small made-up song at 120 bpm: drums, bass, chords and a lead with gaps.
static Buf song (double sec, double rate = SR)
{
    Buf b (2, (int) (sec * rate)); juce::Random rng (11);
    static const double chords[4][3] = { { 220, 261.6, 329.6 }, { 174.6, 220, 261.6 }, { 261.6, 329.6, 392 }, { 196, 246.9, 293.7 } };
    float lp = 0.0f; double kick = 0.0, bassP = 0.0, leadP = 0.0; std::array<double, 6> saw {};
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        const double t = i / rate, beat = t * 2.0, in = std::fmod (beat, 1.0) * 0.5; const auto bar = (size_t) (beat / 4.0) % 4;
        if (in < 1.0 / rate) kick = 0.0;
        kick += (48.0 + 150.0 * std::exp (-in * 40.0)) / rate;
        const float k = (float) (std::sin (6.283185 * kick) * std::exp (-in * 9.0)) * 0.55f;
        const double sb = std::fmod (beat + 1.0, 2.0) * 0.5, hb = std::fmod (beat * 2.0, 1.0) * 0.25;
        const float nz = rng.nextFloat() * 2 - 1; lp += (nz - lp) * 0.4f;
        const float sn = (float) std::exp (-sb * 22.0) * (0.22f * nz + 0.2f * (float) std::sin (6.283185 * 190.0 * t)), hat = (float) std::exp (-hb * 90.0) * (nz - lp) * 0.16f;
        bassP += chords[bar][0] * 0.25 / rate; const float bass = 0.22f * (float) std::sin (6.283185 * bassP) * (float) (1.0 - std::exp (-in * 20.0));
        float cl = 0, cr = 0;
        for (size_t n = 0; n < 6; ++n) { saw[n] = std::fmod (saw[n] + chords[bar][n % 3] * (n < 3 ? 1.003 : 0.997) / rate, 1.0); (n < 3 ? cl : cr) += (float) (saw[n] * 2 - 1) * 0.045f; }
        static const double notes[8] = { 659.3, 0, 587.3, 523.3, 0, 440, 523.3, 0 };
        const double hz = notes[(size_t) (beat * 2.0) % 8]; leadP += (hz > 0 ? hz * (1 + 0.004 * std::sin (t * 34)) : 0) / rate;
        const float lead = hz > 0 ? 0.13f * (float) (std::sin (6.283185 * leadP) + 0.4 * std::sin (12.56637 * leadP)) : 0.0f;
        b.setSample (0, i, k + sn + hat + bass + cl + lead); b.setSample (1, i, k + sn + hat * 0.7f + bass + cr + lead);
    }
    return b;
}

// A made-up singer in A minor: three short lines with a breath, S sounds and a gap after each.
static Buf voice (double sec, double rate = SR)
{
    Buf b (2, (int) (sec * rate)); juce::Random rng (21);
    static const double notes[8] = { 220, 220, 261.6, 246.9, 220, 196, 174.6, 196 };
    static const double mouths[4][3] = { { 730, 1090, 2440 }, { 300, 870, 2240 }, { 270, 2290, 3010 }, { 530, 1840, 2480 } };
    double phase = 0.0; double s1[3] {}, s2[3] {}; float last = 0.0f;
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        const double t = i / rate, line = std::fmod (t, 1.7), syl = std::fmod (line, 0.3); const int k = (int) (line / 0.3) + 4 * ((int) (t / 1.7) % 2);
        const bool on = line < 1.2;
        const double hz = notes[k % 8] * (1.0 + 0.008 * std::sin (t * 34.0)); phase = std::fmod (phase + hz / rate, 1.0);
        const double g = on ? std::min (1.0, (syl - 0.05) * 60.0) * std::min (1.0, (0.3 - syl) * 40.0) * (0.45 + 0.55 * ((k * 5) % 4) / 3.0) : 0.0;
        double x = (std::exp (-phase * 9.0) - 0.11) * std::max (0.0, g), y = 0.0;
        for (int f = 0; f < 3; ++f)
        {
            const double w = std::tan (3.14159265 * mouths[(size_t) (k % 4)][f] / rate), q = 1.0 / (6.0 + 3.0 * f), a1 = 1.0 / (1.0 + w * (w + q)), v3 = x - s2[f], band = a1 * s1[f] + w * a1 * v3, low = s2[f] + w * band;
            s1[f] = 2.0 * band - s1[f]; s2[f] = 2.0 * low - s2[f]; y += band * q * (f == 0 ? 2.2 : f == 1 ? 1.5 : 0.8);
        }
        const float nz = rng.nextFloat() * 2 - 1, hiss = nz - last; last = nz;
        const float s = (on && syl < 0.05 && k % 2 == 0 ? 0.05f * hiss : 0.0f) + 0.0006f * nz + (line > 1.45 && line < 1.65 ? 0.004f * nz : 0.0f);
        for (int c = 0; c < 2; ++c) b.setSample (c, i, (float) y * 0.9f + s);
    }
    return b;
}
// Somebody beatboxing at 120 bpm: kick, hat, snare, hat, and so on. k = kick, s = snare, h = hat.
static Buf mouth (double sec, double rate = SR)
{
    Buf b (2, (int) (sec * rate)); b.clear(); juce::Random rng (5); const char* beat = "khshkkshkhshkhsh";
    for (int q = 0; q * 0.25 < sec; ++q)
    {
        const char what = beat[q % 16]; double p = 0.0; float lp = 0.0f, lp2 = 0.0f;
        for (int i = 0; i < (int) (0.12 * rate); ++i)
        {
            const int at = (int) (q * 0.25 * rate) + i; if (at >= b.getNumSamples()) break;
            const double t = i / rate; const float nz = rng.nextFloat() * 2 - 1; lp += (nz - lp) * (what == 's' ? 0.3f : 0.55f); lp2 += (nz - lp2) * 0.12f; p += (75.0 + 90.0 * std::exp (-t * 60.0)) / rate;
            const float x = what == 'k' ? (float) (std::sin (6.283185 * p) * std::exp (-t * 30.0)) * 0.6f + lp2 * 0.15f * (float) std::exp (-t * 200.0) : what == 's' ? (lp - lp2) * 0.5f * (float) std::exp (-t * 28.0) : (nz - lp) * 0.3f * (float) std::exp (-t * 60.0);
            for (int c = 0; c < 2; ++c) b.addSample (c, at, x);
        }
    }
    return b;
}
static bool singsOnly (const juce::String& key)
{
    static const juce::StringArray k { "HarmonySquad", "VoiceSwap", "ScreamMachine", "LevelBuddy", "LastWord", "ClickFixer", "PitchMirror", "HumSynth", "NoteSurgeon", "HypeCrew", "VoiceCrack", "BreatheIn", "InsideVoice", "Ezempic", "Copycat", "EverythingAtOnce", "Masking", "Echolalia", "Infodump", "ThreeAmThoughts" };
    return k.contains (key);
}
static Buf wavOf (const juce::String& key, double sec, double rate = SR) 
{
    if (key == "BeatboxBuddy") return mouth (sec, rate);
    auto b = singsOnly (key) ? voice (sec, rate) : song (sec, rate);
    if (key == "ClickFixer") for (int at = 5000; at < b.getNumSamples(); at += 7001) for (int c = 0; c < 2; ++c) b.addSample (c, at, 0.3f);
    return b;
}

struct Rig
{
    FxProcessor proc; Head head; double home = 0.0;
    explicit Rig (const Entry& e, bool demo = true) : proc (e.info(), e.make())
    {
        proc.setPlayHead (&head);
        if (auto* shop = dynamic_cast<SpeedShop*> (proc.engine.get()); shop != nullptr && demo) { auto x = std::make_shared<SpeedShop::Song>(); x->audio = song (12.0, SpeedShop::kRate); x->name = "test"; x->picture.assign (600, 0.5f); shop->setSong (x); }
        if (auto* s = dynamic_cast<NoteSurgeon*> (proc.engine.get()); s != nullptr && demo) s->learnBuffer (voice (12.0), SR);
        // Sample Lab needs something to play.
        if (auto* lab = dynamic_cast<SampleLab*> (proc.engine.get()); lab != nullptr && demo) { lab->loadDemo(); lab->findMelody (1); lab->waitUntilReady(); }
    }
    void set (const juce::String& id, float v) { auto* p = proc.apvts.getParameter (id); if (p == nullptr) { check (false, "there is a control called " + id); return; } p->setValueNotifyingHost (p->convertTo0to1 (v)); }
    void neutral() { proc.setCurrentProgram (0); }
    Buf run (const Buf& in, int block = 512, double rate = SR, juce::MidiBuffer notes = {}, double startPpq = -1.0)
    {
        proc.setPlayConfigDetails (proc.info.instrument ? 0 : 2, 2, rate, block);
        proc.prepareToPlay (rate, block);
        if (startPpq < 0.0) startPpq = home;
        Buf out (2, in.getNumSamples());
        for (int s = 0; s < in.getNumSamples(); s += block)
        {
            const int n = std::min (block, in.getNumSamples() - s);
            Buf b (2, n); juce::MidiBuffer m;
            m.addEvents (notes, s, n, -s);
            if (! proc.info.instrument) for (int c = 0; c < 2; ++c) b.copyFrom (c, 0, in, c, s, n);
            head.ppq = startPpq + s / rate * head.bpm / 60.0;
            proc.processBlock (b, m);
            for (int c = 0; c < 2; ++c) out.copyFrom (c, s, b, c, 0, n);
        }
        return out;
    }
};

static void snapshots (Rig& rig)
{
    if (auto* pad = dynamic_cast<LyricPad*> (rig.proc.engine.get())) pad->setText ("I found you on a tiny screen\nyou left me on read\nnow I hear your ringtone in my head\n\nglitter on the keyboard\ntears on the screen\nprettiest robot you have ever seen");
    if (auto* key = dynamic_cast<KeyBuddy*> (rig.proc.engine.get())) { rig.run (song (9.0)); key->think(); }
    auto ed = openWindow (rig.proc);
    ed->setSize (rig.proc.info.width, 740);
    Tabs* tabs = nullptr;
    std::function<void (juce::Component&)> find = [&] (juce::Component& c)
    {
        for (auto* child : c.getChildren()) { if (auto* t = dynamic_cast<Tabs*> (child)) tabs = t; else find (*child); }
    };
    find (*ed);
    for (int t = 0; t < std::max (1, (int) rig.proc.info.tabs.size()); ++t)
    {
        if (tabs != nullptr && rig.proc.info.tabs.size() > 1) tabs->select (t);
        const auto image = ed->createComponentSnapshot (ed->getLocalBounds());
        auto f = outDir.getChildFile ("window " + juce::String (rig.proc.info.name) + (rig.proc.info.tabs.size() > 1 ? " " + juce::String (t + 1) : juce::String()) + ".png");
        f.deleteFile(); juce::FileOutputStream s (f); juce::PNGImageFormat().writeImageToStream (image, s);
    }
}

// Checks that every plugin has to pass.
static void general (const Entry& e)
{
    const auto& info = e.info();
    const juce::String key (e.key);
    std::cout << "\n===== " << info.name << " =====" << std::endl;
    Rig rig (e);
    const auto in = info.instrument ? Buf (2, (int) (4.0 * SR)) : wavOf (key, 4.0);
    juce::MidiBuffer notes;
    if (info.instrument)
        for (int k = 0; k < 8; ++k) { const int at = (int) (k * 0.5 * SR), note = 48 + (k * 5) % 24; notes.addEvent (juce::MidiMessage::noteOn (1, note, 0.8f), at); notes.addEvent (juce::MidiMessage::noteOff (1, note), at + (int) ((key == "Idol808" && k % 2 == 0 ? 0.6 : 0.4) * SR)); }

    if (key == "MakeRoom") { auto& s = MakeRoom::board()[31]; s.used = 1; s.group = 0; s.always = true; for (auto& q : s.level) q = 0.08f; }    // a singer that never stops
    if (key == "BuildUp") rig.home = 9.0;         // inside the last two bars
    if (key == "DropMaker") rig.home = 24.0;      // two bars before a new section
    for (int i = 0; i < rig.proc.getNumPrograms(); ++i)
    {
        rig.proc.setCurrentProgram (i);
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        const auto out = rig.run (in, 512, SR, notes);
        const double cpu = (juce::Time::getMillisecondCounterHiRes() - t0) / 40.0;
        const float peak = out.getMagnitude (0, out.getNumSamples());
        check (finite (out) && peak < 2.5f && rms (out) > -45.0 && cpu < 25.0, rig.proc.getProgramName (i) + ": level " + juce::String (rms (out), 1) + " dB, peak " + juce::String (db (peak), 1) + " dB, uses " + juce::String (cpu, 1) + "% of a core");
        writeWav (out, key + " " + juce::String (i + 1) + " " + rig.proc.getProgramName (i));
    }

    rig.neutral();
    const auto base = rig.run (in, 512, SR, notes);
    check (diffDb (base, rig.run (in, 512, SR, notes)) < -100.0, "two bounces are the same");
    check (finite (rig.run (in, 37, SR, notes)), "odd block sizes work");
    for (double rate : { 44100.0, 96000.0, 192000.0 })
    {
        juce::MidiBuffer m2; for (const auto n : notes) m2.addEvent (n.getMessage(), (int) (n.samplePosition * rate / SR));
        const auto o = rig.run (info.instrument ? Buf (2, (int) rate) : wavOf (key, 1.0, rate), 512, rate, m2);
        check (finite (o) && std::abs (rms (o, 0, 1.0e9, 0, rate) - rms (base, 0, 1.0)) < 6.0, juce::String (rate / 1000.0, 1) + " kHz sounds alike");
    }

    if (! info.instrument)
    {
        Buf quiet (2, (int) SR * 2); quiet.clear();
        if (key == "RainyDay" || key == "BackMeUp") rig.head.playing = false;      // these play by themselves, but only with the song
         check (rms (rig.run (quiet, 512, SR, {}, key == "NoteSurgeon" ? 100.0 : -1.0)) < -60.0, "silence in, silence out"); rig.head.playing = true;
        rig.set (info.mix == 1 ? "mix" : info.params[0].id, 0.0f);
        const auto off = rig.run (in);
        const int lat = rig.proc.getLatencySamples();
        if (info.mix > 0 || juce::String (info.params[0].id) == "amount")
            check (diffDb (in, off, lat) < (info.mix > 0 ? -100.0 : -26.0) || key == "WideEyes", "fully down it is your own sound, " + juce::String (lat) + " samples late as reported (" + juce::String (diffDb (in, off, lat), 0) + " dB off)");
        rig.neutral();
    }

    // Every control must do something, tried on the preset where it matters.
    juce::StringArray dead;
    for (size_t p = 0; p < info.params.size(); ++p)
    {
        const auto& q = info.params[p];
        bool works = false;
        for (int pr = 0; pr < rig.proc.getNumPrograms() && ! works; ++pr)
        {
            rig.proc.setCurrentProgram (pr);
            if (key == "SampleLab" && juce::String (q.id) == "mykey") rig.set ("matchkey", 1);
            if (key == "SampleLab" && juce::String (q.id) == "matchkey") rig.set ("mykey", 14);
            const auto a = rig.run (in, 512, SR, notes);
            const float now = rig.proc.apvts.getRawParameterValue (q.id)->load();
            rig.set (q.id, std::abs (now - q.maxValue) > std::abs (now - q.minValue) ? q.maxValue : q.minValue);
            if (juce::String (q.id) == "mykey") rig.set (q.id, 2);       // the lowest one shares its notes with A minor
            works = diffDb (a, rig.run (in, 512, SR, notes)) > -45.0;
        }
        if (! works) dead.add (q.name);
    }
    if (key == "MixBuddy") { dead.removeString ("Loudness goal"); dead.removeString ("Genre"); }   // these only change the tips
    if (key == "PitchMirror") dead.removeString ("Strict");      // this one only changes the picture
    if (key == "VibeMatch") { dead.removeString ("Width"); dead.removeString ("Biggest change"); }      // tested below
    if (key == "LyricPad") { dead.removeString ("One line lasts"); dead.removeString ("Lyrics start at"); }
    if (key == "NoteSurgeon") dead.removeString ("Slide");      // this singer never slides, tested below
    if (key == "CarTest") dead.removeString ("Off when exporting");      // tested below
    if (key == "AcidIdol") dead.removeString ("Scale");      // only for the New line button, tested below
    if (key == "AnythingKeys") dead.removeString ("While I hold");      // the test notes are too short, tested below
    if (key == "ArpAttack") dead.removeString ("Keep going");             // needs a key that is let go, tested below
    if (key == "MonsterGrowl") dead.removeString ("Glide");              // these two need notes that overlap, tested below
    if (key == "SlapHappy") dead.removeString ("Slide");
    if (key == "FingerPaint") dead.removeString ("Spring back");         // only for the mouse
    if (key == "RainyDay") dead.removeString ("Plays");                  // tested below
    if (key == "Oops") for (auto* q : { "Hear it volume", "Make it loud", "Cut the silence" }) dead.removeString (q);      // for the parts you drag, tested below
    if (key == "SideBySide") for (auto* q : { "Their volume", "I hear", "They start at", "Same loudness" }) dead.removeString (q);      // need a song, tested below
    if (key == "SongMap") for (auto* q : { "Thin builds", "Rising wind", "Boom", "Fade the end" }) dead.removeString (q);      // later in the song, tested below
    if (key == "BackMeUp") dead.removeString ("Loop");
    if (key == "PuppetStrings" || key == "Copycat" || key == "ChaosGoblin") dead.removeString ("String");      // moves other plugins, tested below
    if (key == "Ezempic") dead.removeString ("Tuck in the sides");      // the test singer has no sides, tested below
    if (key == "OneFinger") for (auto* q : { "First string", "Second string", "Third string", "Fourth string", "It moves" }) dead.removeString (q);
    if (key == "StimToy") for (auto* q : { "Keep my clicks", "In time" }) dead.removeString (q);      // tested below
    if (key == "SpecialInterest" || key == "LineThemUp") dead.removeString ("Play");      // tested below
    if (key == "BodyDouble") dead.clear();      // it only makes sound after Start, tested below
    if (key == "ComfortZone") dead.removeString ("This is silence");      // the test song is never that quiet, tested below
    if (key == "FlipIt") dead.removeString ("New every");
    if (key == "RobotPopstar") dead.removeString ("Words start again");      // tested below
    check (dead.isEmpty(), dead.isEmpty() ? "every control changes the sound" : "these controls do nothing: " + dead.joinIntoString (", "));

    // One broken number from another plugin must not silence this one for good.
    if (! info.instrument)
    {
        rig.neutral(); const auto good = rig.run (in, 512, SR, notes); Buf hurt (in); hurt.setSample (0, 2000, std::numeric_limits<float>::quiet_NaN()); hurt.setSample (1, 2001, std::numeric_limits<float>::infinity());
        const auto o = rig.run (hurt, 512, SR, notes); check (finite (o) && std::abs (rms (o, 2.0, 4.0) - rms (good, 2.0, 4.0)) < 6.0, "it survives broken numbers from another plugin");
    }
    // A preset can not ask for a control that is not there.
    {
        juce::StringArray empty; for (auto& q : info.presets) for (auto& s : q.settings) if (rig.proc.apvts.getParameter (s.first) == nullptr) empty.add (juce::String (q.name) + " " + s.first);
        check (empty.isEmpty(), empty.isEmpty() ? "every preset uses controls that exist" : "unknown controls: " + empty.joinIntoString (", "));
    }

    // Saving.
    rig.neutral();
    for (size_t p = 0; p < info.params.size(); ++p) rig.set (info.params[p].id, lerp (info.params[p].minValue, info.params[p].maxValue, 0.37f));
    juce::MemoryBlock mb; rig.proc.getStateInformation (mb);
    Rig other (e); other.proc.setStateInformation (mb.getData(), (int) mb.getSize());
    bool same = true;
    for (auto& q : info.params) same = same && std::abs (rig.proc.apvts.getRawParameterValue (q.id)->load() - other.proc.apvts.getRawParameterValue (q.id)->load()) < 0.01f * (q.maxValue - q.minValue + 0.01f);
    check (same, "settings come back after saving");
    for (int k = 0; k < 6; ++k) { rig.proc.surpriseMe(); const auto o = rig.run (in, 512, SR, notes); if (! finite (o) || o.getMagnitude (0, o.getNumSamples()) > 4.0f) { check (false, "Surprise me makes a safe sound"); break; } }

    rig.neutral();
    rig.run (in, 512, SR, notes);
    snapshots (rig);
}

#include "FxSpecific.h"
#include "FxSpecific2.h"
#include "Showcase.h"
#include "Showcase2.h"
#include "Showcase3.h"
#include "Showcase4.h"
#include "Showcase5.h"
#include "Showcase6.h"
#include "Showcase7.h"

int main (int argc, char** argv)
{
    heardkey::keepPrivate = true;
    unlock::shop().secret = {};       // a shop build has a lock, and the tests listen for longer than a minute
    strings::keepPrivate = true;      // the tests leave the real strings alone
    juce::ScopedJuceInitialiser_GUI gui;
    outDir = juce::File::getCurrentWorkingDirectory().getChildFile (argc > 1 ? argv[1] : "fx-renders");
    outDir.createDirectory();
    const juce::String only (argc > 2 ? argv[2] : "");
    // FxTests <folder> try <song>: put a real song through Sample Lab and listen to the results.
    if (only == "try" && argc > 3)
    {
        for (auto& e : allPlugins()) if (juce::String (e.key) == "SampleLab")
        {
            Rig r (e, false); auto& lab = dynamic_cast<SampleLab&> (*r.proc.engine);
            lab.loadFile (juce::File::getCurrentWorkingDirectory().getChildFile (argv[3])); lab.waitUntilReady();
            const auto s = lab.current(); if (s == nullptr) { std::cout << lab.message() << std::endl; return 1; }
            std::cout << s->name << ": " << s->facts.bpm << " bpm, " << lab::keyName (s->facts.key, s->facts.minor) << ", first beat " << s->facts.firstBeat << ", " << s->audio.hits.size() << " hits, " << s->audio.length / 44100.0 << " s, split " << s->split << std::endl;
            for (int k = 0; k < 4; ++k) { auto b = lab.stem (k); std::cout << "  " << lab::kStemNames[k] << " " << db (b.getRMSLevel (0, 0, b.getNumSamples())) << " dB" << std::endl; writeWavFile (b, 44100.0, outDir.getChildFile ("try " + juce::String (lab::kStemNames[k]) + ".wav")); }
            lab.lastLevelsForTest ({ 1, 0, 0, 1 }); lab.findMelody (1); lab.waitUntilReady(); std::cout << "  " << lab.message() << std::endl;
            r.set ("play", 2); r.head.bpm = std::round (s->facts.bpm * 1.12); writeWav (r.run (Buf (2, (int) (10 * SR))), "try faster"); snapshots (r);
        }
        return 0;
    }
    // FxTests <folder> apply <Plugin> <preset> <in.wav> <out.wav> [id=value ...]: run a sound file through one plugin.
    // bpm=125 sets the speed of the song. notes=60@4:8,62@12:1 plays an instrument (note@beat:length). vocal=<file> gives Make Room a vocal to listen to.
    if (only == "apply" && argc > 6)
    {
        juce::AudioFormatManager fm; fm.registerBasicFormats(); std::unique_ptr<juce::AudioFormatReader> rd (fm.createReaderFor (juce::File::getCurrentWorkingDirectory().getChildFile (argv[5]))); if (rd == nullptr) return 1;
        Buf in (2, (int) rd->lengthInSamples); rd->read (&in, 0, in.getNumSamples(), 0, true, true); const double rate = rd->sampleRate;
        for (auto& e : allPlugins()) if (juce::String (e.key) == argv[3])
        {
            Rig r (e, false); r.proc.setCurrentProgram (std::atoi (argv[4])); juce::String tune, vocal;
            for (int k = 7; k < argc; ++k) { const juce::String a (argv[k]), value = a.fromFirstOccurrenceOf ("=", false, false); if (a.startsWith ("bpm=")) { r.head.bpm = value.getDoubleValue(); continue; } if (a.startsWith ("notes=")) { tune = value; continue; } if (a.startsWith ("vocal=")) { vocal = value; continue; } r.set (a.upToFirstOccurrenceOf ("=", false, false).toRawUTF8(), a.fromFirstOccurrenceOf ("=", false, false).getFloatValue()); }
            Buf pad (2, in.getNumSamples() + lateness (r, rate)); pad.clear(); for (int c = 0; c < 2; ++c) pad.copyFrom (c, 0, in, c, 0, in.getNumSamples()); 
            juce::MidiBuffer notes; const double beat = 60.0 / r.head.bpm * rate; for (auto& t : juce::StringArray::fromTokens (tune, ",", "")) { const int note = t.getIntValue(); const double at = t.fromFirstOccurrenceOf ("@", false, false).getDoubleValue(), len = t.fromFirstOccurrenceOf (":", false, false).getDoubleValue(); notes.addEvent (juce::MidiMessage::noteOn (1, note, 0.9f), (int) (at * beat)); notes.addEvent (juce::MidiMessage::noteOff (1, note), (int) ((at + len) * beat)); }
            Buf all; std::unique_ptr<juce::AudioFormatReader> sung (vocal.isEmpty() ? nullptr : fm.createReaderFor (juce::File::getCurrentWorkingDirectory().getChildFile (vocal)));
            if (sung == nullptr) all = r.run (pad, 512, rate, notes, 0.0);
            else      // two copies side by side, as in a real project
            {
                Rig v (e, false); v.proc.setCurrentProgram (4); v.proc.setPlayConfigDetails (2, 2, rate, 512); v.proc.prepareToPlay (rate, 512); all.setSize (2, pad.getNumSamples()); all.clear(); juce::MidiBuffer none;
                for (int i = 0; i + 512 <= pad.getNumSamples(); i += 512) { Buf a (2, 512), b (2, 512); a.clear(); sung->read (&a, 0, 512, i, true, true); for (int c = 0; c < 2; ++c) b.copyFrom (c, 0, pad, c, i, 512); v.proc.processBlock (a, none); r.proc.processBlock (b, none); for (int c = 0; c < 2; ++c) all.copyFrom (c, i, b, c, 0, 512); }
            }
            Buf o (2, in.getNumSamples()); for (int c = 0; c < 2; ++c) o.copyFrom (c, 0, all, c, r.proc.getLatencySamples(), o.getNumSamples()); writeWavFile (o, rate, juce::File::getCurrentWorkingDirectory().getChildFile (argv[6]));
        }
        return 0;
    }
    if (only == "review" && argc > 4)      // see Review.h
    {
        const auto v = review::open (argv[3], 30.0, 8.0), m = review::open (argv[4], 30.0, 8.0);
        for (auto& e : allPlugins()) if (argc < 6 || juce::String (e.key) == argv[5]) { Rig r (e); review::look (r.proc, e.key, r.proc.info.instrument, singsOnly (e.key), v, m); }
        return 0;
    }
    // FxTests <folder> catalogue: writes what every plugin says about itself to catalogue.json.
    if (only == "catalogue")
    {
        juce::Array<juce::var> all; for (auto& e : allPlugins())
        {
            const auto& i = e.info(); auto* o = new juce::DynamicObject(); juce::Array<juce::var> params, presets; for (auto& p : i.params) { auto* q = new juce::DynamicObject(); q->setProperty ("name", p.name); q->setProperty ("does", p.description); params.add (q); } for (auto& p : i.presets) { auto* q = new juce::DynamicObject(); q->setProperty ("name", p.name); q->setProperty ("does", p.description); presets.add (q); }
            o->setProperty ("key", e.key); o->setProperty ("name", i.name); o->setProperty ("tagline", i.tagline); o->setProperty ("instrument", i.instrument); o->setProperty ("params", params); o->setProperty ("presets", presets); all.add (o);
        }
        outDir.getChildFile ("catalogue.json").replaceWithText (juce::JSON::toString (all)); return 0;
    }
    // FxTests <folder> stress <song>: only the busy part of the Sample Lab test, for thread checkers.
    if (only == "stress" && argc > 3) { for (auto& e : allPlugins()) if (juce::String (e.key) == "SampleLab") stress (e, juce::File::getCurrentWorkingDirectory().getChildFile (argv[3])); return failures; }
    if (only == "showcase") { showcase(); return 0; }
    if (only == "showcase2") { showcase2(); return 0; }
    if (only.startsWith ("say="))        // Robot Popstar says these words in four ways
    {
        for (int k = 0; k < 4; ++k) for (auto& e : allPlugins()) if (juce::String (e.key) == "RobotPopstar")
        {
            Rig r (e); auto& s = dynamic_cast<RobotPopstar&> (*r.proc.engine); s.setText (only.substring (4)); const int count = (int) s.script()->syllables.size(); r.set ("echo", 0); r.set ("room", 0); juce::MidiBuffer m; double len = 3.0;
            if (k == 0 || k == 3) { r.set ("each", 2); r.set ("friends", 0); r.set ("size", k == 3 ? 85.0f : 0.0f); if (k == 3) r.set ("octave", 2); const int note = k == 3 ? 62 : 48; double at = 0.1; bool fresh = true; for (auto& y : s.script()->syllables) { if (fresh) { m.addEvent (juce::MidiMessage::noteOn (1, note, 0.9f), (int) (at * SR)); fresh = false; } at += 0.25; if (y.lastOfLine) { m.addEvent (juce::MidiMessage::noteOff (1, note), (int) ((at + 0.1) * SR)); at += 0.4; fresh = true; } } len = at + 0.6; }
            else { static const int tune[] = { 57, 60, 62, 64, 62, 60, 57, 55 }; const double step = k == 1 ? 0.4 : 0.26; for (int q = 0; q < count; ++q) { m.addEvent (juce::MidiMessage::noteOn (1, tune[q % 8], 0.9f), (int) ((0.1 + q * step) * SR)); m.addEvent (juce::MidiMessage::noteOff (1, tune[q % 8]), (int) ((0.1 + (q + 0.95) * step) * SR)); } len = count * step + 1.0; }
            const char* names[] = { "talk", "slow", "fast", "tiny" }; r.head.playing = false; writeWav (r.run (Buf (2, (int) (len * SR)), 512, SR, m), juce::String ("say ") + names[k]);
        }
        return 0;
    }
    if (only.startsWith ("notes="))       // prints the pitch and the notes Note Surgeon finds in a sound file
    {
        juce::AudioBuffer<float> b; if (! readSound (juce::File (only.substring (6)), b, SR, 400.0)) return 1;
        notes::Take t; t.rate = SR; for (int c = 0; c < 2; ++c) t.audio[c].assign (b.getReadPointer (c), b.getReadPointer (c) + b.getNumSamples());
        notes::study (t); for (float p : t.pitch) std::cout << p << "\n";
        std::cout << "notes\n"; for (auto& n : notes::findNotes (t)) std::cout << n.s0 << " " << n.s1 << " " << n.found << "\n";
        for (int k = 0; k < 4; ++k) for (auto& e : allPlugins()) if (juce::String (e.key) == "NoteSurgeon")        // and sings it back in four ways
        {
            Rig r (e, false); auto& s = dynamic_cast<NoteSurgeon&> (*r.proc.engine); s.learnBuffer (b, SR); r.proc.setCurrentProgram (k == 1 ? 2 : 1); if (k == 0) r.set ("shift", 5);
            if (k == 2) r.set ("shift", -12);
            if (k == 3) r.set ("size", 5);
            const char* names[] = { "up 5", "robot", "down 12", "tiny" }; writeWav (r.run (b), juce::String ("real ") + names[k]);
        }
        return 0;
    }
    if (only == "surgeonthreads")         // sound on one thread, everything a person can click on another. For the thread sanitizer.
    {
        for (auto& e : allPlugins()) if (juce::String (e.key) == "NoteSurgeon")
        {
            Rig r (e, false); auto& s = dynamic_cast<NoteSurgeon&> (*r.proc.engine); const auto in = voice (4.0); s.learnBuffer (in, SR); r.proc.setPlayConfigDetails (2, 2, SR, 256); r.proc.prepareToPlay (SR, 256);
            std::atomic<bool> stop { false }, rolling { true }; std::atomic<int> blocks { 0 }, bad { 0 };
            std::thread sound ([&] { int at = 0; while (! stop) { Buf b (2, 256); juce::MidiBuffer m; for (int c = 0; c < 2; ++c) b.copyFrom (c, 0, in, c, at, 256); r.head.playing = rolling; r.head.ppq = at / SR * 2.0; r.proc.processBlock (b, m); if (! finite (b)) ++bad; at += 256; if (at + 256 > in.getNumSamples()) at = 0; ++blocks; juce::Thread::sleep (1); } });
            juce::Random g (4); juce::MemoryBlock mb; int learned = 0;
            for (int k = 0; k < 160; ++k)
            {
                const auto now = s.sheet(); const int n = now != nullptr ? (int) now->notes.size() : 0;
                if (n > 2) { const auto which = (size_t) g.nextInt (n); s.edit ([&] (std::vector<notes::Note>& x) { if (which < x.size()) { x[which].pitch = 50.0f + g.nextFloat() * 20.0f; x[which].stutter = 1 + g.nextInt (4); } }); s.cut (g.nextInt (n), now->notes[which].s0 + 0.1); }
                if (k % 5 == 0) s.undo();
                if (k % 7 == 0) s.redo();
                if (k % 6 == 0) { r.set ("harmony", (float) g.nextInt (7)); r.set ("tight", (float) g.nextInt (100)); r.proc.getStateInformation (mb); }
                if (k % 40 == 20) { s.startListening(); for (int q = 0; q < 60; ++q) { s.service(); juce::Thread::sleep (5); } rolling = false; juce::Thread::sleep (20); s.service(); s.stopListening(); s.waitUntilReady(); rolling = true; ++learned; }
                if (k % 40 == 35) { r.proc.setStateInformation (mb.getData(), (int) mb.getSize()); if (k > 80) s.waitUntilReady(); }
                if (k % 9 == 0) { rolling = false; juce::Thread::sleep (3); s.hearFrom (0.1, 0.5); juce::Thread::sleep (6); rolling = true; }
                juce::Thread::sleep (4);
            }
            s.waitUntilReady(); stop = true; sound.join(); check (bad == 0 && blocks > 200 && learned == 4 && s.sheet() != nullptr, "sound and editing at the same time, " + juce::String (blocks.load()) + " blocks");
        }
        return failures;
    }
    if (only == "jukebox") { jukebox (argc > 3 ? argv[3] : ""); return failures; }
    if (only == "showcase6") { showcase6(); return 0; }
    if (only == "showcase5") { showcase5(); return 0; }
    if (only == "showcase4") { showcase4(); return 0; }
    if (only == "showcase3") { showcase3(); return 0; }
    int ran = 0;
    for (auto& e : allPlugins())
    {
        if (only == "list") { std::cout << e.key << std::endl; ++ran; continue; }
        if (only.isNotEmpty() && only != e.key) continue;
        ++ran;
        general (e);
        specific (e);
        specific2 (e);
    }
    if (ran == 0) check (false, "there is a plugin called " + only);
    if (only != "list") std::cout << (failures == 0 ? "\nAll checks passed." : "\n" + std::to_string (failures) + " check(s) failed.") << std::endl;
    return failures == 0 ? 0 : 1;
}
