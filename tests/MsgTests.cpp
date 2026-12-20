// Runs every preset of MSG and MSG Master on made-up audio, checks the results,
// and writes WAV files and pictures of both windows so a person can listen and look.
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include "vocal/VocalProcessor.h"
#include "vocal/VocalEditor.h"
#include "master/MasterProcessor.h"
#include "master/MasterEditor.h"

static constexpr double SR = 48000.0;
static int failures = 0;

static void check (bool ok, const juce::String& what)
{
    std::cout << (ok ? "  PASS  " : "  FAIL  ") << what << std::endl;
    if (! ok) ++failures;
}

// A buzzy "ah / ee" voice with note steps, plus some S sounds.
// steady = one held note at baseMidi + detune.
static juce::AudioBuffer<float> makeVoice (double seconds, float detuneCents, bool steady, int baseMidi = 69)
{
    const int n = (int) (seconds * SR);
    juce::AudioBuffer<float> b (1, n);
    b.clear();
    const int notes[] = { 69, 71, 73, 76, 73, 71, 69, 66 };
    const double noteLen = 0.45;
    juce::Random rnd (1);
    double phase = 0.0;
    juce::dsp::IIR::Filter<float> f1, f2, f3, sHp;
    auto setF = [] (juce::dsp::IIR::Filter<float>& f, float hz, float q)
    { f.coefficients = juce::dsp::IIR::Coefficients<float>::makeBandPass (SR, hz, q); };
    sHp.coefficients = juce::dsp::IIR::Coefficients<float>::makeHighPass (SR, 5500.0f);
    float* d = b.getWritePointer (0);
    int lastNote = -1;
    for (int i = 0; i < n; ++i)
    {
        const double t = i / SR;
        const int k = steady ? 0 : (int) (t / noteLen) % 8;
        if (k != lastNote)
        {
            lastNote = k;
            const bool ah = (k % 2) == 0;
            setF (f1, ah ? 700.0f : 300.0f, 6.0f);
            setF (f2, ah ? 1220.0f : 2300.0f, 8.0f);
            setF (f3, ah ? 2600.0f : 3000.0f, 10.0f);
        }
        const double midi = (steady ? baseMidi : notes[k]) + detuneCents / 100.0 + 0.08 * std::sin (2.0 * juce::MathConstants<double>::pi * 5.0 * t);
        const double hz = 440.0 * std::pow (2.0, (midi - 69.0) / 12.0);
        phase += hz / SR;
        phase -= std::floor (phase);
        const float saw = (float) (2.0 * phase - 1.0);
        const double inNote = std::fmod (t, noteLen);
        const float env = steady ? 1.0f : (float) juce::jlimit (0.0, 1.0, std::min (inNote / 0.03, (noteLen - 0.05 - inNote) / 0.03));
        float v = (f1.processSample (saw) * 1.0f + f2.processSample (saw) * 0.5f + f3.processSample (saw) * 0.25f) * env;
        if (! steady && k % 4 == 3 && inNote > noteLen - 0.17 && inNote < noteLen - 0.03)
            v += sHp.processSample (rnd.nextFloat() * 2.0f - 1.0f) * 0.5f;
        d[i] = v * 0.25f;
    }
    return b;
}

// A made-up "song" for the master: kick, bass, chords and hats, deliberately dull on top.
static juce::AudioBuffer<float> makeSong (double seconds)
{
    const int n = (int) (seconds * SR);
    juce::AudioBuffer<float> b (2, n);
    juce::Random rnd (7);
    juce::dsp::IIR::Filter<float> dullL, dullR, hatHp;
    dullL.coefficients = juce::dsp::IIR::Coefficients<float>::makeLowPass (SR, 2500.0f);
    dullR.coefficients = dullL.coefficients;
    hatHp.coefficients = juce::dsp::IIR::Coefficients<float>::makeHighPass (SR, 7000.0f);
    const double beat = 60.0 / 150.0;
    const int chord[] = { 57, 60, 64, 67 };
    for (int i = 0; i < n; ++i)
    {
        const double t = i / SR;
        const double inBeat = std::fmod (t, beat);
        const double kickHz = 50.0 + 120.0 * std::exp (-inBeat * 40.0);
        const float kick = (float) (std::sin (2.0 * juce::MathConstants<double>::pi * kickHz * inBeat) * std::exp (-inBeat * 9.0)) * 0.5f;
        const float bass = (float) std::sin (2.0 * juce::MathConstants<double>::pi * 55.0 * t) * 0.25f;
        float pad = 0.0f;
        for (int c : chord)
        {
            const double hz = 440.0 * std::pow (2.0, (c - 69) / 12.0);
            const double ph = std::fmod (hz * t, 1.0);
            pad += (float) (2.0 * ph - 1.0) * 0.06f;
        }
        const double inHat = std::fmod (t, beat * 0.5);
        const float hat = hatHp.processSample (rnd.nextFloat() * 2.0f - 1.0f) * (float) std::exp (-inHat * 60.0) * 0.08f;
        const float wob = 0.3f * (float) std::sin (t * 0.7);
        b.setSample (0, i, kick + bass + dullL.processSample (pad * (1.0f + wob)) + hat);
        b.setSample (1, i, kick + bass + dullR.processSample (pad * (1.0f - wob)) + hat * 0.7f);
    }
    return b;
}

static juce::AudioBuffer<float> run (juce::AudioProcessor& p, const juce::AudioBuffer<float>& in, int inChannels, int blockSize = 512)
{
    p.setPlayConfigDetails (inChannels, 2, SR, blockSize);
    p.prepareToPlay (SR, blockSize);
    const int n = in.getNumSamples();
    juce::AudioBuffer<float> out (2, n);
    juce::AudioBuffer<float> block (2, blockSize);
    juce::MidiBuffer midi;
    for (int s = 0; s < n; s += blockSize)
    {
        const int len = std::min (blockSize, n - s);
        block.setSize (2, len, false, false, true);
        block.clear();
        for (int c = 0; c < inChannels; ++c) block.copyFrom (c, 0, in, std::min (c, in.getNumChannels() - 1), s, len);
        p.processBlock (block, midi);
        for (int c = 0; c < 2; ++c) out.copyFrom (c, s, block, c, 0, len);
    }
    return out;
}

static void writeWav (const juce::AudioBuffer<float>& b, const juce::File& f)
{
    f.deleteFile();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (f), SR,
                                                (unsigned) b.getNumChannels(), 24, {}, 0));
    if (w) w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
}

static bool allFinite (const juce::AudioBuffer<float>& b)
{
    for (int c = 0; c < b.getNumChannels(); ++c)
        for (int s = 0; s < b.getNumSamples(); ++s)
            if (! std::isfinite (b.getSample (c, s))) return false;
    return true;
}

static double rmsDb (const juce::AudioBuffer<float>& b, int start = 0)
{
    double sum = 0.0;
    for (int c = 0; c < b.getNumChannels(); ++c)
        for (int s = start; s < b.getNumSamples(); ++s) sum += (double) b.getSample (c, s) * b.getSample (c, s);
    return 10.0 * std::log10 (sum / (b.getNumChannels() * (double) (b.getNumSamples() - start)) + 1e-20);
}

// Median pitch in Hz of a signal, by autocorrelation.
static double measurePitch (const float* d, int start, int end)
{
    std::vector<double> found;
    const int win = 2048;
    for (int s = start; s + win + 1000 < end; s += 1024)
    {
        double best = -1.0; int bt = 0;
        std::vector<double> ac (800, 0.0);
        for (int tau = 60; tau < 700; ++tau)
        {
            double sum = 0.0;
            for (int j = 0; j < win; ++j) sum += (double) d[s + j] * d[s + j + tau];
            ac[(size_t) tau] = sum;
            if (sum > best) { best = sum; bt = tau; }
        }
        for (int tau = 61; tau < bt; ++tau)
            if (ac[(size_t) tau] > ac[(size_t) tau - 1] && ac[(size_t) tau] >= ac[(size_t) tau + 1] && ac[(size_t) tau] > 0.85 * best) { bt = tau; break; }
        const double a = ac[(size_t) bt - 1], b = ac[(size_t) bt], c = ac[(size_t) bt + 1];
        const double den = a - 2 * b + c;
        const double t = bt + (std::abs (den) > 1e-12 ? 0.5 * (a - c) / den : 0.0);
        found.push_back (SR / t);
    }
    std::sort (found.begin(), found.end());
    return found.empty() ? 0.0 : found[found.size() / 2];
}

static double cents (double hz, double ref) { return 1200.0 * std::log2 (hz / ref); }

static void setParam (juce::AudioProcessorValueTreeState& s, const char* id, float realValue)
{
    auto* p = s.getParameter (id);
    jassert (p != nullptr);
    p->setValueNotifyingHost (p->convertTo0to1 (realValue));
}

static msg::Tabs* findTabs (juce::Component& c)
{
    if (auto* t = dynamic_cast<msg::Tabs*> (&c)) return t;
    for (auto* child : c.getChildren())
        if (auto* t = findTabs (*child)) return t;
    return nullptr;
}

static void snapshot (juce::AudioProcessor& p, const juce::File& f, int tab = 0)
{
    std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
    ed->setSize (1100, 740);
    if (tab > 0)
        if (auto* t = findTabs (*ed)) t->select (tab);
    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
    f.deleteFile();
    juce::FileOutputStream os (f);
    if (os.openedOk()) juce::PNGImageFormat().writeImageToStream (img, os);
}

//==============================================================================
static void testVocal (const juce::File& outDir)
{
    std::cout << "\n===== MSG (vocal) =====" << std::endl;
    VocalProcessor proc;
    const auto voice = makeVoice (7.5, 0.0f, false);
    writeWav (voice, outDir.getChildFile ("vocal 00 original demo voice.wav"));
    std::cout << "Latency reported: " << proc.getLatencySamples() << " samples ("
              << juce::String (proc.getLatencySamples() / SR * 1000.0, 1) << " ms)" << std::endl;

    std::cout << "\nEvery preset (mono in, stereo out):" << std::endl;
    for (int i = 0; i < proc.getNumPrograms(); ++i)
    {
        proc.setCurrentProgram (i);
        const auto out = run (proc, voice, 1);
        const float peak = out.getMagnitude (0, out.getNumSamples());
        const double avg = rmsDb (out);
        check (allFinite (out) && peak <= 0.8913f && avg > -40.0,
               juce::String (proc.getProgramName (i)) + ": peak " + juce::String (peak, 3) + ", average " + juce::String (avg, 1) + " dB");
        writeWav (out, outDir.getChildFile ("vocal " + juce::String (i + 1).paddedLeft ('0', 2) + " " + proc.getProgramName (i) + ".wav"));
    }

    std::cout << "\nStereo input and odd block sizes:" << std::endl;
    {
        juce::AudioBuffer<float> st (2, voice.getNumSamples());
        st.copyFrom (0, 0, voice, 0, 0, voice.getNumSamples());
        st.copyFrom (1, 0, voice, 0, 0, voice.getNumSamples());
        proc.setCurrentProgram (0);
        const auto out = run (proc, st, 2);
        check (allFinite (out) && out.getMagnitude (0, out.getNumSamples()) > 0.01f, "stereo in, stereo out");
        const auto odd = run (proc, voice, 1, 37);
        check (allFinite (odd) && odd.getMagnitude (0, odd.getNumSamples()) > 0.01f, "blocks of 37 samples");
    }

    std::cout << "\nTiming with clicks (all effects off, autotune off):" << std::endl;
    {
        proc.setCurrentProgram (11);
        setParam (proc.apvts, "amount", 0.0f);
        setParam (proc.apvts, "power", 0.0f);
        juce::AudioBuffer<float> clicks (1, (int) SR * 3);
        clicks.clear();
        for (int k = 1; k < 6; ++k) clicks.setSample (0, k * (int) (SR / 2), 0.5f);
        const auto out = run (proc, clicks, 1);
        int bestI = 0; float bestV = 0.0f;
        for (int i = (int) (SR / 2); i < (int) (SR / 2) + 4000; ++i)
            if (std::abs (out.getSample (0, i)) > bestV) { bestV = std::abs (out.getSample (0, i)); bestI = i; }
        const int measured = bestI - (int) (SR / 2);
        check (std::abs (measured - proc.getLatencySamples()) <= 8,
               "click comes out " + juce::String (measured) + " samples later, reported " + juce::String (proc.getLatencySamples()));
        setParam (proc.apvts, "power", 1.0f);
    }

    std::cout << "\nTiming with the autotune on (voice lines up after the reported latency):" << std::endl;
    for (float cronk : { 0.0f, 100.0f })
    {
        proc.setCurrentProgram (11);
        setParam (proc.apvts, "amount", 0.0f);
        setParam (proc.apvts, "scale", 0.0f); // chromatic
        setParam (proc.apvts, "cronk", cronk);
        const auto out = run (proc, voice, 1);
        auto env = [] (const float* d, int n)
        {
            std::vector<double> e;
            for (int s = 0; s + 240 < n; s += 24)
            {
                double m = 0.0;
                for (int j = 0; j < 240; ++j) m += std::abs (d[s + j]);
                e.push_back (m);
            }
            return e;
        };
        const auto ei = env (voice.getReadPointer (0), voice.getNumSamples());
        const auto eo = env (out.getReadPointer (0), out.getNumSamples());
        double best = -1.0; int bl = 0;
        for (int l = 0; l < 200; ++l)
        {
            double c = 0.0;
            for (size_t i = 100; i + (size_t) l < eo.size() && i < ei.size() - 100; ++i) c += ei[i] * eo[i + (size_t) l];
            if (c > best) { best = c; bl = l; }
        }
        const int measured = bl * 24;
        check (std::abs (measured - proc.getLatencySamples()) <= 120,
               "Cronk " + juce::String ((int) cronk) + ": rough delay " + juce::String (measured) + " samples, reported " + juce::String (proc.getLatencySamples()));
    }

    std::cout << "\nAutotune (one held note, sung out of tune):" << std::endl;
    {
        auto tuneOnly = [&] (bool on, int key, int scale, float cronk)
        {
            proc.setCurrentProgram (4); // Robot Max
            for (auto id : { "echo", "space", "doubles", "squash", "grit", "buzz", "radio" })
                setParam (proc.apvts, id, 0.0f);
            for (auto id : { "mix1", "mix2", "mix3", "mix4" }) setParam (proc.apvts, id, 0.0f);
            setParam (proc.apvts, "formant", 0.0f);
            setParam (proc.apvts, "power", on ? 1.0f : 0.0f);
            setParam (proc.apvts, "key", (float) key);
            setParam (proc.apvts, "scale", (float) scale);
            setParam (proc.apvts, "cronk", cronk);
        };
        auto pitchOf = [&] (const juce::AudioBuffer<float>& b) { return measurePitch (b.getReadPointer (0), (int) SR, b.getNumSamples()); };

        const auto sharpA = makeVoice (4.0, 35.0f, true, 69);
        tuneOnly (false, 0, 0, 100.0f);
        const double offC = cents (pitchOf (run (proc, sharpA, 1)), 440.0);
        tuneOnly (true, 0, 0, 100.0f);
        const auto tuned = run (proc, sharpA, 1);
        const double onC = cents (pitchOf (tuned), 440.0);
        std::cout << "  A4 sung +35 cents: tune off " << offC << " cents, tune on " << onC << " cents" << std::endl;
        check (std::abs (offC - 35.0) < 10.0, "Tune off leaves the pitch alone");
        check (std::abs (onC) < 8.0, "Tune on (Chromatic) pulls the note onto A4");
        writeWav (sharpA, outDir.getChildFile ("tune test 1 input 35 cents sharp.wav"));
        writeWav (tuned, outDir.getChildFile ("tune test 2 after autotune.wav"));

        // G#4 is not in C major. It should go to A4 (G#4 + 40 cents is nearer A than G).
        const auto gSharp = makeVoice (4.0, 40.0f, true, 68);
        tuneOnly (true, 0, 1, 100.0f);
        const double majC = cents (pitchOf (run (proc, gSharp, 1)), 440.0);
        std::cout << "  G#4 +40 cents in C Major: " << majC << " cents from A4" << std::endl;
        check (std::abs (majC) < 10.0, "Key and scale: a note outside C Major moves to the nearest note in the key");

        // Same note in G# minor pentatonic: G# is allowed, so it should land on G#4.
        tuneOnly (true, 8, 3, 100.0f);
        const double pentC = cents (pitchOf (run (proc, gSharp, 1)), 440.0 * std::pow (2.0, -1.0 / 12.0));
        std::cout << "  G#4 +40 cents in G# Minor Pentatonic: " << pentC << " cents from G#4" << std::endl;
        check (std::abs (pentC) < 10.0, "Key and scale: G# minor pentatonic keeps it on G#");

        // Formant and harmonies at the extremes must stay clean numbers.
        tuneOnly (true, 9, 2, 100.0f);
        setParam (proc.apvts, "formant", 12.0f);
        setParam (proc.apvts, "harm1", 3.0f); setParam (proc.apvts, "mix1", 100.0f);
        setParam (proc.apvts, "harm2", 6.0f); setParam (proc.apvts, "mix2", 100.0f);
        setParam (proc.apvts, "harm3", 1.0f); setParam (proc.apvts, "mix3", 100.0f);
        setParam (proc.apvts, "harm4", 5.0f); setParam (proc.apvts, "mix4", 100.0f);
        const auto busy = run (proc, voice, 1);
        check (allFinite (busy) && busy.getMagnitude (0, busy.getNumSamples()) <= 0.8913f, "formant +12 with 4 harmonies: no broken numbers, no clipping");
        writeWav (busy, outDir.getChildFile ("tune test 3 formant and harmonies.wav"));
        setParam (proc.apvts, "formant", -12.0f);
        const auto low = run (proc, voice, 1);
        check (allFinite (low), "formant -12: no broken numbers");
    }

    std::cout << "\nSpeed:" << std::endl;
    {
        proc.setCurrentProgram (5);
        setParam (proc.apvts, "mix1", 100.0f);
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        run (proc, voice, 1);
        const double ms = juce::Time::getMillisecondCounterHiRes() - t0;
        const double pct = ms / (voice.getNumSamples() / SR * 1000.0) * 100.0;
        check (pct < 25.0, "7.5 s of audio took " + juce::String (ms, 0) + " ms (" + juce::String (pct, 1) + "% of one CPU core)");
    }

    std::cout << "\nPreset save and load:" << std::endl;
    {
        proc.setCurrentProgram (6);
        setParam (proc.apvts, "grit", 12.3f);
        setParam (proc.apvts, "key", 4.0f);
        juce::MemoryBlock mb;
        proc.getStateInformation (mb);
        VocalProcessor other;
        other.setStateInformation (mb.getData(), (int) mb.getSize());
        check (other.getCurrentProgram() == 6
                   && std::abs (other.apvts.getRawParameterValue ("grit")->load() - 12.3f) < 0.5f
                   && (int) other.apvts.getRawParameterValue ("key")->load() == 4,
               "settings come back after reopening a project");
    }

    proc.setCurrentProgram (5);
    snapshot (proc, outDir.getChildFile ("window MSG.png"));
    snapshot (proc, outDir.getChildFile ("window MSG vocal page.png"), 1);
    snapshot (proc, outDir.getChildFile ("window MSG effects page.png"), 2);
}

//==============================================================================
static void testMaster (const juce::File& outDir)
{
    std::cout << "\n===== MSG Master =====" << std::endl;
    MasterProcessor proc;
    const auto song = makeSong (14.0);
    writeWav (song, outDir.getChildFile ("master 00 original demo song.wav"));
    std::cout << "Latency reported: " << proc.getLatencySamples() << " samples" << std::endl;

    std::cout << "\nEvery preset:" << std::endl;
    for (int i = 0; i < proc.getNumPrograms(); ++i)
    {
        proc.setCurrentProgram (i);
        const auto out = run (proc, song, 2);
        const float peak = out.getMagnitude (0, out.getNumSamples());
        check (allFinite (out) && peak <= 0.8913f && rmsDb (out) > -30.0,
               juce::String (proc.getProgramName (i)) + ": peak " + juce::String (peak, 3)
                   + ", whole song " + juce::String (proc.meter.integrated.load(), 1) + " LUFS");
        if (i < 6)
            writeWav (out, outDir.getChildFile ("master " + juce::String (i + 1).paddedLeft ('0', 2) + " " + proc.getProgramName (i) + ".wav"));
    }

    std::cout << "\nAuto EQ (the demo song is dull on top, so it should be brightened):" << std::endl;
    {
        proc.setCurrentProgram (1);
        setParam (proc.apvts, "autoeq", 100.0f);
        run (proc, song, 2);
        juce::String gains;
        for (int b = 0; b < msg::master::kNumBands; ++b) gains << juce::String (proc.autoEq.uiGain[(size_t) b].load(), 1) << " ";
        std::cout << "  EQ per band (dB): " << gains << std::endl;
        check (proc.autoEq.uiGain[8].load() > 1.0f && proc.autoEq.uiGain[9].load() > 1.0f, "Auto EQ boosts the dull top end");
        bool inRange = true;
        for (int b = 0; b < msg::master::kNumBands; ++b)
            inRange = inRange && proc.autoEq.uiGain[(size_t) b].load() >= -8.01f && proc.autoEq.uiGain[(size_t) b].load() <= 6.01f;
        check (inRange, "every band stays between -8 and +6 dB");

        setParam (proc.apvts, "autoeq", 0.0f);
        run (proc, song, 2);
        float maxAbs = 0.0f;
        for (int b = 0; b < msg::master::kNumBands; ++b) maxAbs = std::max (maxAbs, std::abs (proc.autoEq.uiGain[(size_t) b].load()));
        check (maxAbs < 0.1f, "Auto EQ at 0 does nothing");
    }

    std::cout << "\nCeiling and loudness:" << std::endl;
    {
        proc.setCurrentProgram (3);
        setParam (proc.apvts, "loudness", 100.0f);
        for (int c = 0; c < 4; ++c)
        {
            proc.apvts.getParameter ("ceiling")->setValueNotifyingHost (proc.apvts.getParameter ("ceiling")->convertTo0to1 ((float) c));
            const auto out = run (proc, song, 2);
            const float limit = juce::Decibels::decibelsToGain (msg::master::kCeilingDb[(size_t) c]);
            const float peak = out.getMagnitude (0, out.getNumSamples());
            check (peak <= limit + 1e-4f, juce::String ("ceiling ") + msg::master::kCeilingNames[(size_t) c] + ": peak " + juce::String (juce::Decibels::gainToDecibels (peak), 2) + " dB");
        }
        setParam (proc.apvts, "loudness", 0.0f);
        run (proc, song, 2);
        const float quiet = proc.meter.integrated.load();
        setParam (proc.apvts, "loudness", 100.0f);
        run (proc, song, 2);
        const float loud = proc.meter.integrated.load();
        check (loud > quiet + 4.0f, "Loudness knob makes it louder: " + juce::String (quiet, 1) + " to " + juce::String (loud, 1) + " LUFS");
    }

    std::cout << "\nLoudness meter accuracy:" << std::endl;
    {
        msg::master::LoudnessMeter m;
        m.prepare (SR);
        for (int i = 0; i < (int) SR * 5; ++i)
        {
            const float v = 0.1f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 997.0 * i / SR);
            m.process (v, v);
        }
        check (std::abs (m.integrated.load() + 20.0f) < 0.5f && std::abs (m.shortTerm.load() + 20.0f) < 0.5f,
               "1 kHz tone at -20 dB reads " + juce::String (m.integrated.load(), 2) + " LUFS (should be about -20)");
    }

    std::cout << "\nMono check:" << std::endl;
    {
        proc.setCurrentProgram (0);
        setParam (proc.apvts, "mono", 1.0f);
        const auto out = run (proc, song, 2);
        float diff = 0.0f;
        for (int s = 0; s < out.getNumSamples(); ++s) diff = std::max (diff, std::abs (out.getSample (0, s) - out.getSample (1, s)));
        check (diff < 1e-6f, "left and right are the same in mono");
        setParam (proc.apvts, "mono", 0.0f);
    }

    std::cout << "\nPreset save and load:" << std::endl;
    {
        proc.setCurrentProgram (2);
        setParam (proc.apvts, "warmth", 77.0f);
        juce::MemoryBlock mb;
        proc.getStateInformation (mb);
        MasterProcessor other;
        other.setStateInformation (mb.getData(), (int) mb.getSize());
        check (other.getCurrentProgram() == 2 && std::abs (other.apvts.getRawParameterValue ("warmth")->load() - 77.0f) < 0.5f,
               "settings come back after reopening a project");
    }

    // Picture with the Auto EQ learned
    proc.setCurrentProgram (1);
    run (proc, song, 2);
    snapshot (proc, outDir.getChildFile ("window MSG Master.png"));
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    const juce::File outDir = argc > 1 ? juce::File (juce::String (argv[1])) : juce::File::getCurrentWorkingDirectory().getChildFile ("renders");
    outDir.createDirectory();

    testVocal (outDir);
    testMaster (outDir);

    std::cout << "\n" << (failures == 0 ? "All checks passed." : juce::String (failures) + " check(s) failed.") << std::endl;
    return failures == 0 ? 0 : 1;
}
