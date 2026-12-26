#pragma once
// A tougher look at one plugin with real recordings. It prints numbers to compare, it does not pass or fail.
//   FxTests <folder> review <voice.wav> <song.wav> [plugin key]     MSGTests <folder> review <voice.wav> <song.wav> [plugin]
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_dsp/juce_dsp.h>
#include <iostream>

namespace review
{
using Buf = juce::AudioBuffer<float>;
constexpr double kRate = 48000.0;
inline double dB (double g) { return 20.0 * std::log10 (std::max (g, 1.0e-9)); }

struct Head : juce::AudioPlayHead
{
    double bpm = 140.0, ppq = 0.0; bool playing = true;
    juce::Optional<PositionInfo> getPosition() const override
    { PositionInfo p; p.setBpm (bpm); p.setPpqPosition (ppq); p.setTimeInSeconds (ppq * 60.0 / bpm); p.setTimeInSamples ((juce::int64) (ppq * 60.0 / bpm * kRate)); p.setIsPlaying (playing); p.setTimeSignature (juce::AudioPlayHead::TimeSignature { 4, 4 }); return p; }
};

inline Buf open (const juce::String& path, double from, double sec)
{
    juce::AudioFormatManager fm; fm.registerBasicFormats(); std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (juce::File::getCurrentWorkingDirectory().getChildFile (path)));
    Buf out (2, (int) (sec * kRate)); out.clear(); if (r == nullptr) { std::cout << "no file " << path << std::endl; return out; }
    Buf in (2, (int) (sec * r->sampleRate) + 16); r->read (&in, 0, in.getNumSamples(), (juce::int64) (from * r->sampleRate), true, true);
    for (int c = 0; c < 2; ++c) { juce::LagrangeInterpolator l; l.process (r->sampleRate / kRate, in.getReadPointer (c), out.getWritePointer (c), out.getNumSamples()); }
    return out;
}

// Loudness the way streaming services count it.
inline double loud (const Buf& b, bool mono = false)
{
    using C = juce::dsp::IIR::Coefficients<float>; std::vector<double> blocks; const int n = b.getNumSamples(), size = (int) (0.4 * kRate), hop = size / 4; std::vector<double> p ((size_t) n);
    for (int c = 0; c < (mono ? 1 : 2); ++c)
    {
        juce::dsp::IIR::Filter<float> hs (C::makeHighShelf (kRate, 1681.0f, 0.7071f, juce::Decibels::decibelsToGain (4.0f))), hp (C::makeHighPass (kRate, 38.0f, 0.5f));
        for (int i = 0; i < n; ++i) { const float x = mono ? 0.5f * (b.getSample (0, i) + b.getSample (1, i)) : b.getSample (c, i), y = hp.processSample (hs.processSample (x)); p[(size_t) i] += (mono ? 2.0 : 1.0) * (double) y * y; }
    }
    for (int s = 0; s + size <= n; s += hop) { double e = 0.0; for (int i = s; i < s + size; ++i) e += p[(size_t) i]; blocks.push_back (e / size); }
    auto mean = [&] (double gate) { double s = 0.0; int k = 0; for (double e : blocks) if (e > gate) { s += e; ++k; } return k ? s / k : 1.0e-12; };
    const double first = mean (1.0e-7); return -0.691 + 10.0 * std::log10 (mean (first * 0.1));
}
inline double above (const Buf& b, float hz) { double e = 1.0e-12, all = 1.0e-12; for (int c = 0; c < 2; ++c) { juce::dsp::IIR::Filter<float> f (juce::dsp::IIR::Coefficients<float>::makeHighPass (kRate, hz)), g (f.coefficients); for (int i = 0; i < b.getNumSamples(); ++i) { const float x = b.getSample (c, i), y = g.processSample (f.processSample (x)); e += y * y; all += x * x; } } return 10.0 * std::log10 (e / all); }
inline bool fine (const Buf& b, int from = 0) { for (int c = 0; c < b.getNumChannels(); ++c) for (int i = from; i < b.getNumSamples(); ++i) if (! std::isfinite (b.getSample (c, i))) return false; return true; }
inline double level (const Buf& b, double from, double to) { double e = 0.0; const int s = (int) (from * kRate), n = std::min (b.getNumSamples(), (int) (to * kRate)); for (int c = 0; c < 2; ++c) for (int i = s; i < n; ++i) e += b.getSample (c, i) * b.getSample (c, i); return 10.0 * std::log10 (e / std::max (1, 2 * (n - s)) + 1.0e-14); }

// How far a click at `at` sticks out above the sound just before and after it. Looks above 6 kHz in 1.3 ms pieces.
inline std::pair<double, double> click (const Buf& b, double at, double len = 0.12)
{
    double worst = -200.0, worstLevel = -200.0;
    for (int c = 0; c < 2; ++c)
    {
        juce::dsp::IIR::Filter<float> f (juce::dsp::IIR::Coefficients<float>::makeHighPass (kRate, 6000.0f)), g (f.coefficients); std::vector<double> e; double s = 0.0; const int from = (int) ((at - 0.7) * kRate), to = std::min (b.getNumSamples(), (int) ((at + 1.4) * kRate)); if (from < 0) return { 0, -200 };
        for (int i = from; i < to; ++i) { const float y = g.processSample (f.processSample (b.getSample (c, i))); s += y * y; if ((i - from) % 64 == 63) { e.push_back (10.0 * std::log10 (s / 64.0 + 1.0e-13)); s = 0.0; } }
        const auto idx = [&] (double t) { return (size_t) juce::jlimit (0, (int) e.size() - 1, (int) ((t - at + 0.7) * kRate / 64.0)); };
        double usual = -130.0, hit = -130.0; for (size_t k = idx (at - 0.5); k < idx (at - 0.01); ++k) usual = std::max (usual, e[k]); for (size_t k = idx (at + 0.6); k < e.size(); ++k) usual = std::max (usual, e[k]); for (size_t k = idx (at - 0.005); k < idx (at + len); ++k) hit = std::max (hit, e[k]);
        if (hit - std::max (usual, -80.0) > worst) { worst = hit - std::max (usual, -80.0); worstLevel = hit; }
    }
    return { worst, worstLevel };
}

// Crackle while a knob turns: the loudest 1.3 ms pieces above 6 kHz, compared with the middle ones around them.
inline std::pair<double, double> turn (const Buf& b, double from, double to)
{
    double worst = -200.0, lev = -200.0;
    for (int c = 0; c < 2; ++c)
    {
        juce::dsp::IIR::Filter<float> f (juce::dsp::IIR::Coefficients<float>::makeHighPass (kRate, 6000.0f)), g (f.coefficients); std::vector<double> e; double s = 0.0; const int last = std::min (b.getNumSamples(), (int) ((to + 0.05) * kRate));
        for (int i = 0; i < last; ++i) { const float y = g.processSample (f.processSample (b.getSample (c, i))); s += y * y; if (i % 64 == 63) { if (i > (int) (from * kRate)) e.push_back (10.0 * std::log10 (s / 64.0 + 1.0e-13)); s = 0.0; } }
        for (size_t k = 0; k + 32 <= e.size(); k += 16) { std::vector<double> w (e.begin() + (long) k, e.begin() + (long) k + 32); std::sort (w.begin(), w.end()); const double over = w[29] - std::max (-80.0, w[12]); if (over > worst) { worst = over; lev = w[29]; } }
    }
    return { worst, lev };
}

struct Bench
{
    juce::AudioProcessor& p; Head head; bool plays; double slowest = 0.0, cpu = 0.0;
    Bench (juce::AudioProcessor& q, bool instrument) : p (q), plays (instrument) { p.setPlayHead (&head); }
    ~Bench() { p.setPlayHead (nullptr); }
    Buf run (const Buf& in, int block = 512, juce::MidiBuffer notes = {}, std::function<void (int)> before = {}, double start = 0.0)
    {
        p.setPlayConfigDetails (plays ? 0 : 2, 2, kRate, block); p.prepareToPlay (kRate, block);
        const int n = in.getNumSamples(), chans = std::max (2, std::max (p.getTotalNumInputChannels(), p.getTotalNumOutputChannels())); Buf out (2, n); Buf b (chans, block); std::vector<double> times; double all = 0.0;
        for (int s = 0; s < n; s += block)
        {
            const int len = std::min (block, n - s); b.setSize (chans, len, false, false, true); b.clear(); juce::MidiBuffer m; m.addEvents (notes, s, len, -s); if (before) before (s);
            if (! plays) for (int c = 0; c < 2; ++c) b.copyFrom (c, 0, in, c, s, len);
            head.ppq = start + s / kRate * head.bpm / 60.0;
            const auto t = juce::Time::getHighResolutionTicks(); p.processBlock (b, m); const double sec = juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - t); times.push_back (sec / (block / kRate)); all += sec;
            for (int c = 0; c < 2; ++c) out.copyFrom (c, s, b, c, 0, len);
        }
        std::sort (times.begin(), times.end()); slowest = 100.0 * times[(size_t) ((double) (times.size() - 1) * 0.99)]; cpu = 100.0 * all / (n / kRate); return out;
    }
};

inline void row (juce::StringArray a) { std::cout << a.joinIntoString ("\t") << std::endl; }
inline juce::String f1 (double x) { return juce::String (x, 1); }

inline void look (juce::AudioProcessor& p, const juce::String& key, bool instrument, bool voiceOnly, const Buf& voice, const Buf& song)
{
    Bench b (p, instrument); const auto& main = voiceOnly ? voice : song;
    juce::MidiBuffer tune; Buf none (2, (int) (8 * kRate)); none.clear();
    if (instrument) { static const int notes[] = { 57, 60, 64, 69, 57, 53, 60, 65, 48, 55, 60, 64 }; for (int k = 0; k < 12; ++k) { const int at = (int) (k * 0.4286 * kRate); tune.addEvent (juce::MidiMessage::noteOn (1, notes[k], 0.8f), at); tune.addEvent (juce::MidiMessage::noteOff (1, notes[k]), at + (int) (0.38 * kRate)); } for (int n : { 45, 57, 60, 64 }) { tune.addEvent (juce::MidiMessage::noteOn (1, n, 0.9f), (int) (5.3 * kRate)); tune.addEvent (juce::MidiMessage::noteOff (1, n), (int) (7.0 * kRate)); } }

    // Every preset on a real voice and a real song.
    for (int i = 0; i < p.getNumPrograms(); ++i)
        for (int k = 0; k < (instrument ? 1 : 2); ++k)
        {
            const auto& in = instrument ? none : k == 0 ? voice : song; p.setCurrentProgram (i); const auto o = b.run (in, 512, tune, {}, 32.0);
            const double was = instrument ? 0.0 : loud (in), now = loud (o); int over = 0; double dc = 0.0; for (int c = 0; c < 2; ++c) { double m = 0.0; for (int j = 0; j < o.getNumSamples(); ++j) { over += std::abs (o.getSample (c, j)) > 1.0f; m += o.getSample (c, j); } dc = std::max (dc, std::abs (m / o.getNumSamples())); }
            row ({ "PRESET", key, p.getProgramName (i), instrument ? "notes" : k == 0 ? "voice" : "song", f1 (now), f1 (now - was), f1 (dB (o.getMagnitude (0, o.getNumSamples()))), juce::String (100.0 * over / o.getNumSamples(), 3), f1 (dB (dc)), f1 (above (o, 8000.0f) - (instrument ? 0.0 : above (in, 8000.0f))), f1 (loud (o, true) - now - (instrument ? 0.0 : loud (in, true) - was)), f1 (dB (o.getRMSLevel (0, 0, o.getNumSamples())) - dB (o.getRMSLevel (1, 0, o.getNumSamples()))), f1 (b.cpu), f1 (b.slowest), juce::String (p.getLatencySamples()), fine (o) ? "ok" : "BROKEN" });
        }

    // Sound, then a long silence. Then sound with one broken number in it.
    p.setCurrentProgram (0);
    if (! instrument)
    {
        Buf x (2, (int) (16 * kRate)); x.clear(); for (int c = 0; c < 2; ++c) x.copyFrom (c, 0, main, c, 0, (int) (4 * kRate)); for (int i = 0; i < p.getNumPrograms(); ++i) { p.setCurrentProgram (i); const auto o = b.run (x); row ({ "TAIL", key, p.getProgramName (i), f1 (level (o, 6, 8)), f1 (level (o, 14, 16)) }); }
        p.setCurrentProgram (0); Buf y (main); y.setSample (0, 24000, std::numeric_limits<float>::quiet_NaN()); y.setSample (1, 24001, std::numeric_limits<float>::infinity()); auto o = b.run (y); row ({ "BADIN", key, fine (o, 24000 + 48000) ? "recovers" : "DEAD", f1 (level (o, 5, 8)), f1 (level (b.run (main), 5, 8)) });
        Buf h (main); h.applyGain (0.98f / std::max (0.01f, main.getMagnitude (0, main.getNumSamples())) * 2.0f); o = b.run (h); row ({ "HOT", key, f1 (dB (h.getMagnitude (0, h.getNumSamples()))), f1 (dB (o.getMagnitude (0, o.getNumSamples()))), fine (o) ? "ok" : "BROKEN" });
        const auto a = b.run (main, 512), s = b.run (main, 64), l = b.run (main, 2048); auto apart = [&] (const Buf& u, const Buf& v) { double d = 0, e = 1e-12; for (int c = 0; c < 2; ++c) for (int i = 0; i < u.getNumSamples(); ++i) { const double q = u.getSample (c, i) - v.getSample (c, i); d += q * q; e += u.getSample (c, i) * u.getSample (c, i); } return 10.0 * std::log10 (d / e + 1e-14); }; row ({ "BLOCKS", key, f1 (apart (a, s)), f1 (apart (a, l)) });
    }
    else
    {
        juce::MidiBuffer m; for (int n : { 48, 55, 60, 64, 67, 72 }) { m.addEvent (juce::MidiMessage::noteOn (1, n, 1.0f), 100); m.addEvent (juce::MidiMessage::noteOff (1, n), (int) (2 * kRate)); } Buf z (2, (int) (14 * kRate)); z.clear();
        for (int i = 0; i < p.getNumPrograms(); ++i) { p.setCurrentProgram (i); b.head.playing = false; const auto o = b.run (z, 512, m); b.head.playing = true; row ({ "CHORD", key, p.getProgramName (i), f1 (dB (o.getMagnitude (0, o.getNumSamples()))), f1 (level (o, 0.2, 2)), f1 (level (o, 12, 14)), f1 (b.cpu), f1 (b.slowest) }); }
    }

    // Changing things while a steady note plays. A click is a mistake you hear at once.
    Buf steady (2, (int) (3.2 * kRate)); juce::MidiBuffer hold; for (int c = 0; c < 2; ++c) for (int i = 0; i < steady.getNumSamples(); ++i) steady.setSample (c, i, 0.2f * (float) (std::sin (6.283185307 * 220.0 * i / kRate) + 0.4 * std::sin (6.283185307 * 440.0 * i / kRate + 1.0) + 0.2 * std::sin (6.283185307 * 660.0 * i / kRate)));
    if (instrument) hold.addEvent (juce::MidiMessage::noteOn (1, 57, 0.8f), 100);
    const int when = (int) (1.5 * kRate) / 512 * 512; const double at = when / kRate;
    p.setCurrentProgram (0);
    auto& ps = p.getParameters();
    for (int q = 0; q < ps.size(); ++q)
    {
        auto* par = ps[q]; double worst = -200, lev = -200; juce::String way; p.setCurrentProgram (0); const float home = par->getValue(); int lat0 = -1, lat1 = -1;
        for (int d = 0; d < 2; ++d)
        {
            p.setCurrentProgram (0); par->setValueNotifyingHost (d ? 1.0f : 0.0f); const auto o = b.run (steady, 512, hold, [&] (int s) { if (s == when) par->setValueNotifyingHost (d ? 0.0f : 1.0f); if (s == 0) lat0 = p.getLatencySamples(); }); lat1 = p.getLatencySamples();
            const auto k = click (o, at); if (k.first > worst) { worst = k.first; lev = k.second; way = d ? "down" : "up"; }
        }
        if (! par->isDiscrete())      // turning it like a hand does, from one end to the other in 0.7 seconds
        {
            double zip = -200, zl = -200; for (int d = 0; d < 2; ++d) { p.setCurrentProgram (0); par->setValueNotifyingHost ((float) d); const auto o = b.run (steady, 512, hold, [&] (int s) { if (s >= when) { const float t = std::min (1.0f, (float) (s - when) / (0.7f * (float) kRate)); par->setValueNotifyingHost (d ? 1.0f - t : t); } }); const auto k = turn (o, at, at + 0.7); if (k.first > zip) { zip = k.first; zl = k.second; } }
            row ({ "DRAG", key, par->getName (60), f1 (zip), f1 (zl) });
        }
        double most = -200, least = 200; for (float v : { 0.0f, 0.5f, 1.0f }) { p.setCurrentProgram (0); par->setValueNotifyingHost (v); const double l = loud (b.run (instrument ? none : main, 512, tune)); most = std::max (most, l); least = std::min (least, l); }
        p.setCurrentProgram (0); const double base = loud (b.run (instrument ? none : main, 512, tune)); par->setValueNotifyingHost (home);
        row ({ "KNOB", key, par->getName (60), f1 (worst), f1 (lev), way, f1 (least - base), f1 (most - base), lat0 == lat1 ? "same" : "LATENCY " + juce::String (lat0) + ">" + juce::String (lat1) });
    }
    for (int i = 1; i < p.getNumPrograms(); ++i) { p.setCurrentProgram (0); const auto o = b.run (steady, 512, hold, [&] (int s) { if (s == when) p.setCurrentProgram (i); }); const auto k = click (o, at); row ({ "SWITCH", key, p.getProgramName (i), f1 (k.first), f1 (k.second) }); }
    p.setCurrentProgram (0);
    { auto o = b.run (steady, 512, hold, [&] (int s) { b.head.playing = s < when; }); b.head.playing = true; auto k = click (o, at); row ({ "STOP", key, f1 (k.first), f1 (k.second) }); o = b.run (steady, 512, hold, [&] (int s) { b.head.playing = s >= when; }); b.head.playing = true; k = click (o, at); row ({ "START", key, f1 (k.first), f1 (k.second) }); }
}
} // namespace review
