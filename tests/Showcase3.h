// FxTests <folder> showcase3: Note Surgeon on a made-up singer who is out of tune, with a beat.
static void showcase3()
{
    const double bpm = 160.0, beat = 60.0 / bpm * SR; const double beats = 32; const int len = (int) (beats * beat);
    struct N { int note; double at, len; }; const N tune[] = { { 57, 0, 1 }, { 60, 1, 0.5 }, { 62, 1.5, 0.5 }, { 64, 2, 1.5 }, { 62, 4, 0.5 }, { 60, 4.5, 0.5 }, { 57, 5, 1 }, { 53, 6.5, 1 }, { 55, 8, 1 }, { 60, 9, 0.5 }, { 62, 9.5, 0.5 }, { 64, 10, 1 }, { 67, 11, 0.75 }, { 62, 12, 1 }, { 59, 13, 0.5 }, { 60, 13.5, 0.5 }, { 62, 14, 1.25 } };
    auto notesOf = [&] (std::initializer_list<int> up, double step, double hold, int from) { juce::MidiBuffer m; const int roots[] = { 57, 53, 60, 55 }; for (double b = 0; b < beats; b += step) for (int q : up) { const int r = roots[(int) (b / 4) % 4]; m.addEvent (juce::MidiMessage::noteOn (1, r + from + (q == 3 && r != 57 ? 4 : q), 0.8f), (int) (b * beat)); m.addEvent (juce::MidiMessage::noteOff (1, r + from + (q == 3 && r != 57 ? 4 : q)), (int) ((b + hold) * beat)); } return m; };
    juce::MidiBuffer song3; for (double b = 0; b < beats; b += 16) for (auto& n : tune) { song3.addEvent (juce::MidiMessage::noteOn (1, n.note, 0.9f), (int) ((b + n.at) * beat)); song3.addEvent (juce::MidiMessage::noteOff (1, n.note), (int) ((b + n.at + n.len) * beat) - 8); }
    auto level = [] (Buf b, double want) { const double now = std::max (rms (b), rms (b, 0, 1.0e9, 1)); b.applyGain ((float) std::pow (10.0, (want - now) / 20.0)); return b; };
    auto add = [] (Buf a, const Buf& b) { for (int c = 0; c < 2; ++c) a.addFrom (c, 0, b, c, 0, std::min (a.getNumSamples(), b.getNumSamples())); return a; };
    const auto singer = level (playPlugin ({ "FakeSinger", 0, { { "stack", 0 }, { "echo", 0 }, { "room", 0 } } }, beats, bpm, nullptr, 0.0, song3), -20);
    const auto band = add (add (level (playPlugin ({ "BreakMachine", 2, {} }, beats, bpm), -21), level (playPlugin ({ "Idol808", 1, {} }, beats, bpm, nullptr, 0.0, notesOf ({ 0 }, 2, 1.6, -24)), -22)), level (playPlugin ({ "RaveBox", 0, { { "chord", 0 } } }, beats, bpm, nullptr, 0.0, notesOf ({ 0, 3, 7 }, 1.5, 0.6, 0)), -27));
    for (auto& e : allPlugins()) if (juce::String (e.key) == "NoteSurgeon")
    {
        auto rig = [&] (const Buf& voice3, int preset, std::initializer_list<std::pair<const char*, float>> set, const std::function<void (NoteSurgeon&, FxProcessor&)>& edit) { Rig r (e, false); r.head.bpm = bpm; r.proc.setCurrentProgram (preset); for (auto& [id, v] : set) r.set (id, v); auto& s = dynamic_cast<NoteSurgeon&> (*r.proc.engine); s.songBpm = bpm; s.learnBuffer (voice3, SR); if (edit) edit (s, r.proc); auto out = r.run (voice3);
            std::unique_ptr<juce::AudioProcessorEditor> ed (r.proc.createEditorAndMakeActive()); ed->setSize (1400, 740); auto f = outDir.getChildFile ("three window.png"); f.deleteFile(); juce::FileOutputStream st (f); juce::PNGImageFormat().writeImageToStream (ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f), st);      // the last one stays
            return out; };
        auto save = [&] (const Buf& v, const juce::String& name) { Buf out = add (v, band); const int fade = (int) (0.05 * SR); out.setSize (2, len, true); out.applyGainRamp (len - fade, fade, 1.0f, 0.0f); out.applyGain (0.9f / std::max (0.9f, out.getMagnitude (0, len))); writeWav (out, "three " + name); };
        juce::Random g (5);
        const auto off = rig (singer, 1, {}, [&] (NoteSurgeon& s, FxProcessor&) { s.edit ([&] (std::vector<notes::Note>& x) { for (auto& n : x) { n.pitch = n.found + (g.nextFloat() * 1.0f - 0.5f); n.drift = 2.0f; } }); });
        save (off, "before"); writeWav (off, "three alone before");
        const auto in = rig (off, 0, {}, {}); save (in, "in tune"); writeWav (in, "three alone in tune");
        save (rig (off, 2, {}, {}), "robot"); save (rig (off, 6, {}, {}), "choir"); save (rig (off, 5, {}, {}), "chipmunk");
        save (rig (off, 0, { { "robot", 60 } }, [&] (NoteSurgeon& s, FxProcessor& p) { juce::Random h (11); s.newTune (NoteSurgeon::Picked (s.sheet()->notes.size(), true), NoteSurgeon::liveOf (valuesOf (p).data()), h); }), "new tune");
        save (rig (off, 0, { { "robot", 90 }, { "glide", 10 } }, [&] (NoteSurgeon& s, FxProcessor& p)
        {
            const auto v = NoteSurgeon::liveOf (valuesOf (p).data());
            s.edit ([&] (std::vector<notes::Note>& x) { for (size_t k = 0; k < x.size(); ++k) { auto& n = x[k]; n.pitch = notes::heardPitch (n, v); const double long1 = n.o1 - n.o0; if (k % 5 == 3) n.pitch += 12.0f; if (long1 > 0.33) { if (k % 3 == 0) n.stutter = 4; else if (k % 3 == 1) n.bendOut = -12.0f; else n.bendIn = -7.0f; } if (k % 7 == 6) n.size = 6.0f; } });
        }), "surgery");
    }
}
