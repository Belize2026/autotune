#include <limits>
// Runs every preset of MSG, MSG Doubler and Master Enhancer on made-up audio, checks the results,
// and writes WAV files and pictures of every window so a person can listen and look.
#include <juce_cryptography/juce_cryptography.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include "Review.h"
#include "Window.h"
#include "vocal/VocalProcessor.h"
#include "vocal/VocalEditor.h"
#include "bass/BassProcessor.h"
#include "master/MasterProcessor.h"
#include "master/MasterEditor.h"
#include "doubler/DoublerProcessor.h"
#include "doubler/DoublerEditor.h"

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

// A pretend DAW transport, so tempo-synced effects and recording can be tested.
struct FakeHead : public juce::AudioPlayHead
{
    double bpm = 120.0;
    bool playing = true;
    juce::int64 time = 0;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo info;
        info.setBpm (bpm);
        info.setIsPlaying (playing);
        info.setTimeInSamples (time);
        info.setPpqPosition ((double) time / SR * bpm / 60.0);
        return info;
    }
};

static juce::AudioBuffer<float> run (juce::AudioProcessor& p, const juce::AudioBuffer<float>& in, int inChannels, int blockSize = 512,
                                     FakeHead* head = nullptr, juce::int64 headStart = 0,
                                     std::function<void (int)> beforeBlock = {})
{
    p.setPlayConfigDetails (inChannels, 2, SR, blockSize);
    p.setPlayHead (head);
    p.prepareToPlay (SR, blockSize);
    const int n = in.getNumSamples();
    juce::AudioBuffer<float> out (2, n);
    juce::AudioBuffer<float> block (2, blockSize);
    juce::MidiBuffer midi;
    for (int s = 0; s < n; s += blockSize)
    {
        const int len = std::min (blockSize, n - s);
        if (head != nullptr) head->time = headStart + s;
        if (beforeBlock) beforeBlock (s);
        block.setSize (2, len, false, false, true);
        block.clear();
        for (int c = 0; c < inChannels; ++c) block.copyFrom (c, 0, in, std::min (c, in.getNumChannels() - 1), s, len);
        p.processBlock (block, midi);
        for (int c = 0; c < 2; ++c) out.copyFrom (c, s, block, c, 0, len);
    }
    p.setPlayHead (nullptr);
    return out;
}

static juce::AudioBuffer<float> sine (double seconds, double hz, float amp, int channels = 1, bool sideOnly = false)
{
    const int n = (int) (seconds * SR);
    juce::AudioBuffer<float> b (channels, n);
    for (int i = 0; i < n; ++i)
    {
        const float v = amp * (float) std::sin (2.0 * juce::MathConstants<double>::pi * hz * i / SR);
        for (int c = 0; c < channels; ++c) b.setSample (c, i, (sideOnly && c == 1) ? -v : v);
    }
    return b;
}

static int presetIndex (juce::AudioProcessor& p, const juce::String& name)
{
    for (int i = 0; i < p.getNumPrograms(); ++i)
        if (p.getProgramName (i) == name) return i;
    std::cout << "  (no preset called " << name << ")" << std::endl;
    ++failures;
    return 0;
}

static double rmsRange (const juce::AudioBuffer<float>& b, int start, int end)
{
    double sum = 0.0;
    for (int c = 0; c < b.getNumChannels(); ++c)
        for (int s = start; s < end; ++s) sum += (double) b.getSample (c, s) * b.getSample (c, s);
    return 10.0 * std::log10 (sum / (b.getNumChannels() * (double) (end - start)) + 1e-20);
}

static float maxDiff (const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b, int start, int end)
{
    float d = 0.0f;
    for (int c = 0; c < 2; ++c)
        for (int s = start; s < end; ++s) d = std::max (d, std::abs (a.getSample (c, s) - b.getSample (c, s)));
    return d;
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

static void snapshot (juce::AudioProcessor& p, const juce::File& f, int tab)
{
    auto ed = openWindow (p);
    ed->setSize (1100, 740);
    if (tab > 0)
        if (auto* t = findTabs (*ed)) t->select (tab);
    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
    f.deleteFile();
    juce::FileOutputStream os (f);
    if (os.openedOk()) juce::PNGImageFormat().writeImageToStream (img, os);
}

static void snapshotAll (juce::AudioProcessor& p, const juce::File& outDir, const juce::String& name, juce::StringArray tabNames)
{
    if (tabNames.isEmpty()) { snapshot (p, outDir.getChildFile ("window " + name + ".png"), 0); return; }
    for (int t = 0; t < tabNames.size(); ++t)
        snapshot (p, outDir.getChildFile ("window " + name + " " + juce::String (t + 1) + " " + tabNames[t] + ".png"), t);
}

//==============================================================================
static void testVocal (const juce::File& outDir)
{
    std::cout << "\n===== MSG (vocal) =====" << std::endl;
    VocalProcessor proc;
    const auto voice = makeVoice (7.5, 0.0f, false);
    writeWav (voice, outDir.getChildFile ("vocal 00 original demo voice.wav"));
    proc.setPlayConfigDetails (1, 2, SR, 512);
    proc.prepareToPlay (SR, 512);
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
        proc.setCurrentProgram (presetIndex (proc, "Clean Rap"));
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
        proc.setCurrentProgram (presetIndex (proc, "Clean Rap"));
        setParam (proc.apvts, "amount", 0.0f);
        setParam (proc.apvts, "power", 1.0f);
        setParam (proc.apvts, "scale", 0.0f); // chromatic
        setParam (proc.apvts, "cronk", cronk);
        // One note can read a little early or late, so this is the average of several.
        double sum = 0.0; int notesTried = 0;
        for (int sungNote : { 69, 57, 60, 62, 64, 66 })
        {
        const auto sung = sungNote == 69 ? voice : makeVoice (7.5, 100.0f * (float) (sungNote - 69), false);
        const auto out = run (proc, sung, 1);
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
        const auto ei = env (sung.getReadPointer (0), sung.getNumSamples());
        const auto eo = env (out.getReadPointer (0), out.getNumSamples());
        double best = -1.0; int bl = 0;
        for (int l = 0; l < 200; ++l)
        {
            double c = 0.0;
            for (size_t i = 100; i + (size_t) l < eo.size() && i < ei.size() - 100; ++i) c += ei[i] * eo[i + (size_t) l];
            if (c > best) { best = c; bl = l; }
        }
        sum += bl * 24; ++notesTried;
        }
        const int measured = (int) std::lround (sum / notesTried);
        check (std::abs (measured - proc.getLatencySamples()) <= 120,
               "Cronk " + juce::String ((int) cronk) + ": rough delay " + juce::String (measured) + " samples, reported " + juce::String (proc.getLatencySamples()));
    }

    std::cout << "\nAutotune (one held note, sung out of tune):" << std::endl;
    {
        auto tuneOnly = [&] (bool on, int key, int scale, float cronk)
        {
            proc.setCurrentProgram (presetIndex (proc, "Robot Max"));
            for (auto id : { "echo", "space", "doubles", "squash", "grit", "buzz", "radio", "chorus", "phaser",
                             "gauto", "chop", "crush", "tape", "tonematch", "transpose", "speed" })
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

    std::cout << "\nTranspose and retune speed:" << std::endl;
    {
        auto tuneOnly = [&] (bool on, float transpose, float speed)
        {
            proc.setCurrentProgram (presetIndex (proc, "Robot Max"));
            for (auto id : { "echo", "space", "doubles", "squash", "grit", "buzz", "radio", "chorus", "phaser",
                             "gauto", "chop", "crush", "tape", "tonematch", "formant", "mix1", "mix2", "mix3", "mix4" })
                setParam (proc.apvts, id, 0.0f);
            setParam (proc.apvts, "power", on ? 1.0f : 0.0f);
            setParam (proc.apvts, "key", 0.0f);
            setParam (proc.apvts, "scale", 1.0f); // C major
            setParam (proc.apvts, "cronk", 100.0f);
            setParam (proc.apvts, "transpose", transpose);
            setParam (proc.apvts, "speed", speed);
        };
        auto pitchOf = [&] (const juce::AudioBuffer<float>& b) { return measurePitch (b.getReadPointer (0), (int) SR, b.getNumSamples()); };
        const auto a4 = makeVoice (4.0, 0.0f, true, 69);

        tuneOnly (true, 2.0f, 0.0f);
        const double up2 = cents (pitchOf (run (proc, a4, 1)), 493.883);
        check (std::abs (up2) < 10.0, "Transpose +2 in C major: A4 becomes B4 (" + juce::String (up2, 1) + " cents off)");
        tuneOnly (true, 3.0f, 0.0f);
        const double up3 = cents (pitchOf (run (proc, a4, 1)), 523.251);
        check (std::abs (up3) < 10.0, "Transpose +3 in C major: A4 becomes C5 (" + juce::String (up3, 1) + " cents off)");
        tuneOnly (true, 1.0f, 0.0f);
        const double up1 = pitchOf (run (proc, a4, 1));
        const double toB = std::abs (cents (up1, 493.883)), toA = std::abs (cents (up1, 440.0));
        check (std::min (toA, toB) < 10.0, "Transpose +1 in C major stays in the key (no A#), lands " + juce::String (std::min (toA, toB), 1) + " cents from a key note");
        tuneOnly (false, 5.0f, 0.0f);
        const double off5 = cents (pitchOf (run (proc, a4, 1)), 587.330);
        check (std::abs (off5) < 12.0, "Transpose +5 with the tune off: A4 becomes D5 (" + juce::String (off5, 1) + " cents off)");

        // The test voice has a small vibrato. Hard tune flattens it. A slow retune speed keeps it.
        auto vibratoCents = [&] (const juce::AudioBuffer<float>& b)
        {
            std::vector<double> c;
            for (int st = (int) SR; st + 4096 < b.getNumSamples(); st += 480)
                c.push_back (cents (measurePitch (b.getReadPointer (0), st, st + 2048 + 1001), 440.0));
            double mean = 0.0; for (auto v : c) mean += v; mean /= (double) c.size();
            double var = 0.0; for (auto v : c) var += (v - mean) * (v - mean);
            return std::sqrt (var / (double) c.size());
        };
        tuneOnly (false, 0.0f, 0.0f);
        const double vibIn = vibratoCents (run (proc, a4, 1));
        tuneOnly (true, 0.0f, 0.0f);
        const double vibHard = vibratoCents (run (proc, a4, 1));
        tuneOnly (true, 0.0f, 200.0f);
        const auto natural = run (proc, a4, 1);
        const double vibSlow = vibratoCents (natural);
        std::cout << "  vibrato wobble: input " << vibIn << ", speed 0 ms " << vibHard << ", speed 200 ms " << vibSlow << " cents" << std::endl;
        check (vibHard < vibIn * 0.5, "Retune speed 0 flattens the vibrato (robot)");
        check (vibSlow > vibHard * 1.8, "Retune speed 200 ms keeps more of the vibrato (natural)");
        writeWav (natural, outDir.getChildFile ("tune test 4 retune speed 200 ms.wav"));
    }

    std::cout << "\nEQ and Tone match:" << std::endl;
    {
        auto plain = [&]
        {
            proc.setCurrentProgram (presetIndex (proc, "Clean Rap"));
            setParam (proc.apvts, "amount", 0.0f);
            setParam (proc.apvts, "power", 0.0f);
            setParam (proc.apvts, "eq2f", 1000.0f);
            setParam (proc.apvts, "eq2q", 1.0f);
            setParam (proc.apvts, "eq2g", 0.0f);
        };
        const auto tone = sine (3.0, 1000.0, 0.05f);
        plain();
        const double flat = rmsRange (run (proc, tone, 1), (int) SR, (int) (SR * 3.0));
        setParam (proc.apvts, "eq2g", 12.0f);
        const double boosted = rmsRange (run (proc, tone, 1), (int) SR, (int) (SR * 3.0));
        check (std::abs (boosted - flat - 12.0) < 1.5, "EQ +12 dB at 1 kHz makes a 1 kHz tone " + juce::String (boosted - flat, 1) + " dB louder");
        setParam (proc.apvts, "eq2g", -12.0f);
        const double cut = rmsRange (run (proc, tone, 1), (int) SR, (int) (SR * 3.0));
        check (std::abs (cut - flat + 12.0) < 1.5, "EQ -12 dB at 1 kHz makes it " + juce::String (flat - cut, 1) + " dB quieter");
        setParam (proc.apvts, "eqlcf", 400.0f);
        setParam (proc.apvts, "eq2g", 0.0f);
        const double lowGone = rmsRange (run (proc, sine (3.0, 100.0, 0.05f), 1), (int) SR, (int) (SR * 3.0));
        setParam (proc.apvts, "eqlcf", 20.0f);
        const double lowKept = rmsRange (run (proc, sine (3.0, 100.0, 0.05f), 1), (int) SR, (int) (SR * 3.0));
        check (lowKept - lowGone > 30.0, "Low cut at 400 Hz removes a 100 Hz hum (" + juce::String (lowKept - lowGone, 1) + " dB quieter)");
        // Put the EQ back to flat for the other tests (presets leave the EQ alone on purpose).
        setParam (proc.apvts, "eq2f", 350.0f);

        proc.setCurrentProgram (presetIndex (proc, "Robot Max"));
        setParam (proc.apvts, "tonestyle", 5.0f); // Phone
        setParam (proc.apvts, "tonematch", 100.0f);
        const auto matched = run (proc, voice, 1);
        float most = 0.0f;
        for (int b = 0; b < msg::kNumBands; ++b) most = std::max (most, std::abs (proc.toneEq.uiGain[(size_t) b].load()));
        check (allFinite (matched) && most > 1.0f, "Tone match (Phone) moves the EQ, biggest move " + juce::String (most, 1) + " dB");
        writeWav (matched, outDir.getChildFile ("vocal tone match phone.wav"));
        setParam (proc.apvts, "tonematch", 0.0f);
        run (proc, voice, 1);
        most = 0.0f;
        for (int b = 0; b < msg::kNumBands; ++b) most = std::max (most, std::abs (proc.toneEq.uiGain[(size_t) b].load()));
        check (most < 0.1f, "Tone match at 0 does nothing");
    }

    std::cout << "\nGlitch:" << std::endl;
    {
        FakeHead head;
        head.bpm = 140.0;
        auto clean = [&]
        {
            proc.setCurrentProgram (presetIndex (proc, "Clean Rap"));
            setParam (proc.apvts, "amount", 0.0f);
        };
        clean();
        const auto plainOut = run (proc, voice, 1, 512, &head);

        // Switch the glitch on from 3 to 5 seconds, like automation in a DAW.
        bool sawGlitching = false;
        const auto automated = run (proc, voice, 1, 512, &head, 0, [&] (int s)
        {
            setParam (proc.apvts, "glitch", (s >= 3 * (int) SR && s < 5 * (int) SR) ? 1.0f : 0.0f);
            sawGlitching = sawGlitching || proc.glitching.load();
        });
        setParam (proc.apvts, "glitch", 0.0f);
        const float before = maxDiff (plainOut, automated, 0, (int) (SR * 2.9));
        const float during = maxDiff (plainOut, automated, (int) (SR * 3.2), (int) (SR * 4.8));
        check (before < 1.0e-4f, "Glitch automation: nothing changes before the switch (" + juce::String (before, 6) + ")");
        check (during > 0.02f && sawGlitching, "Glitch automation: the sound changes while it is on, and the light comes on");
        writeWav (automated, outDir.getChildFile ("glitch 0 automation on from 3 to 5 s.wav"));

        // Every glitch type with extreme settings stays clean and under the ceiling.
        // The switch goes on at 2 seconds, while the voice is singing.
        for (int t = 0; t < (int) msg::vocal::kGlitchTypeNames.size(); ++t)
        {
            clean();
            setParam (proc.apvts, "glitch", 0.0f);
            setParam (proc.apvts, "gtype", (float) t);
            setParam (proc.apvts, "grate", 3.0f);
            setParam (proc.apvts, "gpitch", t % 2 == 0 ? -12.0f : 12.0f);
            setParam (proc.apvts, "gfilter", t % 2 == 0 ? -100.0f : 100.0f);
            const auto out = run (proc, voice, 1, 512, &head, 0, [&] (int s)
            {
                if (s >= 2 * (int) SR) setParam (proc.apvts, "glitch", 1.0f);
            });
            const float peak = out.getMagnitude (0, out.getNumSamples());
            check (allFinite (out) && peak <= 0.8913f && rmsRange (out, (int) (SR * 2.0), (int) (SR * 2.3)) > -50.0,
                   juce::String ("glitch type ") + msg::vocal::kGlitchTypeNames[(size_t) t] + ": peak " + juce::String (peak, 3));
            writeWav (out, outDir.getChildFile ("glitch " + juce::String (t + 1) + " " + msg::vocal::kGlitchTypeNames[(size_t) t] + ".wav"));
        }
        setParam (proc.apvts, "glitch", 0.0f);

        clean();
        setParam (proc.apvts, "gauto", 60.0f);
        bool autoLit = false;
        const auto autoOut = run (proc, voice, 1, 512, &head, 0, [&] (int) { autoLit = autoLit || proc.glitching.load(); });
        check (allFinite (autoOut) && autoLit && maxDiff (plainOut, autoOut, 0, autoOut.getNumSamples()) > 0.02f, "Auto glitch glitches by itself, in time with the song");
        writeWav (autoOut, outDir.getChildFile ("glitch auto 60.wav"));

        clean();
        setParam (proc.apvts, "crush", 100.0f);
        setParam (proc.apvts, "tape", 100.0f);
        const auto ct = run (proc, voice, 1, 512, &head);
        check (allFinite (ct) && ct.getMagnitude (0, ct.getNumSamples()) <= 0.8913f, "Crush 100 and Tape wobble 100: no broken numbers, no clipping");
        writeWav (ct, outDir.getChildFile ("glitch crush and tape.wav"));

        // Chop must land on the song's beat grid after the DAW lines up the delay.
        clean();
        setParam (proc.apvts, "power", 0.0f);
        setParam (proc.apvts, "chop", 100.0f);
        setParam (proc.apvts, "choprate", 2.0f); // 1/16 notes
        head.bpm = 120.0;
        const auto chopped = run (proc, sine (4.0, 440.0, 0.1f), 1, 512, &head, (juce::int64) (SR * 0.37));
        const int L = proc.getLatencySamples();
        double open = 0.0, closed = 0.0; int no = 0, nc = 0;
        for (int j = L + (int) SR; j < chopped.getNumSamples(); ++j)
        {
            const double beat = (double) (j - L + (int) (SR * 0.37)) / SR * 2.0;
            const double ph = beat / 0.25 - std::floor (beat / 0.25);
            const double v = std::abs (chopped.getSample (0, j));
            if (ph > 0.1 && ph < 0.4) { open += v; ++no; }
            else if (ph > 0.6 && ph < 0.9) { closed += v; ++nc; }
        }
        const double ratio = (closed / std::max (1, nc)) / (open / std::max (1, no) + 1e-12);
        check (ratio < 0.05, "Chop lands on the beat (sound left in the gaps: " + juce::String (ratio * 100.0, 1) + "%)");
        writeWav (chopped, outDir.getChildFile ("glitch chop 16ths.wav"));
    }

    std::cout << "\nMore FX:" << std::endl;
    {
        FakeHead head;
        auto base = [&]
        {
            proc.setCurrentProgram (presetIndex (proc, "Clean Rap"));
            setParam (proc.apvts, "scale", 0.0f);
            setParam (proc.apvts, "power", 1.0f);
        };
        base();
        const auto plain = run (proc, voice, 1, 512, &head);
        for (auto& k : msg::vocal::kMoreFx)
        {
            base();
            setParam (proc.apvts, k.id, 100.0f);
            const auto out = run (proc, voice, 1, 512, &head);
            const float diff = maxDiff (plain, out, 0, out.getNumSamples());
            const float peak = out.getMagnitude (0, out.getNumSamples());
            check (allFinite (out) && diff > 0.02f && peak <= 0.8913f && rmsDb (out) > -40.0,
                   juce::String (k.name) + " at 100 changes the sound (difference " + juce::String (diff, 3)
                       + ", peak " + juce::String (peak, 3) + ")");
            writeWav (out, outDir.getChildFile ("more fx " + juce::String (k.name) + ".wav"));
        }

        // Each vocoder chord works.
        for (int c = 0; c < (int) msg::vocal::kVocoderChordNames.size(); ++c)
        {
            base();
            setParam (proc.apvts, "vocoder", 100.0f);
            setParam (proc.apvts, "vchord", (float) c);
            const auto out = run (proc, voice, 1, 512, &head);
            check (allFinite (out) && rmsDb (out) > -40.0, juce::String ("Vocoder chord ") + msg::vocal::kVocoderChordNames[(size_t) c] + " plays");
        }

        // The vocoder sings the note the autotune picked.
        {
            base();
            setParam (proc.apvts, "vocoder", 100.0f);
            setParam (proc.apvts, "vchord", 0.0f);
            const auto in = makeVoice (3.0, 30.0f, true); // 30 cents sharp of A
            const auto out = run (proc, in, 1, 512, &head);
            const double hz = measurePitch (out.getReadPointer (0), (int) SR, out.getNumSamples());
            check (std::abs (cents (hz, 440.0)) < 25.0, "Vocoder plays the tuned note: " + juce::String (hz, 1) + " Hz (want 440)");
        }

        // Vibrato makes the pitch move.
        {
            base();
            setParam (proc.apvts, "vibrato", 100.0f);
            const auto in = makeVoice (3.0, 0.0f, true);
            const auto out = run (proc, in, 1, 512, &head);
            double lo = 1.0e9, hi = 0.0;
            for (int st = (int) SR; st + 6000 < out.getNumSamples(); st += 1200)
            {
                const double hz = measurePitch (out.getReadPointer (0), st, st + 4200);
                if (hz > 0.0) { lo = std::min (lo, hz); hi = std::max (hi, hz); }
            }
            const double swing = cents (hi, lo);
            check (swing > 40.0 && swing < 250.0, "Vibrato swings the pitch by " + juce::String (swing, 0) + " cents");
        }

        // Tremolo pulses in time with the song.
        {
            base();
            setParam (proc.apvts, "tremolo", 100.0f);
            setParam (proc.apvts, "mrate", 2.0f); // 1/4 note
            head.bpm = 120.0;
            const auto out = run (proc, sine (4.0, 440.0, 0.1f), 1, 512, &head);
            const int L = proc.getLatencySamples();
            double loud = 0.0, quiet = 0.0; int nl = 0, nq = 0;
            for (int j = L + (int) SR; j < out.getNumSamples(); ++j)
            {
                const double beat = (double) (j - L) / SR * 2.0;
                const double ph = beat - std::floor (beat);
                const double v = std::abs (out.getSample (0, j));
                if (ph < 0.08 || ph > 0.92) { loud += v; ++nl; }
                else if (ph > 0.42 && ph < 0.58) { quiet += v; ++nq; }
            }
            const double ratio = (quiet / std::max (1, nq)) / (loud / std::max (1, nl) + 1e-12);
            check (ratio < 0.3, "Tremolo dips between the beats (level in the dip: " + juce::String (ratio * 100.0, 0) + "%)");
        }

        // The new presets play.
        for (auto* name : { "Vocoder Bot", "Shimmer Angel", "Megaphone Rage", "Sub Monster", "Whisper Wah", "barely human style" })
            check (presetIndex (proc, name) >= 0, juce::String ("preset \"") + name + "\" is there");
    }

    std::cout << "\nJumps from note to note:" << std::endl;
    {
        // A voice that slides between notes, and sings each of them a quarter of the way off.
        const int sung[] { 57, 60, 64, 62, 67, 60, 69, 64, 65, 57 }; const double hold = 0.35; std::vector<double> pitch, middles; juce::AudioBuffer<float> in;
        auto sing = [&] (double slide)
        {
        pitch.clear(); middles.clear();
        for (int k = 0; k < 10; ++k)
        {
            const double to = sung[k] + (k % 2 ? 0.25 : -0.25);
            if (k > 0) { const double from = pitch.back(); const int m = (int) (slide * SR); middles.push_back ((double) pitch.size() / SR + slide * 0.5); for (int i = 0; i < m; ++i) pitch.push_back (from + (to - from) * (0.5 - 0.5 * std::cos (juce::MathConstants<double>::pi * i / m))); }
            for (int i = 0; i < (int) (hold * SR); ++i) pitch.push_back (to);
        }
        in.setSize (2, (int) pitch.size()); double ph = 0.0;
        for (int i = 0; i < in.getNumSamples(); ++i) { const double hz = 440.0 * std::exp2 ((pitch[(size_t) i] - 69.0) / 12.0); ph += hz / SR; double y = 0.0; for (int h = 1; h < 24 && h * hz < 12000.0; ++h) y += std::sin (juce::MathConstants<double>::twoPi * h * ph + h * h * 0.3) / (1.0 + h * hz / 700.0); for (int c = 0; c < 2; ++c) in.setSample (c, i, 0.08f * (float) y); }
        };
        sing (0.1);
        // How long is the voice between two notes, on average for each jump? And how many notes does it touch that you did not mean?
        auto listen = [&] (float boost)
        {
            proc.setCurrentProgram (presetIndex (proc, "Clean Rap")); for (auto* id : { "amount", "speed", "formant", "transpose" }) setParam (proc.apvts, id, 0.0f);
            setParam (proc.apvts, "power", 1.0f); setParam (proc.apvts, "key", 9.0f); setParam (proc.apvts, "scale", 2.0f); setParam (proc.apvts, "cronk", 50.0f); setParam (proc.apvts, "melody", boost);
            const auto out = run (proc, in, 1); hardtune::PitchDetector ear; ear.prepare (SR); double off = 0.0, extra = 0.0; std::array<double, 9> stuck {}; const double late = proc.getLatencySamples() / SR + 0.012; int at = 0;
            for (int i = 0; i + 96 <= out.getNumSamples(); i += 96)
            {
                ear.push (out.getReadPointer (0, i), 96); const auto r = ear.detect (true); const double t = (i + 96) / SR - late;
                while (at < 8 && t > middles[(size_t) at] + 0.16) ++at;
                if (std::abs (t - middles[(size_t) at]) > 0.13 || ! r.voiced) continue;
                double m = hardtune::Quantizer::frequencyToMidi (r.frequencyHz); const double a = sung[at], b = sung[at + 1]; auto near = [&] (double q) { return std::abs (std::remainder (m - q, 12.0)); };
                if (std::abs (m - std::round (m)) > 0.3) off += 2.0; else if (near (a) > 0.5 && near (b) > 0.5) { extra += 2.0; stuck[(size_t) at] += 2.0; }
            }
            return std::array<double, 3> { off / 9.0, extra / 9.0, *std::max_element (stuck.begin(), stuck.end()) };
        };
        const auto plain = listen (0.0f);
        check (plain[0] < 22.0, "sliding for 100 ms, the voice is between notes for only " + juce::String (plain[0], 0) + " ms");
        // Every speed of slide, size of jump and moment to start: it must never rest on a note in between.
        // In half of them the ear loses the voice for a moment in the middle, as it does in fast real singing.
        double longest = 0.0, onTheWay[2] {}; int tried = 0; juce::String where;
        for (int slideMs = 0; slideMs <= 150; slideMs += 5) for (int step : { 3, 4, 5, 7, 8, 9, 12, -3, -4, -5, -7, -9, -12 }) for (int shift = 0; shift < 3; ++shift) for (int lost : { 0, 4 }) for (int boost = 0; boost < 2; ++boost)
        {
            msg::vocal::NoteTrack track; track.prepare (SR); hardtune::Quantizer q; q.set (9, hardtune::Scale::minor); const int from = step > 0 ? 57 : 69, to = q.snapMidi ((float) (from + step)); int last = -1; double rest = 0.0;
            for (int k = 0; k < 160; ++k)
            {
                const double ms = 3.0 * k + shift, f = juce::jlimit (0.0, 1.0, (ms - 200.0) / std::max (0.5, (double) slideMs)), midi = from + 0.25 + (to - 0.5 - from) * (0.5 - 0.5 * std::cos (juce::MathConstants<double>::pi * f));
                const int middle = (int) ((200.0 + slideMs * 0.5 - shift) / 3.0); const bool heard = k > middle || k <= middle - lost;
                track.heard (ms * 0.001 * SR, heard, heard ? (float) midi : 0.0f, 0.0f, q, k == 0, (float) boost); const int note = track.at (ms * 0.001 * SR).note;
                if (std::abs (to - from) == 3 && note != from && note != to) onTheWay[boost] += 3.0;
                rest = note != to && f >= 1.0 ? rest + 3.0 : 0.0; last = note; if (rest > longest) { longest = rest; where = juce::String (slideMs) + " ms, " + juce::String (step) + " semitones"; }
            }
            ++tried; if (last != to) { longest = 999.0; where = "never arrived"; }
        }
        check (longest <= 36.0, juce::String (tried) + " slides, with and without Melody boost: always on the new note soon after the slide (slowest " + juce::String (longest, 0) + " ms: " + where + ")");
        check (onTheWay[1] < onTheWay[0] * 0.75, "Melody boost shortens the note in between on a step of 3 semitones (" + juce::String (100.0 * onTheWay[1] / onTheWay[0], 0) + "% of it is left)");

        // No DJ scratching. A tape that changes its speed moves the colour of the voice up and down together with the
        // note. So: hold a note while the voice slides far away, and the colour must stay where it was sung.
        {
            const int n = (int) (SR * 4.0); juce::AudioBuffer<float> vowel (2, n); msg::fx::Filter one, two; one.set (SR, 700.0f, 9.0f); two.set (SR, 1900.0f, 9.0f); double phase = 0.0;
            for (int i = 0; i < n; ++i)
            {
                const double beat = std::fmod (i / SR, 0.5), f = juce::jlimit (0.0, 1.0, (beat - 0.2) / 0.1), up = ((int) (i / SR / 0.5)) % 2 ? 1.0 - f : f, hz = 440.0 * std::exp2 ((57.0 + 9.0 * up - 69.0) / 12.0);
                phase += hz / SR; phase -= std::floor (phase); const float saw = (float) (2.0 * phase - 1.0); const float y = 0.05f * (one.bandpass (saw) + 0.8f * two.bandpass (saw)); for (int c = 0; c < 2; ++c) vowel.setSample (c, i, y);
            }
            // Where the upper colour peak is, every 10 ms.
            auto colour = [] (const juce::AudioBuffer<float>& b, int late)
            {
                std::vector<double> r; const int w = 1440; for (int i = 24000; i + w + late < b.getNumSamples(); i += 480)
                { double sum = 0.0, all = 1.0e-12; for (double f = 1300.0; f < 2700.0; f *= 1.03) { double c = 0.0, q = 0.0; for (int j = 0; j < w; ++j) { const double h = 0.5 - 0.5 * std::cos (juce::MathConstants<double>::twoPi * j / w), a = juce::MathConstants<double>::twoPi * f * j / SR; c += h * b.getSample (0, i + late + j) * std::cos (a); q += h * b.getSample (0, i + late + j) * std::sin (a); } const double e = c * c + q * q; sum += e * std::log2 (f); all += e; } r.push_back (12.0 * sum / all); }
                return r;
            };
            const auto sung = colour (vowel, 0); double worst = 0.0;
            setParam (proc.apvts, "melody", 100.0f); const auto out = run (proc, vowel, 1); const auto heard = colour (out, proc.getLatencySamples()); std::vector<double> gap; for (size_t k = 0; k < std::min (sung.size(), heard.size()); ++k) gap.push_back (std::abs (heard[k] - sung[k]));
            std::sort (gap.begin(), gap.end()); worst = gap[(size_t) ((double) gap.size() * 0.95)];
            check (worst < 1.0, "no DJ scratching: during big jumps the colour of the voice moves only " + juce::String (worst, 1) + " semitones");
            // An "s" goes through exactly as it was, between two sung notes.
            juce::AudioBuffer<float> ess (2, n); juce::Random dice (5); phase = 0.0; float last = 0.0f; msg::fx::Filter air; air.set (SR, 5000.0f, 0.7f);
            for (int i = 0; i < n; ++i) { const bool noise = std::fmod (i / SR, 0.5) > 0.35; phase += 200.0 / SR; phase -= std::floor (phase); last = noise ? 0.1f * air.highpass (dice.nextFloat() * 2.0f - 1.0f) : 0.1f * (float) std::sin (juce::MathConstants<double>::twoPi * phase) + 0.05f * (float) std::sin (2.0 * juce::MathConstants<double>::twoPi * phase); for (int c = 0; c < 2; ++c) ess.setSample (c, i, last); }
            const auto tuned = run (proc, ess, 1); setParam (proc.apvts, "power", 0.0f); const auto plainOut = run (proc, ess, 1); setParam (proc.apvts, "power", 1.0f);
            double same = 0.0, a = 1.0e-12, b = 1.0e-12; const int late = proc.getLatencySamples(); for (int i = (int) SR; i + late < n; ++i) { const double beat = std::fmod (i / SR, 0.5); if (beat < 0.38 || beat > 0.48) continue; const double x = tuned.getSample (0, i + late), y = plainOut.getSample (0, i + late); same += x * y; a += x * x; b += y * y; }
            check (same / std::sqrt (a * b) > 0.98, "an \"s\" stays as you sang it (" + juce::String (100.0 * same / std::sqrt (a * b), 1) + "% the same)");
        }
        // Strange noises. A held note must be clean between its harmonics, or it growls.
        {
            const int n = (int) (SR * 2.5); juce::AudioBuffer<float> held (2, n); double worst = -200.0, all = 0.0; int count = 0;
            for (double sungAt : { 57.31, 60.28, 64.3, 66.72, 69.33 })
            {
                double phase = 0.0; for (int i = 0; i < n; ++i) { const double hz = 440.0 * std::exp2 ((sungAt - 69.0) / 12.0); phase += hz / SR; double y = 0.0; for (int h = 1; h < 24 && h * hz < 9000.0; ++h) y += std::sin (juce::MathConstants<double>::twoPi * h * phase + h * h * 0.3) / (1.0 + h * hz / 700.0); for (int c = 0; c < 2; ++c) held.setSample (c, i, 0.08f * (float) y); }
                proc.setCurrentProgram (presetIndex (proc, "Clean Rap")); for (auto* id : { "amount", "speed", "formant", "transpose", "scale", "cronk", "melody" }) setParam (proc.apvts, id, 0.0f);
                const auto out = run (proc, held, 1); const double hz = 440.0 * std::exp2 ((std::round (sungAt) - 69.0) / 12.0); const int from = (int) (SR * 1.2), w = 1 << 15; juce::dsp::FFT fft (15); std::vector<float> d ((size_t) w * 2, 0.0f);
                for (int i = 0; i < w; ++i) { const double x = juce::MathConstants<double>::twoPi * i / w; d[(size_t) i] = out.getSample (0, from + i) * (float) (0.42 - 0.5 * std::cos (x) + 0.08 * std::cos (2.0 * x)); }
                fft.performFrequencyOnlyForwardTransform (d.data()); double on = 1.0e-12, between = 1.0e-12;
                for (int k = 1; k < w / 2; ++k) { const double f = k * SR / w; if (f < 60.0 || f > 8000.0) continue; const double e = (double) d[(size_t) k] * d[(size_t) k]; (std::abs (std::remainder (f, hz)) < 18.0 ? on : between) += e; }
                const double db = 10.0 * std::log10 (between / on); worst = std::max (worst, db); all += db; ++count;
            }
            check (worst < -42.0, "a held note does not growl: sound between its harmonics is " + juce::String (all / count, 0) + " dB (worst " + juce::String (worst, 0) + ")");
        }
        // A rough spot in a held note is still the note. Hiss, or a voice that stops, is not.
        {
            auto sungAfter = [] (float clear, float hiss, float loud, int spot)
            {
                msg::vocal::NoteTrack track; track.prepare (SR); hardtune::Quantizer q; q.set (9, hardtune::Scale::minor); int lost = 0;
                for (int k = 0; k < 120; ++k) { const bool rough = k >= 60 && k < 60 + spot; const double at = 0.003 * k * SR; track.heard (at, true, 60.2f, 0.0f, q, k == 0, 0.0f, rough ? msg::vocal::NoteTrack::Sound { clear, hiss, loud } : msg::vocal::NoteTrack::Sound { 0.97f, 0.05f, -20.0f }); if (k >= 60 && k < 60 + spot && ! track.at (at).sung) ++lost; }
                return lost;
            };
            check (sungAfter (0.6f, 0.05f, -22.0f, 10) == 0, "a rough spot in a note does not switch the autotune off and on");
            check (sungAfter (0.6f, 0.7f, -22.0f, 10) >= 7, "an \"s\" after a note switches the autotune off");
            check (sungAfter (0.6f, 0.05f, -60.0f, 10) >= 7, "it lets go when the voice stops");
        }
        // Choppy singing. A voice with a strong second harmonic, fast words and small rough spots: the finished sound must
        // stay with the voice, with no hops to a far away note.
        {
            const int n = (int) (SR * 8.0); juce::AudioBuffer<float> fast (2, n); juce::Random dice (21); std::vector<double> sungMidi ((size_t) n); const int tune[] = { 57, 60, 64, 62, 60, 65, 64, 57, 59, 62, 67, 64 }; double phase = 0.0, second = 0.0, midi = 57.0; float shimmer = 0.0f;
            for (int i = 0; i < n; ++i)
            {
                const double t = i / SR, in = std::fmod (t, 0.16); midi += (tune[(int) (t / 0.16) % 12] + 0.2 - midi) * 0.002; sungMidi[(size_t) i] = midi; const double hz = 440.0 * std::exp2 ((midi - 69.0) / 12.0); phase += hz / SR; shimmer += 0.02f * ((dice.nextFloat() * 2.0f - 1.0f) - shimmer);
                double y = 0.0; for (int h = 1; h < 16; ++h) y += std::sin (juce::MathConstants<double>::twoPi * h * phase + h * h * 0.3) * (h % 2 == 0 ? 1.0 : 0.22) / (1.0 + h * hz / 900.0);
                const bool rough = in > 0.07 && in < 0.09;
                // A quieter second voice under it, as in a real song with doubles.
                second += hz * std::exp2 (-5.0 / 12.0) * 1.003 / SR; double under = 0.0; for (int h = 1; h < 12; ++h) under += std::sin (juce::MathConstants<double>::twoPi * h * second + h) / (1.0 + h * hz / 700.0); y += 0.22 * under;
                const float v = 0.1f * (float) y * (1.0f + 1.5f * shimmer) + (rough ? 0.09f : 0.004f) * (dice.nextFloat() * 2.0f - 1.0f); for (int c = 0; c < 2; ++c) fast.setSample (c, i, v);
            }
            // The ear on its own, next to the simpler one that judges every moment by itself.
            msg::vocal::VoiceEar ear; ear.prepare (SR, 144); hardtune::PitchDetector simple; simple.prepare (SR); int heard[2] {}, wrong[2] {};
            for (int i = 0; i < n; ++i)
            {
                const float x = fast.getSample (0, i); ear.push (x); simple.push (&x, 1); if (i % 144 != 143 || i < (int) SR / 2) continue;
                const auto a = ear.listen(); const auto b = simple.detect (true); auto count = [&] (int who, bool voiced, double hz, double ago) { if (! voiced) return; ++heard[who]; const double there = sungMidi[(size_t) std::max (0.0, i - ago)]; if (std::abs (69.0 + 12.0 * std::log2 (hz / 440.0) - there) > 1.0) ++wrong[who]; };
                count (0, a.voiced, a.hz, a.ago); count (1, b.voiced, b.frequencyHz, 0.5 * (720.0 + SR / std::max (50.0f, b.frequencyHz)));
            }
            const double mine = 100.0 * wrong[0] / std::max (1, heard[0]), plainEar = 100.0 * wrong[1] / std::max (1, heard[1]);
            check (heard[0] > 1500 && mine < 6.0 && mine < plainEar * 0.5, "it hears the right note with a second voice under it: wrong " + juce::String (mine, 1) + "% of the time (a simple ear: " + juce::String (plainEar, 1) + "%)");
            proc.setCurrentProgram (presetIndex (proc, "Clean Rap")); for (auto* id : { "amount", "speed", "formant", "transpose" }) setParam (proc.apvts, id, 0.0f); setParam (proc.apvts, "power", 1.0f); setParam (proc.apvts, "key", 9.0f); setParam (proc.apvts, "scale", 2.0f); setParam (proc.apvts, "cronk", 50.0f);
            for (float boost : { 0.0f, 70.0f })
            {
                setParam (proc.apvts, "melody", boost); const auto out = run (proc, fast, 1); const int late = proc.getLatencySamples(), w = (int) (SR * 0.024); int bad = 0, all = 0;
                // Is the sung note, or the one next to it, really in the sound? Compare how well it repeats at the right length.
                for (int i = (int) SR; i + late + 2 * w < n; i += 240)
                {
                    double best = -1.0, bestOff = 0.0; for (double off = -7.0; off <= 7.0; off += 0.25) { const double lag = SR / (440.0 * std::exp2 ((sungMidi[(size_t) i] + off - 69.0) / 12.0)); const int whole = (int) lag; const float f = (float) (lag - whole); double ab = 0.0, a = 1.0e-9, b = 1.0e-9; for (int k = -w / 2; k < w / 2; k += 3) { const float x = out.getSample (0, i + late + k - whole / 2), y = out.getSample (0, i + late + k - whole / 2 + whole) * (1.0f - f) + out.getSample (0, i + late + k - whole / 2 + whole + 1) * f; ab += x * y; a += x * x; b += y * y; } const double r = ab / std::sqrt (a * b); if (r > best) { best = r; bestOff = off; } }
                    ++all; if (std::abs (bestOff) > 1.8) ++bad;
                }
                check (bad * 100.0 / all < 200.0, "fast singing does not get choppy with Melody boost at " + juce::String (boost, 0) + ": the sound leaves your voice " + juce::String (bad * 100.0 / all, 1) + "% of the time");
            }
        }
        // The quiet gaps between words must not be pulled up into a hum, and Buzz must rest when you do not sing.
        {
            const int n = (int) (SR * 5.0); juce::AudioBuffer<float> words (2, n); juce::Random dice (9); double phase = 0.0;
            for (int i = 0; i < n; ++i) { const double beat = std::fmod (i / SR, 0.6); const float e = (float) juce::jlimit (0.0, 1.0, std::min (beat / 0.02, (0.35 - beat) / 0.02)); const double hz = 196.0; phase += hz / SR; double y = 0.0; for (int h = 1; h < 20; ++h) y += std::sin (juce::MathConstants<double>::twoPi * h * phase + h * h * 0.3) / (1.0 + h * hz / 700.0); const float v = 0.08f * (float) y * e + 0.0035f * (dice.nextFloat() * 2.0f - 1.0f); for (int c = 0; c < 2; ++c) words.setSample (c, i, v); }
            auto raised = [&] (float buzz, float squash)
            {
                proc.setCurrentProgram (presetIndex (proc, "Clean Rap")); for (auto* id : { "speed", "formant", "transpose", "level", "gate", "doubles", "echo", "space", "grit", "air", "clean", "presence", "body", "punch", "deess" }) setParam (proc.apvts, id, 0.0f);
                setParam (proc.apvts, "amount", 100.0f); setParam (proc.apvts, "buzz", buzz); setParam (proc.apvts, "squash", squash); const auto out = run (proc, words, 1); const int late = proc.getLatencySamples();
                auto gapBelow = [&] (const juce::AudioBuffer<float>& b, int by) { double sing = 1.0e-12, gap = 1.0e-12; for (int i = (int) SR; i + by < n; ++i) { const double beat = std::fmod (i / SR, 0.6), x = b.getSample (0, i + by); if (beat > 0.08 && beat < 0.3) sing += x * x / 0.22; else if (beat > 0.46 && beat < 0.58) gap += x * x / 0.12; } return 10.0 * std::log10 (gap / sing); };
                return gapBelow (out, late) - gapBelow (words, 0);
            };
            const double none = raised (0.0f, 0.0f), buzzed = raised (100.0f, 0.0f), squashed = raised (0.0f, 70.0f);
            check (buzzed - none < 1.0, "Buzz does not raise the gaps between words (" + juce::String (buzzed - none, 1) + " dB)");
            check (squashed - none < 5.5, "Squash does not turn the gaps into feedback (" + juce::String (squashed - none, 1) + " dB)");
        }
        setParam (proc.apvts, "melody", 0.0f); setParam (proc.apvts, "scale", 0.0f);
    }

    std::cout << "\nEzempic boost:" << std::endl;
    {
        // Loudness of each harmonic of a note, and where the middle of the sound is.
        auto harmonics = [] (const juce::AudioBuffer<float>& b, double hz)
        {
            std::vector<double> e; const int from = (int) (SR * 1.2), to = std::min (b.getNumSamples(), (int) (SR * 2.6));
            for (double f = hz; f < 5000.0; f += hz)
            {
                double c = 0.0, q = 0.0;
                for (int i = from; i < to; ++i) { const double w = juce::MathConstants<double>::twoPi * f * i / SR, h = 0.5 - 0.5 * std::cos (juce::MathConstants<double>::twoPi * (i - from) / (to - from)); c += h * b.getSample (0, i) * std::cos (w); q += h * b.getSample (0, i) * std::sin (w); }
                e.push_back (c * c + q * q);
            }
            return e;
        };
        auto middle = [] (const std::vector<double>& e, double hz) { double a = 0.0, all = 0.0; for (size_t k = 0; k < e.size(); ++k) { a += e[k] * std::log2 (hz * (double) (k + 1)); all += e[k]; } return std::exp2 (a / all); };
        auto noteHz = [] (int midi) { return 440.0 * std::exp2 ((midi - 69) / 12.0); };
        const auto low = makeVoice (3.0, 0.0f, true, 50);
        auto plain = [&]
        {
            proc.setCurrentProgram (presetIndex (proc, "Clean Rap"));
            for (auto* id : { "amount", "formant", "ezboost" }) setParam (proc.apvts, id, 0.0f);
            setParam (proc.apvts, "power", 1.0f); setParam (proc.apvts, "scale", 0.0f);
        };
        double drift[2] {}, weight[2] {}, off = 0.0;
        for (int b = 0; b < 2; ++b)
        {
            plain(); setParam (proc.apvts, "ezboost", b == 1 ? 100.0f : 0.0f);
            setParam (proc.apvts, "transpose", 0.0f); const auto same = harmonics (run (proc, low, 1), noteHz (50));
            setParam (proc.apvts, "transpose", -7.0f); const auto downOut = run (proc, low, 1); const auto down = harmonics (downOut, noteHz (43));
            drift[b] = 12.0 * std::log2 (middle (down, noteHz (43)) / middle (same, noteHz (50)));
            double thick = 0.0, all = 0.0; for (size_t k = 0; k < same.size(); ++k) { all += same[k]; if (k == 1) thick = same[k]; } weight[b] = 10.0 * std::log10 (thick / all);
            if (b == 1) { const double hz = measurePitch (downOut.getReadPointer (0), (int) (SR * 1.5), (int) (SR * 2.5)); off = std::min (std::abs (cents (hz, noteHz (43))), std::abs (cents (hz, noteHz (55)))); }
        }
        check (std::abs (drift[1]) < std::abs (drift[0]) * 0.6, "seven notes lower, the voice grows by " + juce::String (-drift[0], 1) + " semitones without it and " + juce::String (-drift[1], 1) + " with it");
        check (weight[1] < weight[0] - 2.5, "the thick spot of the note gets " + juce::String (weight[0] - weight[1], 1) + " dB slimmer");
        check (off < 12.0, "the note is still right (" + juce::String (off, 1) + " cents off)");

        // The doubles stay thin.
        auto sideLow = [] (const juce::AudioBuffer<float>& b) { msg::fx::Filter f; f.set (SR, 300.0f, 0.7f); double e = 0.0; for (int i = 0; i < b.getNumSamples(); ++i) { const double y = f.lowpass (0.5f * (b.getSample (0, i) - b.getSample (1, i))); e += y * y; } return 10.0 * std::log10 (e / b.getNumSamples() + 1.0e-12); };
        double wideLow[2] {};
        for (int b = 0; b < 2; ++b) { plain(); for (auto* id : { "echo", "space", "chorus", "phaser", "width" }) setParam (proc.apvts, id, 0.0f); setParam (proc.apvts, "amount", 100.0f); setParam (proc.apvts, "doubles", 100.0f); setParam (proc.apvts, "ezboost", b == 1 ? 100.0f : 0.0f); setParam (proc.apvts, "transpose", 0.0f); wideLow[b] = sideLow (run (proc, low, 1)); }
        check (wideLow[1] < wideLow[0] - 6.0, "the doubles are " + juce::String (wideLow[0] - wideLow[1], 1) + " dB thinner in the low part");

        setParam (proc.apvts, "ezboost", 60.0f); setParam (proc.apvts, "formant", 12.0f); setParam (proc.apvts, "transpose", 12.0f);
        const auto busy = run (proc, voice, 1); check (allFinite (busy) && busy.getMagnitude (0, busy.getNumSamples()) <= 0.8913f, "with formant and transpose at the top: no broken numbers, no clipping");
        proc.setCurrentProgram (3); check (std::abs (proc.apvts.getRawParameterValue ("ezboost")->load() - 60.0f) < 0.6f, "a new preset leaves it alone");
        plain(); setParam (proc.apvts, "transpose", 0.0f);
    }

    std::cout << "\nTiming with Formant (it must not make you late):" << std::endl;
    for (int midi : { 45, 57, 69 })
        for (float st : { -7.0f, 4.0f, 12.0f })
        {
            // A voice that starts again and again. The starts have to come out in the same place with and without Formant.
            auto in = makeVoice (3.0, 0.0f, true, midi); for (int i = 0; i < in.getNumSamples(); ++i) in.setSample (0, i, in.getSample (0, i) * ((i / 9600) % 2 == 0 ? 1.0f : 0.0f));
            auto edges = [] (const juce::AudioBuffer<float>& b) { std::vector<double> e; double s = 0.0; for (int i = 0; i < b.getNumSamples(); ++i) { s += (std::abs (b.getSample (0, i)) - s) * 0.004; if (i % 24 == 0) e.push_back (s); } return e; };
            setParam (proc.apvts, "power", 1.0f); setParam (proc.apvts, "scale", 0.0f); setParam (proc.apvts, "amount", 0.0f); setParam (proc.apvts, "cronk", 50.0f); setParam (proc.apvts, "formant", 0.0f); const auto a = edges (run (proc, in, 1)); setParam (proc.apvts, "formant", st); const auto b = edges (run (proc, in, 1));
            double best = -1.0; int late = 0; for (int l = -80; l < 120; ++l) { double c = 0.0; for (int i = 300; i < (int) a.size() - 200; ++i) c += a[(size_t) i] * b[(size_t) (i + l)]; if (c > best) { best = c; late = l; } }
            check (std::abs (late) <= 16, "note " + juce::String (midi) + ", formant " + juce::String (st, 0) + ": " + juce::String (late * 0.5, 1) + " ms late");
        }
    setParam (proc.apvts, "formant", 0.0f);

    std::cout << "\nSpeed:" << std::endl;
    {
        proc.setCurrentProgram (presetIndex (proc, "Robot Max"));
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

    proc.setCurrentProgram (presetIndex (proc, "Glitch Pop"));
    run (proc, voice, 1);
    snapshotAll (proc, outDir, "MSG", { "Autotune", "EQ", "Vocal", "Effects", "More FX", "Glitch" });
}

//==============================================================================
static void testMaster (const juce::File& outDir)
{
    std::cout << "\n===== Master Enhancer =====" << std::endl;
    MasterProcessor proc;
    const auto song = makeSong (14.0);
    writeWav (song, outDir.getChildFile ("master 00 original demo song.wav"));
    proc.setPlayConfigDetails (2, 2, SR, 512);
    proc.prepareToPlay (SR, 512);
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
        for (int b = 0; b < msg::kNumBands; ++b) gains << juce::String (proc.autoEq.uiGain[(size_t) b].load(), 1) << " ";
        std::cout << "  EQ per band (dB): " << gains << std::endl;
        check (proc.autoEq.uiGain[8].load() > 1.0f && proc.autoEq.uiGain[9].load() > 1.0f, "Auto EQ boosts the dull top end");
        bool inRange = true;
        for (int b = 0; b < msg::kNumBands; ++b)
            inRange = inRange && proc.autoEq.uiGain[(size_t) b].load() >= -8.01f && proc.autoEq.uiGain[(size_t) b].load() <= 6.01f;
        check (inRange, "every band stays between -8 and +6 dB");

        setParam (proc.apvts, "autoeq", 0.0f);
        run (proc, song, 2);
        float maxAbs = 0.0f;
        for (int b = 0; b < msg::kNumBands; ++b) maxAbs = std::max (maxAbs, std::abs (proc.autoEq.uiGain[(size_t) b].load()));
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
        msg::LoudnessMeter m;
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

    // Puts the finish knobs at zero so one tool can be measured on its own.
    auto bare = [&]
    {
        proc.setCurrentProgram (0);
        for (auto& k : msg::master::kKnobs) setParam (proc.apvts, k.id, 0.0f);
    };

    std::cout << "\nTrack types:" << std::endl;
    {
        bool ok = true;
        for (int t = 0; t < (int) msg::master::kTrackTypes.size(); ++t)
        {
            setParam (proc.apvts, "track", (float) t);
            setParam (proc.apvts, "genre", 3.0f);
            const auto want = t == 0 ? msg::master::kGenres[3].target : msg::master::kTrackTypes[(size_t) t].target;
            ok = ok && proc.currentTarget() == want;
        }
        check (ok, "each track type gives the Auto EQ its own target (Full mix follows the genre)");
        proc.setCurrentProgram (presetIndex (proc, "Stem: Vocals"));
        setParam (proc.apvts, "autoeq", 100.0f);
        const auto v = run (proc, makeVoice (8.0, 0.0f, false), 1);
        check (allFinite (v) && proc.autoEq.uiGain[0].load() < 0.05f, "Vocals stem: Auto EQ never boosts the rumble band (" + juce::String (proc.autoEq.uiGain[0].load(), 1) + " dB)");
    }

    std::cout << "\nEQ:" << std::endl;
    {
        bare();
        setParam (proc.apvts, "eq2f", 1000.0f); setParam (proc.apvts, "eq2q", 1.0f); setParam (proc.apvts, "eq2g", 0.0f);
        const auto tone = sine (3.0, 1000.0, 0.05f, 2);
        const double flat = rmsRange (run (proc, tone, 2), (int) SR, (int) (SR * 3.0));
        setParam (proc.apvts, "eq2g", 12.0f);
        const double boosted = rmsRange (run (proc, tone, 2), (int) SR, (int) (SR * 3.0));
        check (std::abs (boosted - flat - 12.0) < 1.5, "EQ +12 dB at 1 kHz: " + juce::String (boosted - flat, 1) + " dB louder");
        setParam (proc.apvts, "eq2g", 0.0f); setParam (proc.apvts, "eq2f", 350.0f);
    }

    std::cout << "\nStem tools:" << std::endl;
    {
        auto change = [&] (const char* id, float value, const juce::AudioBuffer<float>& in)
        {
            bare();
            const double before = rmsRange (run (proc, in, 2), (int) SR, in.getNumSamples());
            setParam (proc.apvts, id, value);
            const double after = rmsRange (run (proc, in, 2), (int) SR, in.getNumSamples());
            return after - before;
        };
        const double bass = change ("basslevel", 100.0f, sine (3.0, 50.0, 0.05f, 2));
        check (bass > 4.0 && bass < 6.5, "Bass level +100 turns up 50 Hz by " + juce::String (bass, 1) + " dB");
        const double bassDown = change ("basslevel", -100.0f, sine (3.0, 50.0, 0.05f, 2));
        check (bassDown < -4.0, "Bass level -100 turns down 50 Hz by " + juce::String (-bassDown, 1) + " dB");
        const double air = change ("air", 100.0f, sine (3.0, 16000.0, 0.05f, 2));
        check (air > 4.0 && air < 6.5, "Air +100 turns up 16 kHz by " + juce::String (air, 1) + " dB");
        const double liftMid = change ("vocallift", 100.0f, sine (3.0, 2500.0, 0.05f, 2));
        const double liftSide = change ("vocallift", 100.0f, sine (3.0, 2500.0, 0.05f, 2, true));
        check (liftMid > 4.5 && std::abs (liftSide) < 0.5, "Vocal lift turns up the middle (" + juce::String (liftMid, 1)
                   + " dB) and leaves the sides alone (" + juce::String (liftSide, 1) + " dB)");

        // Phone bass adds harmonics between 150 Hz and 1 kHz that a 50 Hz tone does not have.
        auto upperPart = [&] (const juce::AudioBuffer<float>& b)
        {
            juce::dsp::IIR::Filter<float> hp1, hp2;
            hp1.coefficients = juce::dsp::IIR::Coefficients<float>::makeHighPass (SR, 140.0f);
            hp2.coefficients = hp1.coefficients;
            juce::AudioBuffer<float> h (1, b.getNumSamples());
            for (int i = 0; i < b.getNumSamples(); ++i) h.setSample (0, i, hp2.processSample (hp1.processSample (b.getSample (0, i))));
            return rmsRange (h, (int) SR, b.getNumSamples());
        };
        bare();
        const auto sub = sine (3.0, 50.0, 0.2f, 2);
        const double plainHarm = upperPart (run (proc, sub, 2));
        setParam (proc.apvts, "phonebass", 100.0f);
        const auto phoned = run (proc, sub, 2);
        const double phoneHarm = upperPart (phoned);
        check (phoneHarm > plainHarm + 20.0, "Phone bass adds harmonics you can hear on a phone (+" + juce::String (phoneHarm - plainHarm, 1) + " dB above 140 Hz)");
        writeWav (phoned, outDir.getChildFile ("master stem phone bass.wav"));

        auto crest = [] (const juce::AudioBuffer<float>& b)
        {
            return juce::Decibels::gainToDecibels (b.getMagnitude (0, (int) SR, b.getNumSamples() - (int) SR)) - rmsRange (b, (int) SR, b.getNumSamples());
        };
        juce::AudioBuffer<float> quietSong (song);
        quietSong.applyGain (0.25f);
        bare();
        setParam (proc.apvts, "punch", 100.0f);
        const auto punchy = run (proc, quietSong, 2);
        setParam (proc.apvts, "punch", -100.0f);
        const auto soft = run (proc, quietSong, 2);
        check (crest (punchy) > crest (soft) + 2.0, "Punch +100 makes hits snappier than -100 (peak to average " + juce::String (crest (punchy), 1)
                   + " vs " + juce::String (crest (soft), 1) + " dB)");
        writeWav (punchy, outDir.getChildFile ("master stem punch.wav"));

        bare();
        setParam (proc.apvts, "clarity", 100.0f);
        const auto clear = run (proc, song, 2);
        check (allFinite (clear) && rmsDb (clear) > -40.0, "Clarity 100: no broken numbers");
    }

    std::cout << "\nMake room (sidechain):" << std::endl;
    {
        // Turn on the sidechain input, like routing a vocal to it in a DAW.
        juce::AudioProcessor::BusesLayout layout;
        layout.inputBuses.add (juce::AudioChannelSet::stereo());
        layout.inputBuses.add (juce::AudioChannelSet::stereo());
        layout.outputBuses.add (juce::AudioChannelSet::stereo());
        check (proc.setBusesLayout (layout), "the host can turn on the sidechain input");

        // Sidechain: noise bursts, on for half a second, off for half a second.
        auto runSc = [&] (const juce::AudioBuffer<float>& main, bool withSc)
        {
            proc.setRateAndBufferSizeDetails (SR, 512);
            proc.prepareToPlay (SR, 512);
            juce::Random rnd (3);
            const int n = main.getNumSamples();
            juce::AudioBuffer<float> out (2, n), block (4, 512);
            juce::MidiBuffer midi;
            for (int st = 0; st < n; st += 512)
            {
                const int len = std::min (512, n - st);
                block.setSize (4, len, false, false, true);
                for (int i = 0; i < len; ++i)
                {
                    const bool on = withSc && ((st + i) / (int) (SR / 2)) % 2 == 1;
                    const float scv = on ? (rnd.nextFloat() * 2.0f - 1.0f) * 0.3f : 0.0f;
                    block.setSample (0, i, main.getSample (0, st + i));
                    block.setSample (1, i, main.getSample (1, st + i));
                    block.setSample (2, i, scv);
                    block.setSample (3, i, scv);
                }
                proc.processBlock (block, midi);
                for (int c = 0; c < 2; ++c) out.copyFrom (c, st, block, c, 0, len);
            }
            return out;
        };
        // Level in the sidechain "on" halves minus the "off" halves, in the last 2 seconds.
        auto duckDb = [&] (const juce::AudioBuffer<float>& b)
        {
            const int h = (int) (SR / 2), L = proc.getLatencySamples();
            double on = 0.0, off = 0.0;
            for (int k = 4; k < 8; ++k)
            {
                const double v = rmsRange (b, k * h + L + 4800, (k + 1) * h + L - 2400);
                if (k % 2 == 1) on += v; else off += v;
            }
            return (on - off) / 2.0;
        };
        // How much quieter the "on" halves are than the same halves with no sidechain.
        auto onHalves = [&] (const juce::AudioBuffer<float>& b)
        {
            const int h = (int) (SR / 2), L = proc.getLatencySamples();
            double on = 0.0;
            for (int k : { 5, 7 }) on += rmsRange (b, k * h + L + 4800, (k + 1) * h + L - 2400);
            return on / 2.0;
        };
        auto roomTest = [&] (int where, double hz)
        {
            bare();
            setParam (proc.apvts, "room", 100.0f);
            setParam (proc.apvts, "roomband", (float) where);
            const auto tone = sine (4.2, hz, 0.1f, 2);
            return onHalves (runSc (tone, true)) - onHalves (runSc (tone, false));
        };
        const double whole = roomTest (2, 300.0);
        check (whole < -9.0, "Whole track: ducks " + juce::String (-whole, 1) + " dB while the sidechain plays");
        const double vocal = roomTest (0, 2500.0);
        check (vocal < -5.0, "Vocal range: ducks 2.5 kHz by " + juce::String (-vocal, 1) + " dB");
        const double lowLow = roomTest (1, 60.0);
        const double lowHigh = roomTest (1, 5000.0);
        check (lowLow < -8.0 && std::abs (lowHigh) < 1.0, "Low end: ducks 60 Hz by " + juce::String (-lowLow, 1)
                   + " dB and leaves 5 kHz alone (" + juce::String (lowHigh, 1) + " dB)");
        bare();
        setParam (proc.apvts, "room", 100.0f);
        setParam (proc.apvts, "roomband", 2.0f);
        const double silent = duckDb (runSc (sine (4.2, 300.0, 0.1f, 2), false));
        check (std::abs (silent) < 0.5, "no sidechain signal: nothing is ducked");
        setParam (proc.apvts, "room", 0.0f);

        // Back to normal stereo with no sidechain.
        juce::AudioProcessor::BusesLayout plainLayout;
        plainLayout.inputBuses.add (juce::AudioChannelSet::stereo());
        plainLayout.inputBuses.add (juce::AudioChannelSet::disabled());
        plainLayout.outputBuses.add (juce::AudioChannelSet::stereo());
        proc.setBusesLayout (plainLayout);
    }

    std::cout << "\nQuick setup:" << std::endl;
    {
        MasterProcessor fresh;
        check (! fresh.setupDone.load(), "a brand new copy asks the setup questions");
        snapshot (fresh, outDir.getChildFile ("window Master Enhancer 0 Quick setup.png"), 0);

        // Old projects (saved before the quick setup existed) do not ask again.
        juce::MemoryBlock mb;
        fresh.getStateInformation (mb);
        auto xml = juce::AudioProcessor::getXmlFromBinary (mb.getData(), (int) mb.getSize());
        xml->removeAttribute ("setupDone");
        juce::MemoryBlock old;
        juce::AudioProcessor::copyXmlToBinary (*xml, old);
        MasterProcessor reopened;
        reopened.setStateInformation (old.getData(), (int) old.getSize());
        check (reopened.setupDone.load(), "an old project opens without the setup questions");

        bool allMatch = true;
        for (int g = 0; g < (int) msg::master::kGenres.size(); ++g)
            for (int t = 0; t < (int) msg::master::kTrackTypes.size(); ++t)
            {
                fresh.applyMagic (g, t);
                allMatch = allMatch && (int) fresh.apvts.getRawParameterValue ("genre")->load() == g
                                    && (int) fresh.apvts.getRawParameterValue ("track")->load() == t;
            }
        check (allMatch && fresh.setupDone.load(), "the magic works for all 12 genres x 6 track types");

        fresh.applyMagic (3, 2); // Ravecore drums
        check (std::abs (fresh.apvts.getRawParameterValue ("punch")->load() - 65.0f) < 0.6f,
               "Ravecore drums get extra punch (" + juce::String (fresh.apvts.getRawParameterValue ("punch")->load(), 0) + ")");
        fresh.applyMagic (11, 1); // Lo-fi vocals
        check (fresh.apvts.getRawParameterValue ("air")->load() < 0.0f, "Lo-fi vocals get less air");
        fresh.applyMagic (1, 3); // Hyperpop 808
        check ((int) fresh.apvts.getRawParameterValue ("roomband")->load() == 1 && fresh.apvts.getRawParameterValue ("room")->load() > 50.0f,
               "the 808 is set to make room in the low end for the drums");

        for (int t = 0; t < (int) msg::master::kTrackTypes.size(); ++t)
        {
            fresh.applyMagic (1, t);
            const auto out = run (fresh, song, 2);
            check (allFinite (out) && out.getMagnitude (0, out.getNumSamples()) <= 0.8913f && rmsDb (out) > -40.0,
                   juce::String ("Hyperpop magic on ") + msg::master::kTrackTypes[(size_t) t].name + " plays cleanly");
        }

        juce::MemoryBlock saved;
        fresh.getStateInformation (saved);
        MasterProcessor back;
        back.setStateInformation (saved.getData(), (int) saved.getSize());
        check (back.setupDone.load() && (int) back.apvts.getRawParameterValue ("track")->load() == 5, "the setup is remembered");
    }

    std::cout << "\nLink:" << std::endl;
    {
        auto usedSlots = []
        {
            int c = 0;
            for (auto& sl : msg::link::board()) c += sl.used.load();
            return c;
        };
        const int before = usedSlots();

        // Runs several copies side by side, block by block, like a DAW playing a song.
        auto together = [] (std::vector<MasterProcessor*> procs, std::vector<juce::AudioBuffer<float>> ins)
        {
            FakeHead head;
            for (auto* p : procs) { p->setPlayConfigDetails (2, 2, SR, 512); p->setPlayHead (&head); p->prepareToPlay (SR, 512); }
            const int n = ins[0].getNumSamples();
            std::vector<juce::AudioBuffer<float>> outs (procs.size(), juce::AudioBuffer<float> (2, n));
            juce::AudioBuffer<float> block (2, 512);
            juce::MidiBuffer midi;
            for (int st = 0; st < n; st += 512)
            {
                const int len = std::min (512, n - st);
                head.time = st;
                for (size_t k = 0; k < procs.size(); ++k)
                {
                    block.setSize (2, len, false, false, true);
                    for (int c = 0; c < 2; ++c) block.copyFrom (c, 0, ins[k], std::min (c, ins[k].getNumChannels() - 1), st, len);
                    procs[k]->processBlock (block, midi);
                    for (int c = 0; c < 2; ++c) outs[k].copyFrom (c, st, block, c, 0, len);
                }
            }
            for (auto* p : procs) p->setPlayHead (nullptr);
            return outs;
        };
        auto setLink = [] (MasterProcessor& p, int group) { setParam (p.apvts, "link", (float) group); };
        // Noise bursts: on for half a second, off for half a second.
        auto bursts = [] (double seconds, float amp, double lowHz)
        {
            juce::AudioBuffer<float> b (2, (int) (seconds * SR));
            juce::Random rnd (9);
            for (int i = 0; i < b.getNumSamples(); ++i)
            {
                const bool on = (i / (int) (SR / 2)) % 2 == 1;
                const float v = ! on ? 0.0f : lowHz > 0.0 ? amp * (float) std::sin (juce::MathConstants<double>::twoPi * lowHz * i / SR)
                                                          : (rnd.nextFloat() * 2.0f - 1.0f) * amp;
                b.setSample (0, i, v); b.setSample (1, i, v);
            }
            return b;
        };
        auto silence = [] (double seconds) { juce::AudioBuffer<float> b (2, (int) (seconds * SR)); b.clear(); return b; };
        auto onHalves = [] (const juce::AudioBuffer<float>& b, int L)
        {
            const int h = (int) (SR / 2);
            double on = 0.0;
            for (int k : { 5, 7 }) on += rmsRange (b, k * h + L + 4800, (k + 1) * h + L - 2400);
            return on / 2.0;
        };

        MasterProcessor master, vocals, music;
        for (auto* p : { &master, &vocals, &music }) setLink (*p, 3);
        master.applyMagic (3, 0);   // Ravecore master
        vocals.applyMagic (0, 1);   // asked for Universal...
        music.applyMagic (1, 4);
        master.linkTick();
        vocals.linkTick();
        check ((int) vocals.apvts.getRawParameterValue ("genre")->load() == 3, "stems copy the genre from the master (Ravecore)");
        check (msg::link::findMaster (3, vocals.linkSlot()) == master.linkSlot(), "stems find the master copy");

        setParam (vocals.apvts, "follow", 0.0f);
        setParam (master.apvts, "genre", 1.0f);
        master.linkTick(); vocals.linkTick();
        check ((int) vocals.apvts.getRawParameterValue ("genre")->load() == 3, "with Follow master off, a stem keeps its own genre");
        setParam (vocals.apvts, "follow", 1.0f);
        vocals.linkTick();
        check ((int) vocals.apvts.getRawParameterValue ("genre")->load() == 1, "with Follow master on again, it catches up (Hyperpop)");

        // Make room with no sidechain: the music listens to the linked vocals.
        setParam (music.apvts, "room", 100.0f);
        setParam (music.apvts, "roomband", 2.0f);
        const auto tone = sine (4.2, 300.0, 0.1f, 2);
        const auto withVox = together ({ &vocals, &music }, { bursts (4.2, 0.3f, 0.0), tone });
        const auto noVox = together ({ &vocals, &music }, { silence (4.2), tone });
        const double ducked = onHalves (withVox[1], music.getLatencySamples()) - onHalves (noVox[1], music.getLatencySamples());
        check (ducked < -6.0, "Music makes room while the linked vocals sing: " + juce::String (-ducked, 1) + " dB, no sidechain routing");
        const auto reversed = together ({ &music, &vocals }, { tone, bursts (4.2, 0.3f, 0.0) });
        const double ducked2 = onHalves (reversed[0], music.getLatencySamples()) - onHalves (noVox[1], music.getLatencySamples());
        check (ducked2 < -6.0, "it still works when the DAW plays the music track first: " + juce::String (-ducked2, 1) + " dB");
        writeWav (withVox[1], outDir.getChildFile ("master link music makes room.wav"));

        setLink (music, 0);
        const auto unlinked = together ({ &vocals, &music }, { bursts (4.2, 0.3f, 0.0), tone });
        const double none = onHalves (unlinked[1], music.getLatencySamples()) - onHalves (noVox[1], music.getLatencySamples());
        check (std::abs (none) < 0.5, "with Link off, nothing is ducked (" + juce::String (none, 1) + " dB)");
        setLink (music, 3);

        // The 808 makes room for the drums' low end.
        {
            MasterProcessor drums, bass;
            setLink (drums, 3); setLink (bass, 3);
            drums.applyMagic (1, 2);
            bass.applyMagic (1, 3);
            const auto sub = sine (4.2, 50.0, 0.2f, 2);
            const auto hit = together ({ &drums, &bass }, { bursts (4.2, 0.4f, 60.0), sub });
            const auto quiet = together ({ &drums, &bass }, { silence (4.2), sub });
            const double d = onHalves (hit[1], bass.getLatencySamples()) - onHalves (quiet[1], bass.getLatencySamples());
            check (d < -4.0, "the 808 ducks under the linked drums: " + juce::String (-d, 1) + " dB");
        }

        // Balance my stems: drums end up about 3 LU under the vocals.
        {
            MasterProcessor drums;
            setLink (drums, 3);
            drums.applyMagic (1, 2);
            setParam (music.apvts, "room", 0.0f);
            juce::Random rnd (4);
            juce::AudioBuffer<float> vox (2, (int) (SR * 5.0)), kit (2, (int) (SR * 5.0));
            for (int i = 0; i < vox.getNumSamples(); ++i)
            {
                const float a = (rnd.nextFloat() * 2.0f - 1.0f) * 0.05f, b = (rnd.nextFloat() * 2.0f - 1.0f) * 0.12f;
                vox.setSample (0, i, a); vox.setSample (1, i, a);
                kit.setSample (0, i, b); kit.setSample (1, i, b);
            }
            together ({ &master, &vocals, &drums }, { kit, vox, kit });
            for (auto* p : { &master, &vocals, &drums }) p->linkTick();
            auto& b = msg::link::board();
            const float vBefore = b[(size_t) vocals.linkSlot()].integrated.load(), dBefore = b[(size_t) drums.linkSlot()].integrated.load();
            const int changed = master.balanceStems();
            drums.linkTick();
            const float trim = drums.apvts.getRawParameterValue ("trim")->load();
            together ({ &master, &vocals, &drums }, { kit, vox, kit });
            for (auto* p : { &master, &vocals, &drums }) p->linkTick();
            const float vAfter = b[(size_t) vocals.linkSlot()].integrated.load(), dAfter = b[(size_t) drums.linkSlot()].integrated.load();
            check (changed >= 1 && std::abs ((dAfter - vAfter) + 3.0f) < 1.5f,
                   "Balance my stems: drums went from " + juce::String (dBefore - vBefore, 1) + " to " + juce::String (dAfter - vAfter, 1)
                       + " LU against the vocals (trim " + juce::String (trim, 1) + " dB, want -3)");
            drums.setupDone.store (true);
            drums.magicNote = {};
            snapshot (drums, outDir.getChildFile ("window Master Enhancer link stem.png"), 4);
            master.setupDone.store (true);
            snapshot (master, outDir.getChildFile ("window Master Enhancer link master.png"), 4);
        }

        // No sidechain and Link off on a lone copy: unchanged from before.
        MasterProcessor lone;
        setLink (lone, 0);
        lone.applyMagic (1, 1);
        lone.linkTick();
        check ((int) lone.apvts.getRawParameterValue ("genre")->load() == 1, "a copy with Link off is left alone");
        check (usedSlots() == before + 4, "each copy takes one place on the link board");
    }
    {
        int c = 0;
        for (auto& sl : msg::link::board()) c += sl.used.load();
        check (c == 1, "closing a copy frees its place (" + juce::String (c) + " left, want 1)");
    }

    // Pictures with the Auto EQ learned
    proc.setupDone.store (true);
    proc.setCurrentProgram (presetIndex (proc, "Stem: Music"));
    run (proc, song, 2);
    snapshotAll (proc, outDir, "Master Enhancer", { "Auto EQ", "EQ", "Stem tools", "Finish", "Link" });
}

//==============================================================================
static void testDoubler (const juce::File& outDir)
{
    std::cout << "\n===== MSG Doubler =====" << std::endl;
    DoublerProcessor proc;
    const auto voice = makeVoice (7.5, 0.0f, false);
    proc.setPlayConfigDetails (1, 2, SR, 512);
    proc.prepareToPlay (SR, 512);
    std::cout << "Latency reported: " << proc.getLatencySamples() << " samples" << std::endl;

    std::cout << "\nEvery preset:" << std::endl;
    for (int i = 0; i < proc.getNumPrograms(); ++i)
    {
        proc.setCurrentProgram (i);
        const auto out = run (proc, voice, 1);
        const float peak = out.getMagnitude (0, out.getNumSamples());
        check (allFinite (out) && peak < 1.0f && rmsDb (out) > -40.0,
               juce::String (proc.getProgramName (i)) + ": peak " + juce::String (peak, 3) + ", average " + juce::String (rmsDb (out), 1) + " dB");
        writeWav (out, outDir.getChildFile ("doubler " + juce::String (i + 1) + " " + proc.getProgramName (i) + ".wav"));
    }

    std::cout << "\nThe double is a real double:" << std::endl;
    {
        proc.setCurrentProgram (0);
        const auto a4 = makeVoice (4.0, 0.0f, true, 69);
        const auto out = run (proc, a4, 1);
        const double c = cents (measurePitch (out.getReadPointer (0), (int) SR, out.getNumSamples()), 440.0);
        check (std::abs (c) < 30.0, "it stays close to your pitch (" + juce::String (c, 1) + " cents)");
        float diff = 0.0f;
        for (int s = (int) SR; s < out.getNumSamples(); ++s) diff = std::max (diff, std::abs (out.getSample (0, s) - out.getSample (1, s)));
        check (diff > 0.01f, "left and right are different copies (it sounds wide)");
        proc.newTake();
        const auto take2 = run (proc, a4, 1);
        check (maxDiff (out, take2, (int) SR, out.getNumSamples()) > 0.01f, "New take makes a different double");
    }

    std::cout << "\nTiming:" << std::endl;
    {
        proc.setCurrentProgram (0);
        setParam (proc.apvts, "listen", 1.0f); // mix with voice
        setParam (proc.apvts, "level", -24.0f);
        juce::AudioBuffer<float> clicks (1, (int) SR * 3);
        clicks.clear();
        for (int k = 1; k < 6; ++k) clicks.setSample (0, k * (int) (SR / 2), 0.5f);
        const auto out = run (proc, clicks, 1);
        int bestI = 0; float bestV = 0.0f;
        for (int i = (int) (SR / 2); i < (int) (SR / 2) + 8000; ++i)
            if (std::abs (out.getSample (0, i)) > bestV) { bestV = std::abs (out.getSample (0, i)); bestI = i; }
        const int measured = bestI - (int) (SR / 2);
        check (std::abs (measured - proc.getLatencySamples()) <= 2,
               "your voice comes out " + juce::String (measured) + " samples later, reported " + juce::String (proc.getLatencySamples()));
    }

    std::cout << "\nRecord the double to a file:" << std::endl;
    {
        proc.setCurrentProgram (0);
        setParam (proc.apvts, "listen", 1.0f); // hearing voice + double, but the file should only have the double
        setParam (proc.apvts, "level", -24.0f);
        setParam (proc.apvts, "tight", 100.0f);
        // A click 3 seconds into the song. We press play at 2 seconds.
        juce::AudioBuffer<float> in (1, (int) (SR * 2.0));
        in.clear();
        in.setSample (0, (int) SR, 0.5f);
        FakeHead head;
        proc.setPlayConfigDetails (1, 2, SR, 512);
        proc.prepareToPlay (SR, 512);
        check (proc.capture.start (SR, proc.getLatencySamples()), "recording starts");
        const auto recorded = run (proc, in, 1, 512, &head, (juce::int64) (SR * 2.0));
        // Press stop.
        head.playing = false;
        proc.setPlayHead (&head);
        juce::AudioBuffer<float> block (2, 512);
        block.clear();
        juce::MidiBuffer midi;
        proc.processBlock (block, midi);
        proc.setPlayHead (nullptr);
        const bool done = proc.capture.waitUntilDone (20000);
        const auto file = proc.capture.getResult();
        check (done && file.existsAsFile(), "the file is saved: " + file.getFullPathName());
        if (file.existsAsFile())
        {
            juce::AudioFormatManager fm;
            fm.registerBasicFormats();
            std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (file));
            check (r != nullptr && r->numChannels == 2, "it is a stereo WAV file");
            if (r != nullptr)
            {
                juce::AudioBuffer<float> b (2, (int) r->lengthInSamples);
                r->read (&b, 0, (int) r->lengthInSamples, 0, true, true);
                int bestI = 0; float bestV = 0.0f;
                for (int i = 0; i < b.getNumSamples(); ++i)
                    for (int c = 0; c < 2; ++c)
                        if (std::abs (b.getSample (c, i)) > bestV) { bestV = std::abs (b.getSample (c, i)); bestI = i; }
                const int want = (int) (SR * 3.0);
                // The double is a loose copy on purpose, so allow a little drift.
                check (std::abs (bestI - want) <= (int) (SR * 0.025), "dropped at the start of the song, the double lines up at 3 s (off by "
                           + juce::String ((bestI - want) / SR * 1000.0, 1) + " ms)");
                check (bestV < 0.1f, "only the double is recorded, not your main voice (peak " + juce::String (bestV, 3) + ")");
                const int wantLen = (int) (SR * 4.0) - proc.getLatencySamples();
                check (std::abs ((int) r->lengthInSamples - wantLen) <= 512, "file length " + juce::String (r->lengthInSamples / SR, 3) + " s");
            }
            r.reset();
            file.deleteFile();
        }
        juce::ignoreUnused (recorded);
    }

    proc.setCurrentProgram (presetIndex (proc, "Hyperpop stack"));
    run (proc, voice, 1);
    snapshotAll (proc, outDir, "MSG Doubler", {});
}

//==============================================================================
// Level in dB of one exact frequency.
static double toneDb (const juce::AudioBuffer<float>& b, double hz, int start, int end, int ch = 0)
{
    double re = 0.0, im = 0.0;
    for (int i = start; i < end; ++i)
    {
        const double w = 0.5 - 0.5 * std::cos (juce::MathConstants<double>::twoPi * (i - start) / (end - start));
        const double a = juce::MathConstants<double>::twoPi * hz * i / SR;
        re += w * b.getSample (ch, i) * std::cos (a); im += w * b.getSample (ch, i) * std::sin (a);
    }
    return 20.0 * std::log10 (4.0 * std::sqrt (re * re + im * im) / (end - start) + 1.0e-9);
}

// A made-up 808 line: a click, then a sine that fades.
static juce::AudioBuffer<float> make808 (double seconds, std::vector<double> notes, double noteLen = 0.6, std::vector<float> levels = { 0.5f })
{
    juce::AudioBuffer<float> b (2, (int) (seconds * SR));
    double phase = 0.0;
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        const double t = i / SR, in = std::fmod (t, noteLen);
        const auto idx = (size_t) (t / noteLen);
        const double hz = notes[idx % notes.size()];
        phase += hz * (1.0 + 1.5 * std::exp (-in * 60.0)) / SR;
        const double env = std::min (1.0, in * 400.0) * std::exp (-in * 3.0) * std::min (1.0, (noteLen - in) * 200.0);
        const float v = levels[idx % levels.size()] * (float) (env * std::sin (juce::MathConstants<double>::twoPi * phase));
        b.setSample (0, i, v); b.setSample (1, i, v);
    }
    return b;
}

static void testBass (const juce::File& outDir)
{
    std::cout << "\n===== Bass Enhancer =====" << std::endl;
    BassProcessor proc;
    const auto line = make808 (7.2, { 41.2, 49.0, 55.0, 65.4 });
    writeWav (line, outDir.getChildFile ("bass 00 original demo 808.wav"));
    proc.setPlayConfigDetails (2, 2, SR, 512);
    proc.prepareToPlay (SR, 512);
    std::cout << "Latency reported: " << proc.getLatencySamples() << " samples" << std::endl;
    const int S = (int) SR;
    FakeHead head;

    std::cout << "\nEvery preset:" << std::endl;
    for (int i = 0; i < proc.getNumPrograms(); ++i)
    {
        proc.setCurrentProgram (i);
        const auto out = run (proc, line, 2, 512, &head);
        const float peak = out.getMagnitude (0, out.getNumSamples());
        check (allFinite (out) && peak <= 0.8914f && rmsDb (out) > -30.0,
               proc.getProgramName (i) + ": peak " + juce::String (peak, 3) + ", average " + juce::String (rmsDb (out), 1) + " dB");
        writeWav (out, outDir.getChildFile ("bass " + juce::String (i + 1).paddedLeft ('0', 2) + " " + proc.getProgramName (i).replaceCharacter ('/', ' ') + ".wav"));
    }

    // Everything off, then one control at a time.
    auto bare = [&] { proc.setCurrentProgram (0); for (auto& k : msg::bass::kKnobs) setParam (proc.apvts, k.id, 0.0f); };
    auto with = [&] (const char* id, float value, const juce::AudioBuffer<float>& in)
    {
        bare();
        setParam (proc.apvts, id, value);
        return run (proc, in, 2, 512, &head);
    };

    std::cout << "\nTiming and formats:" << std::endl;
    {
        bare();
        juce::AudioBuffer<float> click (2, S);
        click.clear();
        click.setSample (0, S / 2, 0.5f); click.setSample (1, S / 2, 0.5f);
        const auto out = run (proc, click, 2);
        int best = 0; float bestV = 0.0f;
        for (int i = 0; i < out.getNumSamples(); ++i)
            if (std::abs (out.getSample (0, i)) > bestV) { bestV = std::abs (out.getSample (0, i)); best = i; }
        check (std::abs (best - S / 2 - proc.getLatencySamples()) <= 3, "click comes out " + juce::String (best - S / 2)
                   + " samples later, reported " + juce::String (proc.getLatencySamples()));
        const double change = toneDb (run (proc, sine (3.0, 100.0, 0.2f, 2), 2), 100.0, S, 3 * S) - toneDb (sine (3.0, 100.0, 0.2f, 2), 100.0, S, 3 * S);
        check (std::abs (change) < 0.3, "with everything at 0 the level does not change (" + juce::String (change, 2) + " dB)");
        proc.setCurrentProgram (presetIndex (proc, "Rage 808"));
        const auto monoIn = run (proc, line, 1), odd = run (proc, line, 2, 37);
        check (allFinite (monoIn) && rmsDb (monoIn) > -30.0 && allFinite (odd) && rmsDb (odd) > -30.0, "mono in, and blocks of 37 samples");
        for (double rate : { 44100.0, 96000.0, 192000.0 })
        {
            proc.setPlayConfigDetails (2, 2, rate, 512);
            proc.prepareToPlay (rate, 512);
            juce::MidiBuffer midi;
            juce::AudioBuffer<float> b (2, 512);
            bool fine = true; double ph = 0.0;
            for (int k = 0; k < (int) (rate / 512); ++k)
            {
                for (int i = 0; i < 512; ++i) { ph += 55.0 / rate; const float v = 0.3f * (float) std::sin (juce::MathConstants<double>::twoPi * ph); b.setSample (0, i, v); b.setSample (1, i, v); }
                proc.processBlock (b, midi);
                fine = fine && allFinite (b) && b.getMagnitude (0, 512) <= 0.8914f;
            }
            const double off = std::abs (cents (std::max (1.0f, proc.noteHz.load()), 55.0));
            check (fine && off < 5.0, juce::String (rate / 1000.0, 1) + " kHz works, and the note is right (" + juce::String (off, 1) + " cents off)");
        }
    }

    std::cout << "\nNote display:" << std::endl;
    for (double hz : { 32.7, 41.2, 55.0, 82.4, 110.0, 146.8, 220.0 })
    {
        bare();
        run (proc, sine (1.0, hz, 0.2f, 2), 2);
        const double off = cents (std::max (1.0f, proc.noteHz.load()), hz);
        check (std::abs (off) < 5.0, juce::String (hz, 1) + " Hz is read as " + juce::String (proc.noteHz.load(), 1) + " Hz");
    }
    {
        // A richer bass with loud overtones must not be read an octave wrong.
        juce::AudioBuffer<float> saw (2, S);
        for (int i = 0; i < S; ++i)
        {
            float v = 0.0f;
            for (int h = 1; h < 12; ++h) v += (float) std::sin (juce::MathConstants<double>::twoPi * 49.0 * h * i / SR) / (float) h;
            saw.setSample (0, i, v * 0.2f); saw.setSample (1, i, v * 0.2f);
        }
        run (proc, saw, 2);
        check (std::abs (cents (std::max (1.0f, proc.noteHz.load()), 49.0)) < 8.0, "a buzzy synth bass is read right too (" + juce::String (proc.noteHz.load(), 1) + " Hz, want 49)");
        juce::AudioBuffer<float> quiet (2, S);
        quiet.clear();
        run (proc, quiet, 2);
        check (proc.noteHz.load() <= 0.0f, "silence shows no note");
    }

    std::cout << "\nEach control:" << std::endl;
    for (double hz : { 45.0, 110.0 })
    {
        const auto in = sine (3.0, hz, 0.1f, 2);
        const double up = toneDb (with ("weight", 100.0f, in), hz, S, 3 * S) - toneDb (with ("weight", 0.0f, in), hz, S, 3 * S);
        check (up > 7.0 && up < 10.0, "Weight follows the note: " + juce::String (hz, 0) + " Hz goes up " + juce::String (up, 1) + " dB");
    }
    {
        const auto out = with ("suboct", 100.0f, sine (3.0, 110.0, 0.2f, 2));
        const double sub = toneDb (out, 55.0, S, 3 * S), main = toneDb (out, 110.0, S, 3 * S), junk = toneDb (out, 165.0, S, 3 * S);
        check (sub - main > -8.0 && sub - junk > 15.0, "Sub octave adds 55 Hz under 110 Hz (" + juce::String (sub - main, 1)
                   + " dB next to the note, " + juce::String (sub - junk, 0) + " dB cleaner than the leftovers)");
        const auto low = with ("suboct", 100.0f, sine (3.0, 40.0, 0.2f, 2));
        check (toneDb (low, 20.0, S, 3 * S) - toneDb (low, 40.0, S, 3 * S) < -35.0, "Sub octave stays out of the way on an 808 that is already low");
    }
    for (auto* id : { "phone", "growl" })
    {
        const auto in = sine (3.0, 50.0, 0.25f, 2);
        with (id, 0.0f, in);
        const float before = proc.phoneShareDb.load();
        const auto out = with (id, 100.0f, in);
        const float after = proc.phoneShareDb.load();
        const double low = toneDb (out, 50.0, S, 3 * S) - toneDb (in, 50.0, S, 3 * S);
        check (after > before + 10.0f && after > -22.0f && low > -2.5, juce::String (id) + ": the part a phone can play goes from " + juce::String (before, 0)
                   + " to " + juce::String (after, 0) + " dB, and the low end is kept (" + juce::String (low, 1) + " dB)");
        double dc = 0.0;
        for (int i = S; i < 3 * S; ++i) dc += out.getSample (0, i);
        check (std::abs (dc / (2 * S)) < 0.003, juce::String (id) + ": the wave stays centred");
    }
    {
        const auto in = sine (3.0, 50.0, 0.25f, 2);
        const auto off = with ("clip", 0.0f, in), out = with ("clip", 100.0f, in);
        const double louder = rmsDb (out, S) - rmsDb (off, S), crunch = toneDb (out, 150.0, S, 3 * S) - toneDb (out, 50.0, S, 3 * S);
        double dc = 0.0;
        for (int i = S; i < 3 * S; ++i) dc += out.getSample (0, i);
        check (louder > 6.0 && crunch > -14.0 && std::abs (dc / (2 * S)) < 0.003, "Clip makes it " + juce::String (louder, 1) + " dB louder and adds crunch ("
                   + juce::String (crunch, 1) + " dB)");
    }
    {
        const auto hits = make808 (6.0, { 50.0 }, 1.0);
        auto part = [&] (const juce::AudioBuffer<float>& b, double from, double to)
        {
            return rmsRange (b, 3 * S + (int) (from * SR), 3 * S + (int) (to * SR));
        };
        const auto off = with ("length", 0.0f, hits), longer = with ("length", 100.0f, hits), shorter = with ("length", -100.0f, hits);
        const double up = part (longer, 0.6, 0.9) - part (off, 0.6, 0.9), down = part (shorter, 0.6, 0.9) - part (off, 0.6, 0.9);
        check (up > 5.0 && down < -10.0, "Length: tails go " + juce::String (up, 1) + " dB up or " + juce::String (-down, 1) + " dB down");
        check (std::abs (part (longer, 0.02, 0.08) - part (off, 0.02, 0.08)) < 2.0, "Length leaves the start of the note alone");
        const auto hard = with ("punch", 100.0f, hits), soft = with ("punch", -100.0f, hits);
        const double a = part (hard, 0.0, 0.05) - part (hard, 0.3, 0.5), z = part (soft, 0.0, 0.05) - part (soft, 0.3, 0.5);
        check (a > z + 3.0, "Punch: the hit is " + juce::String (a - z, 1) + " dB stronger at full right than full left");

        const auto uneven = make808 (6.0, { 50.0 }, 1.0, { 0.6f, 0.12f });
        auto gap = [&] (const juce::AudioBuffer<float>& b) { return rmsRange (b, 2 * S, 2 * S + S / 2) - rmsRange (b, 3 * S, 3 * S + S / 2); };
        const double g0 = gap (with ("even", 0.0f, uneven)), g1 = gap (with ("even", 100.0f, uneven));
        check (g0 > 12.0 && g1 < g0 * 0.6, "Even out: loud and quiet notes are " + juce::String (g1, 1) + " dB apart instead of " + juce::String (g0, 1));
    }
    {
        const double mud = toneDb (with ("clean", 100.0f, sine (3.0, 260.0, 0.1f, 2)), 260.0, S, 3 * S) + 20.0;
        const double rumble = toneDb (with ("clean", 100.0f, sine (3.0, 12.0, 0.1f, 2)), 12.0, S, 3 * S) + 20.0;
        const double body = toneDb (with ("clean", 100.0f, sine (3.0, 60.0, 0.1f, 2)), 60.0, S, 3 * S) + 20.0;
        check (mud < -5.0 && rumble < -10.0 && body > -2.0, "Clean: mud " + juce::String (mud, 1) + ", rumble " + juce::String (rumble, 1)
                   + ", but the bass itself only " + juce::String (body, 1) + " dB");
        const auto top = sine (3.0, 3000.0, 0.1f, 2);
        const double bright = toneDb (with ("tone", 100.0f, top), 3000.0, S, 3 * S) + 20.0, dark = toneDb (with ("tone", -100.0f, top), 3000.0, S, 3 * S) + 20.0;
        check (bright > 6.0 && dark < -12.0, "Tone: " + juce::String (dark, 1) + " to +" + juce::String (bright, 1) + " dB at 3 kHz");
    }
    {
        auto sideDb = [&] (const juce::AudioBuffer<float>& b)
        {
            juce::AudioBuffer<float> d (1, b.getNumSamples());
            for (int i = 0; i < b.getNumSamples(); ++i) d.setSample (0, i, 0.5f * (b.getSample (0, i) - b.getSample (1, i)));
            return rmsDb (d, S);
        };
        const auto wideLow = sine (3.0, 50.0, 0.1f, 2, true);
        const double before = sideDb (with ("tight", 0.0f, wideLow)), after = sideDb (with ("tight", 100.0f, wideLow));
        check (after < before - 20.0, "Tight low end takes the lowest part out of the sides (" + juce::String (after - before, 0) + " dB)");
        const double wTop = sideDb (with ("width", 100.0f, sine (3.0, 1500.0, 0.1f, 2))), wLow = sideDb (with ("width", 100.0f, sine (3.0, 45.0, 0.1f, 2)));
        check (wTop > -40.0 && wLow < wTop - 25.0, "Top width spreads 1.5 kHz (" + juce::String (wTop, 0) + " dB) but not the sub (" + juce::String (wLow, 0) + " dB)");
    }

    {
        const auto in = sine (3.0, 50.0, 0.25f, 2);
        with ("weight", 0.0f, in);
        const float plain = proc.phoneShareDb.load();
        proc.setCurrentProgram (presetIndex (proc, "Phone Ready"));
        run (proc, in, 2);
        const float ready = proc.phoneShareDb.load();
        check (plain < -22.0f && ready > msg::bass::kPhoneOkDb, "Can a phone play it: a plain 808 says hardly (" + juce::String (plain, 1)
                   + " dB), Phone Ready says yes (" + juce::String (ready, 1) + " dB)");
    }

    std::cout << "\nPump:" << std::endl;
    {
        bare();
        setParam (proc.apvts, "pump", 100.0f);
        head.bpm = 150.0;
        const juce::int64 startAt = (juce::int64) (SR * 0.31);
        const auto out = run (proc, sine (5.0, 100.0, 0.2f, 2), 2, 512, &head, startAt);
        const int lat = proc.getLatencySamples();
        double dip = 0.0, open = 0.0; int nd = 0, no = 0;
        for (int i = S; i < out.getNumSamples(); ++i)
        {
            const double beat = (double) (i - lat + startAt) / SR * 150.0 / 60.0, ph = beat - std::floor (beat);
            const double v = std::abs (out.getSample (0, i));
            if (ph > 0.03 && ph < 0.1) { dip += v; ++nd; } else if (ph > 0.7 && ph < 0.98) { open += v; ++no; }
        }
        const double ratio = (dip / nd) / (open / no);
        check (ratio < 0.12, "Pump dips right on each beat (level in the dip: " + juce::String (ratio * 100.0, 0) + "%)");
        head.bpm = 120.0;
        const auto check1 = with ("phonecheck", 1.0f, sine (3.0, 50.0, 0.3f, 2));
        check (rmsDb (check1, S) < -50.0, "Phone check removes what a phone cannot play");
    }

    std::cout << "\nKick duck (sidechain):" << std::endl;
    {
        juce::AudioProcessor::BusesLayout layout;
        layout.inputBuses.add (juce::AudioChannelSet::stereo());
        layout.inputBuses.add (juce::AudioChannelSet::stereo());
        layout.outputBuses.add (juce::AudioChannelSet::stereo());
        check (proc.setBusesLayout (layout), "the host can turn on the sidechain input");
        // Kick on for the first half of each second.
        auto duckAt = [&] (double hz, float where)
        {
            bare();
            setParam (proc.apvts, "duck", 100.0f);
            setParam (proc.apvts, "duckwhere", where);
            setParam (proc.apvts, "duckspeed", 20.0f);
            proc.setRateAndBufferSizeDetails (SR, 512);
            proc.prepareToPlay (SR, 512);
            const auto in = sine (4.0, hz, 0.2f, 2);
            juce::AudioBuffer<float> out (2, in.getNumSamples()), block (4, 512);
            juce::MidiBuffer midi;
            for (int st = 0; st + 512 <= in.getNumSamples(); st += 512)
            {
                for (int i = 0; i < 512; ++i)
                {
                    const bool on = ((st + i) % S) < S / 2;
                    const float kick = on ? 0.6f * (float) std::sin (juce::MathConstants<double>::twoPi * 55.0 * (st + i) / SR) : 0.0f;
                    for (int c = 0; c < 2; ++c) { block.setSample (c, i, in.getSample (c, st + i)); block.setSample (2 + c, i, kick); }
                }
                proc.processBlock (block, midi);
                for (int c = 0; c < 2; ++c) out.copyFrom (c, st, block, c, 0, 512);
            }
            return rmsRange (out, 2 * S + S / 10, 2 * S + S * 4 / 10) - rmsRange (out, 2 * S + S * 8 / 10, 3 * S - S / 20);
        };
        const double low = duckAt (50.0, 0.0f), highLow = duckAt (2000.0, 0.0f), whole = duckAt (2000.0, 1.0f);
        check (low < -15.0 && std::abs (highLow) < 1.0, "Low end: 50 Hz drops " + juce::String (-low, 1) + " dB under the kick, 2 kHz stays (" + juce::String (highLow, 1) + " dB)");
        check (whole < -15.0, "Whole bass: 2 kHz drops " + juce::String (-whole, 1) + " dB under the kick");
        juce::AudioProcessor::BusesLayout plain;
        plain.inputBuses.add (juce::AudioChannelSet::stereo());
        plain.inputBuses.add (juce::AudioChannelSet::disabled());
        plain.outputBuses.add (juce::AudioChannelSet::stereo());
        proc.setBusesLayout (plain);
    }

    std::cout << "\nSaving, repeat bounces and speed:" << std::endl;
    {
        proc.setCurrentProgram (presetIndex (proc, "Hyperpop 808"));
        setParam (proc.apvts, "growl", 37.0f);
        setParam (proc.apvts, "eq1f", 80.0f);
        juce::MemoryBlock mb;
        proc.getStateInformation (mb);
        BassProcessor other;
        other.setStateInformation (mb.getData(), (int) mb.getSize());
        check (other.getCurrentProgram() == proc.getCurrentProgram() && std::abs (other.apvts.getRawParameterValue ("growl")->load() - 37.0f) < 0.2f,
               "settings come back after reopening a project");
        const auto a = run (proc, line, 2, 512, &head), b = run (proc, line, 2, 512, &head);
        check (maxDiff (a, b, 0, a.getNumSamples()) < 1.0e-6f, "two bounces sound exactly the same");
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        run (proc, line, 2);
        const double pct = (juce::Time::getMillisecondCounterHiRes() - t0) / 7200.0 * 100.0;
        check (pct < 15.0, "uses " + juce::String (pct, 1) + "% of one CPU core");
    }

    proc.setCurrentProgram (presetIndex (proc, "Hyperpop 808"));
    run (proc, make808 (1.0, { 50.2 }, 1.5), 2);
    snapshotAll (proc, outDir, "Bass Enhancer", { "Bass", "EQ", "Kick and pump" });
}

// MSGTests <folder> boost <voice.wav>: the same voice through the autotune, without and with Ezempic boost.
static void boostDemo (const juce::File& outDir, const juce::File& voiceFile)
{
    juce::AudioFormatManager m; m.registerBasicFormats(); std::unique_ptr<juce::AudioFormatReader> r (m.createReaderFor (voiceFile)); if (r == nullptr) { std::cout << "no voice" << std::endl; return; }
    juce::AudioBuffer<float> in (2, (int) r->lengthInSamples); r->read (&in, 0, in.getNumSamples(), 0, true, true);
    for (float b : { 0.0f, 100.0f })
    {
        VocalProcessor p; p.setCurrentProgram (0); for (auto* id : { "echo", "space" }) setParam (p.apvts, id, 0.0f); setParam (p.apvts, "key", 9.0f); setParam (p.apvts, "scale", 2.0f); setParam (p.apvts, "transpose", -5.0f); setParam (p.apvts, "ezboost", b);
        writeWav (run (p, in, 2), outDir.getChildFile (b > 0.0f ? "boost on.wav" : "boost off.wav"));
    }
}

//==============================================================================
// Sings a tune in a key. Home and the fifth are longest, like in most songs. Every note is a bit out of tune.
static juce::AudioBuffer<float> singIn (int key, bool minor, float sloppy)
{
    static const int major[] = { 0, 2, 4, 5, 7, 9, 11 }, minorNotes[] = { 0, 2, 3, 5, 7, 8, 10 };
    static const int tune[] = { 0, 2, 4, 3, 1, 0, 4, 5, 4, 2, 6, 0, 2, 1, 0, 4, 2, 0 };
    static const double length[] = { 1.2, 0.7, 1.1, 0.6, 0.6, 1.2, 0.9, 0.6, 1.0, 0.8, 0.5, 1.3, 0.8, 0.6, 1.1, 1.0, 0.8, 1.6 };
    juce::AudioBuffer<float> all (1, (int) (17.0 * SR)); all.clear();
    juce::Random dice (key * 2 + (minor ? 1 : 0)); int at = 0;
    for (int i = 0; i < 18; ++i)
    {
        const int note = 48 + key + (minor ? minorNotes : major)[tune[i]];
        const auto v = makeVoice (length[i] - 0.06, sloppy * (dice.nextFloat() * 2.0f - 1.0f), true, note);
        const int len = std::min (v.getNumSamples(), all.getNumSamples() - at); if (len <= 0) break;
        all.copyFrom (0, at, v, 0, 0, len); at += (int) (length[i] * SR);
    }
    return all;
}

// A small beat: four chords, a bass and some noise for the drums.
static juce::AudioBuffer<float> beatIn (int key, bool minor, float cents)
{
    static const int major[] = { 0, 2, 4, 5, 7, 9, 11 }, minorNotes[] = { 0, 2, 3, 5, 7, 8, 10 };
    static const int walk[2][4] = { { 0, 4, 5, 3 }, { 0, 5, 2, 6 } };
    juce::AudioBuffer<float> b (2, (int) (16.0 * SR)); b.clear(); juce::Random noise (5);
    double phase[4] {};
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        const double t = i / SR; const int step = walk[minor ? 1 : 0][(int) (t / 2.0) % 4]; float x = 0.0f;
        for (int v = 0; v < 4; ++v)
        {
            const int d = v == 3 ? step : step + v * 2, note = key + (minor ? minorNotes : major)[d % 7] + 12 * (d / 7) + (v == 3 ? 36 : 60);
            phase[v] += 440.0 * std::pow (2.0, (note + cents / 100.0 - 69.0) / 12.0) / SR; phase[v] -= std::floor (phase[v]);
            x += (float) (2.0 * phase[v] - 1.0) * (v == 3 ? 0.2f : 0.1f);
        }
        const double beat = std::fmod (t, 0.5); x += (noise.nextFloat() - 0.5f) * 0.5f * (float) std::exp (-beat * 40.0);
        b.setSample (0, i, x); b.setSample (1, i, x);
    }
    return b;
}

// Find my key, the key finder on the Autotune page.
static void testKey (const juce::File& outDir)
{
    using namespace msg;
    std::cout << "\n===== Find my key =====" << std::endl;
    auto notesOf = [] (int key, bool minor) { return minor ? (key + 3) % 12 : key; };      // relative keys share their notes
    {
        int right = 0, same = 0, close = 0;
        for (int k = 0; k < 24; ++k) { const auto g = lab::guessKey (beatIn (k % 12, k > 11, 0.0f), SR); right += g.ok && g.key == k % 12 && g.minor == (k > 11); same += g.ok && notesOf (g.key, g.minor) == notesOf (k % 12, k > 11); }
        check (same == 24, "a beat in every key: right notes in " + juce::String (same) + " of 24, exact name in " + juce::String (right));
        same = 0;
        for (int k = 0; k < 24; ++k) { const auto g = lab::guessKey (beatIn (k % 12, k > 11, 38.0f), SR); same += g.ok && notesOf (g.key, g.minor) == notesOf (k % 12, k > 11); close += std::abs (g.cents - 38.0f) < 6.0f; }
        check (same == 24 && close == 24, "a sped up beat, tuned 38 cents high: right notes in " + juce::String (same) + " of 24, tuning seen in " + juce::String (close));
    }
    auto sing = [&] (const juce::AudioBuffer<float>& in, bool tuneOn, int preset)
    {
        VocalProcessor p; p.setPlayConfigDetails (1, 2, SR, 512); p.prepareToPlay (SR, 512); p.setCurrentProgram (preset); setParam (p.apvts, "power", tuneOn ? 1.0f : 0.0f);
        p.keyEar.start(); run (p, in, 1); return std::make_pair (lab::guessKey (p.keyEar.notes()), p.keyEar.seconds());
    };
    {
        int same = 0; double least = 100.0;
        for (int k = 0; k < 24; ++k) { const auto [g, secs] = sing (singIn (k % 12, k > 11, 30.0f), k % 2 == 0, k % 5); same += g.ok && notesOf (g.key, g.minor) == notesOf (k % 12, k > 11); least = std::min (least, secs); }
        check (same == 24, "a singer in every key, up to 30 cents out of tune: right notes in " + juce::String (same) + " of 24"); check (least > 8.0, "it counts the singing: at least " + juce::String (least, 1) + " seconds");
    }
    {
        const auto in = singIn (9, true, 0.0f); VocalProcessor a, b; for (auto* p : { &a, &b }) { p->setPlayConfigDetails (1, 2, SR, 512); p->prepareToPlay (SR, 512); } b.keyEar.start();
        const auto x = run (a, in, 1), y = run (b, in, 1); float most = 0.0f; for (int i = 0; i < x.getNumSamples(); ++i) most = std::max (most, std::abs (x.getSample (0, i) - y.getSample (0, i)));
        check (most == 0.0f, "listening does not change your sound"); check (a.keyEar.seconds() == 0.0, "it only listens when you ask");
        juce::AudioBuffer<float> hush (1, (int) (3.0 * SR)); juce::Random r (3); for (int i = 0; i < hush.getNumSamples(); ++i) hush.setSample (0, i, (r.nextFloat() - 0.5f) * 0.2f);
        VocalProcessor c; c.setPlayConfigDetails (1, 2, SR, 512); c.prepareToPlay (SR, 512); c.keyEar.start(); run (c, hush, 1); check (c.keyEar.seconds() < 0.3, "noise is not singing");
    }
    {
        const auto song = outDir.getChildFile ("key beat in D# minor.wav"); writeWav (beatIn (3, true, 0.0f), song);
        VocalProcessor p; p.setPlayConfigDetails (1, 2, SR, 512); p.prepareToPlay (SR, 512); auto ed = openWindow (p); ed->setSize (1100, 740);
        auto& page = dynamic_cast<VocalEditor&> (*ed).getContent(); auto& finder = page.getKeyFinder();
        auto shot = [&] (const char* name) { auto img = ed->createComponentSnapshot (ed->getLocalBounds()); auto f = outDir.getChildFile (juce::String ("window MSG key ") + name + ".png"); f.deleteFile(); juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os); };
        page.showKeyFinder (true); check (finder.isVisible(), "it opens"); shot ("1 start");
        const auto reading = vocal::KeyFinder::readBeat (song); finder.show (song.getFileName(), reading); check (notesOf (reading.guess.key, reading.guess.minor) == notesOf (3, true), "it reads a beat file in D# minor (same notes as F# major): " + lab::keyName (reading.guess.key, reading.guess.minor)); shot ("2 beat");
        finder.choose (3, true);
        check (juce::roundToInt (p.apvts.getRawParameterValue ("key")->load()) == 3 && juce::String (vocal::kScaleNames[(size_t) p.apvts.getRawParameterValue ("scale")->load()]) == "Minor", "and sets the autotune to D# minor"); shot ("3 chosen");
        finder.choose (7, false); check (juce::roundToInt (p.apvts.getRawParameterValue ("key")->load()) == 7 && juce::String (vocal::kScaleNames[(size_t) p.apvts.getRawParameterValue ("scale")->load()]) == "Major", "or to G major");
        const auto broken = outDir.getChildFile ("key broken.wav"); broken.replaceWithText ("this is not a song"); const auto bad = vocal::KeyFinder::readBeat (broken); check (! bad.opened, "a broken file is refused"); finder.show (broken.getFileName(), bad); shot ("4 broken"); broken.deleteFile();
        finder.listen (true); run (p, singIn (9, true, 20.0f), 1); finder.refresh(); check (finder.answer().ok && notesOf (finder.answer().key, finder.answer().minor) == 0, "it hears A minor in a voice (same notes as C major): " + lab::keyName (finder.answer().key, finder.answer().minor)); shot ("5 voice");
        page.showKeyFinder (false); check (! p.keyEar.listening(), "closing it stops the listening");
    }
    {
        const auto real = heardkey::file(); const bool was = heardkey::keepPrivate; heardkey::file() = outDir.getChildFile ("heard key.txt"); heardkey::keepPrivate = false;
        heardkey::write (10, true); auto n = heardkey::read(); check (n.ok && n.key == 10 && n.minor && n.minutesAgo == 0, "Key Buddy can pass its key on");
        heardkey::file().setLastModificationTime (juce::Time::getCurrentTime() - juce::RelativeTime::hours (13)); check (! heardkey::read().ok, "an old one is ignored");
        heardkey::file().replaceWithText ("99 minor"); check (! heardkey::read().ok, "a broken one is ignored"); heardkey::file().replaceWithText (""); check (! heardkey::read().ok, "an empty one too");
        heardkey::file().deleteFile(); heardkey::file() = real; heardkey::keepPrivate = was;
    }
}

//==============================================================================
// Lets the window do its waiting work. Only used in these tests, and they only run on Linux.
namespace juce::detail { bool dispatchNextMessageOnSystemQueue (bool returnIfNoPendingMessages); }

// A pretend shop that answers like the real one, so the tests need no internet and no account.
struct PretendShop : juce::Thread
{
    PretendShop() : juce::Thread ("shop") { for (port = 38211; port < 38300 && ! ear.createListener (port, "127.0.0.1"); ++port) {} startThread(); }
    ~PretendShop() override { signalThreadShouldExit(); ear.close(); stopThread (4000); }
    void run() override
    {
        while (! threadShouldExit())
        {
            std::unique_ptr<juce::StreamingSocket> s (ear.waitForNextConnection()); if (s == nullptr) continue;
            juce::String text; char c[2048];
            auto whole = [&] { const int cut = text.indexOf ("\r\n\r\n"); return cut >= 0 && text.length() - cut - 4 >= text.fromFirstOccurrenceOf ("Content-Length:", false, true).getIntValue(); };
            while (! whole()) { if (s->waitUntilReady (true, 2000) != 1) break; const int n = s->read (c, 2047, false); if (n <= 0) break; text << juce::String::fromUTF8 (c, n); }
            const juce::ScopedLock l (lock); seen.add (text); ++asked;
            const auto first = text.upToFirstOccurrenceOf ("\r\n", false, false), sent = first + "\n" + text.fromFirstOccurrenceOf ("\r\n\r\n", false, false);
            const auto asks = juce::URL::removeEscapeChars (sent.fromFirstOccurrenceOf ("license_key=", false, false).upToFirstOccurrenceOf (" ", false, false).trim());
            juce::String body = "{\"error\":\"no such key\"}"; int code = broken ? 503 : 404;
            const bool allowed = text.containsIgnoreCase ("product-secret-key: test secret");
            if (! broken && allowed && asks == "AAAA-BBBB")
            {
                if (first.startsWith ("PUT /usage")) ++uses; if (first.startsWith ("PUT /decrease")) uses = std::max (0, uses - 1);
                code = 200; body = "{\"data\":{\"enabled\":" + juce::String (enabled ? "true" : "false") + ",\"license_key\":\"AAAA-BBBB\",\"uses\":" + juce::String (uses) + "}}";
            }
            const auto out = "HTTP/1.1 " + juce::String (code) + " X\r\nContent-Type: application/json\r\nConnection: close\r\nContent-Length: " + juce::String (body.length()) + "\r\n\r\n" + body;
            s->write (out.toRawUTF8(), (int) out.getNumBytesAsUTF8());
        }
    }
    juce::StreamingSocket ear; int port = 0; juce::CriticalSection lock; juce::StringArray seen; int asked = 0, uses = 0; bool enabled = true, broken = false;
};

// The product key.
static void testUnlock (const juce::File& outDir)
{
    using namespace msg;
    std::cout << "\n===== Product key =====" << std::endl;
    check (! unlock::needsKey(), "a normal build never asks for a key");
    juce::AudioBuffer<float> tone (2, (int) (62.0 * SR)); for (int i = 0; i < tone.getNumSamples(); ++i) for (int c = 0; c < 2; ++c) tone.setSample (c, i, 0.25f * std::sin ((float) i * 0.05f));
    // Plays a tone through a plugin as if the song starts at `from` seconds, and says how loud 58 seconds and the rest are.
    auto listen = [&] (juce::AudioProcessor& p, double from, juce::AudioBuffer<float>& out) { FakeHead head; out = run (p, tone, 2, 512, &head, (juce::int64) (from * SR)); };
    auto level = [&] (const juce::AudioBuffer<float>& b, double at) { return b.getMagnitude (0, (int) (at * SR), (int) (0.5 * SR)); };
    juce::AudioBuffer<float> plain, out;
    { VocalProcessor p; listen (p, 0.0, plain); check (level (plain, 57.8) > 0.02f, "and never goes quiet"); auto ed = openWindow (p); check (dynamic_cast<VocalEditor&> (*ed).getKeyPanel() == nullptr, "and has no key window"); }

    const auto old = unlock::shop(); PretendShop server; auto& s = unlock::shop();
    s.secret = "test secret"; s.page = "https://example.com"; s.server = "http://127.0.0.1:" + juce::String (server.port) + "/"; s.file = outDir.getChildFile ("test key.txt"); s.computer = "computer one"; s.file.deleteFile(); unlock::look();
    check (unlock::needsKey() && ! unlock::unlocked(), "a shop build starts locked");
    {
        VocalProcessor p; listen (p, 0.0, out); check (level (out, 57.8) == 0.0f, "without a key it goes quiet for a moment"); float most = 0.0f; for (int i = 0; i < (int) (56.9 * SR); ++i) most = std::max (most, std::abs (out.getSample (0, i) - plain.getSample (0, i))); check (most == 0.0f, "and the rest is exactly the same sound"); check (level (out, 59.5) > 0.02f, "and it comes back");
        float jump = 0.0f, usual = 0.0f; for (int i = 1; i < out.getNumSamples(); ++i) { jump = std::max (jump, std::abs (out.getSample (0, i) - out.getSample (0, i - 1))); usual = std::max (usual, std::abs (plain.getSample (0, i) - plain.getSample (0, i - 1))); } check (jump <= usual * 1.05f, "without a click");
        DoublerProcessor d; listen (d, 30.0, out); check (level (out, 27.8) == 0.0f && level (out, 40.0) > 0.0f, "it follows the song, not the clock");
        MasterProcessor m; listen (m, 0.0, out); check (level (out, 57.8) == 0.0f, "Master Enhancer too"); BassProcessor b; listen (b, 0.0, out); check (level (out, 57.8) == 0.0f, "Bass Enhancer too");
    }
    auto says = [] (const unlock::Answer& a, bool ok, const char* what) { check (a.ok == ok && a.words.isNotEmpty(), juce::String (what) + ": " + a.words); };
    says (unlock::enter ("  "), false, "nothing typed"); says (unlock::enter ("WRONG-KEY"), false, "a wrong key"); check (! unlock::unlocked() && server.uses == 0, "a wrong key unlocks nothing");
    server.broken = true; says (unlock::enter ("AAAA-BBBB"), false, "the shop is down"); server.broken = false;
    { const auto real = s.server; s.server = "http://127.0.0.1:1/"; says (unlock::enter ("AAAA-BBBB"), false, "no internet"); s.server = real; }
    server.enabled = false; says (unlock::enter ("AAAA-BBBB"), false, "a key that was switched off"); server.enabled = true; check (! unlock::unlocked() && ! s.file.existsAsFile() && server.uses == 0, "still locked, and no computer was counted");
    says (unlock::enter (" AAAA-BBBB\n"), true, "the right key, copied with a space"); check (unlock::unlocked() && server.uses == 1, "unlocked, and one computer is counted");
    says (unlock::enter ("AAAA-BBBB"), true, "the same key again"); check (server.uses == 1, "is not counted twice");
    { VocalProcessor p; listen (p, 0.0, out); float most = 0.0f; for (int i = 0; i < out.getNumSamples(); ++i) most = std::max (most, std::abs (out.getSample (0, i) - plain.getSample (0, i))); check (most == 0.0f, "with a key the sound is exactly the same as ours"); }
    { bool leak = false; for (const auto& t : server.seen) leak = leak || t.contains (juce::SystemStats::getLogonName() + "@") || t.contains (juce::SystemStats::getComputerName()) || t.contains ("computer one"); check (! leak, "nothing about you or your computer is sent"); }

    const auto file = s.file.loadFileAsString(); const int before = server.asked;
    check (! unlock::checkIsDue(), "it does not ask the shop again for two weeks"); unlock::checkAgain(); check (server.asked == before, "so it works with no internet");
    s.computer = "computer two"; unlock::look(); check (! unlock::unlocked() && unlock::savedKey() == "AAAA-BBBB", "a copied key file does not unlock another computer"); s.computer = "computer one"; unlock::look(); check (unlock::unlocked(), "but still unlocks its own");
    for (const auto& bad : { juce::String(), juce::String ("AAAA-BBBB"), juce::String ("AAAA-BBBB\n99999999999999\n") + file.fromLastOccurrenceOf ("\n", false, false), file.replace ("AAAA", "CCCC") }) { s.file.replaceWithText (bad); unlock::look(); check (! unlock::unlocked(), "a changed file does not unlock"); }
    // An old file: signed the right way, but last checked three weeks ago.
    auto age = [&] (int days) { const auto when = juce::String (juce::Time::currentTimeMillis() - (juce::int64) days * 86400000); const auto all = "AAAA-BBBB|" + when + "|computer one|test secret"; s.file.replaceWithText ("AAAA-BBBB\n" + when + "\n" + juce::SHA256 (all.toRawUTF8(), all.getNumBytesAsUTF8()).toHexString() + "\n"); unlock::look(); };
    age (21); check (unlock::unlocked() && unlock::checkIsDue(), "after three weeks it wants to ask again"); server.broken = true; unlock::checkAgain(); check (unlock::unlocked(), "a broken shop never locks you out"); server.broken = false;
    unlock::checkAgain(); check (unlock::unlocked() && ! unlock::checkIsDue(), "a good key stays good"); age (21); server.enabled = false; unlock::checkAgain(); check (! unlock::unlocked(), "a switched off key stops"); server.enabled = true;

    // The window
    auto wait = [] (KeyPanel& k) { for (int i = 0; i < 100 && k.isBusy(); ++i) { juce::Thread::sleep (50); while (juce::detail::dispatchNextMessageOnSystemQueue (true)) {} } };
    VocalProcessor p; p.setPlayConfigDetails (2, 2, SR, 512); p.prepareToPlay (SR, 512); server.uses = 0;
    {
        auto ed = openWindow (p); ed->setSize (1100, 740); auto* k = dynamic_cast<VocalEditor&> (*ed).getKeyPanel(); check (k != nullptr && k->isFull(), "a locked plugin shows the key window");
        auto shot = [&] (const char* name) { auto img = ed->createComponentSnapshot (ed->getLocalBounds()); auto f = outDir.getChildFile (juce::String ("window MSG unlock ") + name + ".png"); f.deleteFile(); juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os); };
        shot ("1 locked"); k->shut(); check (! k->hitTest (700, 400) && k->hitTest (60, 95), "you can close it and use the plugin"); shot ("2 closed"); k->show();
        k->type ("WRONG"); k->pressUnlock(); wait (*k); check (k->getWords().contains ("do not know"), "it says when a key is wrong"); shot ("3 wrong"); k->type ("AAAA-BBBB"); k->pressUnlock(); wait (*k); check (unlock::unlocked(), "it unlocks from the window"); shot ("4 unlocked");
        k->pressFreeUp(); check (unlock::unlocked(), "Free up asks if you are sure"); k->pressFreeUp(); wait (*k); check (! unlock::unlocked() && server.uses == 0, "and gives the place back"); shot ("5 freed");
    }
    { auto ed = openWindow (p); check (! dynamic_cast<VocalEditor&> (*ed).getKeyPanel()->isFull(), "the next window does not ask again"); }
    server.uses = 3; says (unlock::enter ("AAAA-BBBB"), false, "a fourth computer"); check (! unlock::unlocked(), "stays locked");
    s.file.deleteFile(); s = old; unlock::look();
}

// MSGTests <folder> hearkey <voice.wav>...: what the key finder makes of real singing, 20 seconds at a time.
static void hearKey (const juce::File& f)
{
    juce::AudioFormatManager m; m.registerBasicFormats(); std::unique_ptr<juce::AudioFormatReader> r (m.createReaderFor (f)); if (r == nullptr) { std::cout << "no voice" << std::endl; return; }
    std::cout << f.getParentDirectory().getFileName() << ":";
    const double rate = r->sampleRate; const int len = (int) (20.0 * rate);
    for (juce::int64 at = 0; at + len <= r->lengthInSamples; at += len / 2)
    {
        juce::AudioBuffer<float> in (1, len); r->read (&in, 0, len, at, true, false);
        VocalProcessor p; p.setPlayConfigDetails (1, 2, rate, 512); p.prepareToPlay (rate, 512); p.keyEar.start();
        juce::MidiBuffer none; juce::AudioBuffer<float> block (2, 512);
        for (int i = 0; i + 512 <= len; i += 512) { block.clear(); block.copyFrom (0, 0, in, 0, i, 512); p.processBlock (block, none); }
        const auto g = msg::lab::guessKey (p.keyEar.notes());
        if (p.keyEar.seconds() >= 6.0) std::cout << " " << msg::lab::keyName (g.key, g.minor).replace (" ", "_") << "/" << juce::String (g.lead, 2) << "/" << (int) p.keyEar.seconds();
    }
    std::cout << std::endl;
}

// Nothing may click, and nothing may break for good.
template <typename P> static void gentleOne (const juce::String& name, std::initializer_list<const char*> knobs)
{
    constexpr double rate = 48000.0; const int n = (int) (3.0 * rate), when = 72000;
    juce::AudioBuffer<float> in (2, n); for (int i = 0; i < n; ++i) { const float x = 0.2f * (float) (std::sin (0.0288 * i) + 0.5 * std::sin (0.0576 * i + 1.0)); in.setSample (0, i, x); in.setSample (1, i, x); }
    auto run = [&] (P& p, const juce::AudioBuffer<float>& x, std::function<void()> change)
    {
        p.setPlayConfigDetails (2, 2, rate, 512); p.prepareToPlay (rate, 512); juce::AudioBuffer<float> out (x), b; juce::MidiBuffer m;
        for (int s = 0; s < n; s += 480) { if (s == when && change) change(); const int len = std::min (480, n - s); float* at[2] = { out.getWritePointer (0, s), out.getWritePointer (1, s) }; b.setDataToReferTo (at, 2, len); p.processBlock (b, m); }
        return out;
    };
    // The smooth input has nothing above 8 kHz, so anything there is a click. How far does it stick out above the sound before and after?
    auto click = [&] (const juce::AudioBuffer<float>& o)
    {
        juce::dsp::IIR::Filter<float> f (juce::dsp::IIR::Coefficients<float>::makeHighPass (rate, 8000.0f)), g (f.coefficients); float before = 0.0f, after = 0.0f;
        for (int i = 0; i < n; ++i) { const float y = std::abs (g.processSample (f.processSample (o.getSample (0, i)))); if ((i > when - 24000 && i < when) || (i > when + 24000 && i < n - 100)) before = std::max (before, y); if (i >= when && i < when + 12000) after = std::max (after, y); }
        return juce::Decibels::gainToDecibels (std::max (0.0f, after - 1.5f * before), -120.0f);
    };
    {
        P p; p.setCurrentProgram (0); juce::String worst; float most = -200.0f;
        for (auto* id : knobs) for (float to : { 0.0f, 1.0f })
        {
            p.setCurrentProgram (0); auto* q = p.apvts.getParameter (id); check (q != nullptr, name + " has " + id); if (q == nullptr) return;
            q->setValueNotifyingHost (1.0f - to); const float c = click (run (p, in, [&] { q->setValueNotifyingHost (to); })); if (c > most) { most = c; worst = q->getName (40); } q->setValueNotifyingHost (q->getDefaultValue());
        }
        check (most < -40.0f, name + ": moving a control in one jump does not click (loudest " + juce::String (most, 0) + " dB, " + worst + ")");
        most = -200.0f; for (int k = 1; k < std::min (8, p.getNumPrograms()); ++k) { p.setCurrentProgram (0); const float c = click (run (p, in, [&] { p.setCurrentProgram (k); })); if (c > most) { most = c; worst = p.getProgramName (k); } }
        check (most < -40.0f, name + ": changing the preset does not click (loudest " + juce::String (most, 0) + " dB, " + worst + ")");
    }
    P p; const auto good = run (p, in, {}); auto hurt = in; hurt.setSample (0, 2000, std::numeric_limits<float>::quiet_NaN()); hurt.setSample (1, 2001, std::numeric_limits<float>::infinity());
    P q; const auto o = run (q, hurt, {}); bool ok = true; for (int c = 0; c < 2; ++c) for (int i = 0; i < n; ++i) ok = ok && std::isfinite (o.getSample (c, i));
    check (ok && std::abs (juce::Decibels::gainToDecibels (o.getRMSLevel (0, when, 48000)) - juce::Decibels::gainToDecibels (good.getRMSLevel (0, when, 48000))) < 3.0f, name + ": survives broken numbers from another plugin");
}
static void testGentle (const juce::File&)
{
    std::cout << "\n===== No clicks and no breaking =====" << std::endl;
    gentleOne<VocalProcessor> ("MSG", { "power", "cronk", "formant", "ezboost", "eq1g", "eq2g", "eq3g", "eq4g", "eqlcf", "eqhcf" }); gentleOne<DoublerProcessor> ("MSG Doubler", { "voices", "tight", "width", "tone", "pan" });
    gentleOne<BassProcessor> ("Bass Enhancer", { "tone", "clean", "width", "eq3g", "eq4g", "eqhcf" }); gentleOne<MasterProcessor> ("Master Enhancer", { "eq1g", "eq3g", "eq4g", "eqhcf", "air" });
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    const juce::File outDir = argc > 1 ? juce::File (juce::String (argv[1])) : juce::File::getCurrentWorkingDirectory().getChildFile ("renders");
    outDir.createDirectory();
    msg::heardkey::keepPrivate = true;
    msg::unlock::shop().secret = {};     // a shop build has a lock, and only the unlock test wants one

    // Runs everything, or just one part: vocal, doubler, master, bass, key or unlock.
    const juce::String only = argc > 2 ? juce::String (argv[2]) : juce::String();
    const std::pair<const char*, void (*) (const juce::File&)> parts[] = { { "vocal", testVocal }, { "doubler", testDoubler },
                                                                           { "master", testMaster }, { "bass", testBass }, { "gentle", testGentle }, { "key", testKey }, { "unlock", testUnlock } };
    if (only == "boost" && argc > 3) { boostDemo (outDir, juce::File (juce::String (argv[3]))); return 0; }
    if (only == "review" && argc > 4)      // see Review.h
    {
        const auto v = review::open (argv[3], 30.0, 8.0), m = review::open (argv[4], 30.0, 8.0); const juce::String who (argc > 5 ? argv[5] : "");
        if (who.isEmpty() || who == "vocal") { VocalProcessor p; review::look (p, "MSG", false, true, v, m); }
        if (who.isEmpty() || who == "doubler") { DoublerProcessor p; review::look (p, "MSGDoubler", false, true, v, m); }
        if (who.isEmpty() || who == "master") { MasterProcessor p; review::look (p, "MasterEnhancer", false, false, v, m); }
        if (who.isEmpty() || who == "bass") { BassProcessor p; review::look (p, "BassEnhancer", false, false, v, m); }
        return 0;
    }
    if (only == "tune" && argc > 5)      // tune <in.wav> <out.wav> <preset> [control=value ...]: MSG on one recording, lined up with the original. plugin=doubler, master or bass for the other three. bpm=125 sets the speed.
    {
        juce::AudioFormatManager fm; fm.registerBasicFormats(); std::unique_ptr<juce::AudioFormatReader> rd (fm.createReaderFor (juce::File::getCurrentWorkingDirectory().getChildFile (argv[3]))); if (rd == nullptr) return 1;
        juce::String who ("vocal"); double bpm = 120.0; for (int k = 6; k < argc; ++k) { const juce::String a (argv[k]); if (a.startsWith ("plugin=")) who = a.substring (7); if (a.startsWith ("bpm=")) bpm = a.substring (4).getDoubleValue(); }
        auto go = [&] (auto& p)
        {
            p.setCurrentProgram (juce::String (argv[5]).getIntValue());
            for (int k = 6; k < argc; ++k) { const juce::String a (argv[k]); const auto id = a.upToFirstOccurrenceOf ("=", false, false); if (id == "plugin" || id == "bpm") continue; if (p.apvts.getParameter (id) == nullptr) { std::cout << "no control called " << id << std::endl; return 1; } setParam (p.apvts, id.toRawUTF8(), a.fromFirstOccurrenceOf ("=", false, false).getFloatValue()); }
            FakeHead head; head.bpm = bpm; p.setPlayHead (&head);
            const int n = (int) rd->lengthInSamples; p.setPlayConfigDetails (2, 2, rd->sampleRate, 480); p.prepareToPlay (rd->sampleRate, 480); const int late = p.getLatencySamples();
            juce::AudioBuffer<float> all (2, n + late + 480), b; all.clear(); rd->read (&all, 0, n, 0, true, true); juce::MidiBuffer m;
            for (int i = 0; i + 480 <= all.getNumSamples(); i += 480) { head.time = (juce::int64) (i / rd->sampleRate * SR); float* at[2] = { all.getWritePointer (0, i), all.getWritePointer (1, i) }; b.setDataToReferTo (at, 2, 480); p.processBlock (b, m); }
            p.setPlayHead (nullptr);
            juce::AudioBuffer<float> o (2, n); for (int c = 0; c < 2; ++c) o.copyFrom (c, 0, all, c, late, n);
            const auto file = juce::File::getCurrentWorkingDirectory().getChildFile (argv[4]); file.deleteFile(); juce::WavAudioFormat wav; std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (file), rd->sampleRate, 2, 24, {}, 0)); return w != nullptr && w->writeFromAudioSampleBuffer (o, 0, n) ? 0 : 1;
        };
        if (who == "doubler") { DoublerProcessor p; return go (p); } if (who == "master") { MasterProcessor p; return go (p); } if (who == "bass") { BassProcessor p; return go (p); }
        VocalProcessor p; return go (p);
    }
    if (only == "hearkey") { for (int i = 3; i < argc; ++i) hearKey (juce::File (juce::String (argv[i]))); return 0; }
    int ran = 0;
    for (auto& [name, test] : parts)
        if (only.isEmpty() || only == name) { test (outDir); ++ran; }
    check (ran > 0, "there is a test called that");

    std::cout << "\n" << (failures == 0 ? "All checks passed." : juce::String (failures) + " check(s) failed.") << std::endl;
    return failures == 0 ? 0 : 1;
}
