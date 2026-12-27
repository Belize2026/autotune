// FxTests <folder> showcase: a short song made only with these plugins, and a clip of each one.
struct Shot { const char* key; int preset; std::vector<std::pair<const char*, float>> settings; };

// How much later a plugin plays than it hears. Breathe In looks a whole second ahead, so this can be long.
static int lateness (Rig& r, double rate) { r.proc.setPlayConfigDetails (r.proc.info.instrument ? 0 : 2, 2, rate, 480); r.proc.prepareToPlay (rate, 480); return r.proc.getLatencySamples() + 512; }

static Buf playPlugin (const Shot& s, double beats, double bpm, const Buf* input = nullptr, double startPpq = 0.0, juce::MidiBuffer notes = {})
{
    for (auto& e : allPlugins()) if (juce::String (e.key) == s.key)
    {
        Rig r (e);
        r.proc.setCurrentProgram (s.preset); std::cout << s.key << " uses " << r.proc.getProgramName (s.preset) << std::endl;
        for (auto& [id, v] : s.settings) r.set (id, v);
        r.head.bpm = bpm;
        const int n = (int) (beats * 60.0 / bpm * SR), lat = lateness (r, SR);
        Buf in (2, n + lat); in.clear();
        if (input != nullptr) for (int c = 0; c < 2; ++c) in.copyFrom (c, 0, *input, c, 0, std::min (n, input->getNumSamples()));
        const auto all = r.run (in, 480, SR, notes, startPpq);
        Buf out (2, n); for (int c = 0; c < 2; ++c) out.copyFrom (c, 0, all, c, r.proc.getLatencySamples(), n);
        return out;
    }
    return {};
}

static void showcase()
{
    const double bpm = 150.0, beat = 60.0 / bpm * SR;
    auto mix = [&] (Buf& to, const Buf& from, double atBeat, float gain) { const int at = (int) (atBeat * beat), n = std::min (from.getNumSamples(), to.getNumSamples() - at); for (int c = 0; c < 2; ++c) if (n > 0) to.addFrom (c, at, from, c, 0, n, gain); };
    auto level = [] (Buf b, double want) { const double now = std::max (rms (b), rms (b, 0, 1.0e9, 1)); b.applyGain ((float) std::pow (10.0, (want - now) / 20.0)); return b; };
    auto hook = [&] (int part, std::vector<std::pair<const char*, float>> more, double beats) { std::vector<std::pair<const char*, float>> s { { "parts", (float) part }, { "key", 5 }, { "leadvol", 80 }, { "chordvol", 80 }, { "bassvol", 80 } }; s.insert (s.end(), more.begin(), more.end()); return playPlugin ({ "HookMachine", 0, s }, beats, bpm); };

    const auto chords = hook (2, {}, 32), lead = hook (1, {}, 32), bass = hook (3, { { "basssound", 1 } }, 32), bells = hook (1, { { "leadsound", 1 } }, 32);
    const auto drums = playPlugin ({ "DrumLab", 0, { { "bassnote", 5 }, { "vol5", 40 } } }, 32, bpm);
    Buf loop (2, (int) (32 * beat)); loop.clear();
    mix (loop, level (drums, -14), 0, 1); mix (loop, level (chords, -19), 0, 1); mix (loop, level (lead, -19), 0, 1); mix (loop, level (bass, -18), 0, 1);

    Buf song (2, (int) (82 * beat)); song.clear();
    // Start: the hook through an old computer.
    Buf quiet (2, (int) (16 * beat)); quiet.clear(); mix (quiet, level (chords, -20), 0, 1); mix (quiet, level (bells, -19), 0, 1);
    mix (song, level (playPlugin ({ "OldInternet", 0, {} }, 16, bpm, &quiet), -19), 0, 1);
    // Build up.
    mix (song, level (playPlugin ({ "RaveGate", 0, {} }, 16, bpm, &chords), -20), 16, 1); mix (song, level (lead, -21), 16, 0.0f);
    { Buf l (2, (int) (16 * beat)); l.clear(); mix (l, level (lead, -20), 0, 1); mix (song, playPlugin ({ "EchoIdol", 0, {} }, 16, bpm, &l), 16, 1); }
    juce::MidiBuffer key; key.addEvent (juce::MidiMessage::noteOn (1, 60, 1.0f), 0);
    mix (song, level (playPlugin ({ "DropMaker", 0, { { "bars", 3 }, { "pitch", 5 } } }, 8, bpm, nullptr, 0, key), -20), 24, 1);
    mix (song, level (playPlugin ({ "DropMaker", 3, { { "bars", 3 } } }, 8, bpm, nullptr, 0, key), -21), 24, 1);
    // Drop: everything.
    mix (song, level (playPlugin ({ "DropMaker", 1, {} }, 12, bpm, nullptr, 0, key), -20), 32, 1);
    mix (song, level (playPlugin ({ "DrumEnhancer", 1, {} }, 32, bpm, &drums), -13), 32, 1);
    { const auto wide = playPlugin ({ "BigStack", 1, {} }, 32, bpm, &chords); mix (song, level (playPlugin ({ "PumpIt", 1, {} }, 32, bpm, &wide), -17), 32, 1); }
    mix (song, level (playPlugin ({ "Glitter", 0, {} }, 32, bpm, &lead), -17), 32, 1);
    mix (song, level (playPlugin ({ "PumpIt", 3, {} }, 32, bpm, &bass), -16), 32, 1);
    // Goodbye: the bells in a huge space.
    { Buf b (2, (int) (18 * beat)); b.clear(); Buf four (2, (int) (4 * beat)); for (int c = 0; c < 2; ++c) four.copyFrom (c, 0, bells, c, 0, four.getNumSamples()); mix (b, four, 0, 1); mix (song, level (playPlugin ({ "DreamVerb", 5, {} }, 18, bpm, &b), -21), 64, 1); mix (song, level (playPlugin ({ "DropMaker", 1, {} }, 12, bpm, nullptr, 0, key), -22), 64, 1); }
    auto done = playPlugin ({ "Maxxer", 1, { { "amount", 45 }, { "loud", 5 } } }, 82, bpm, &song);
    for (int c = 0; c < 2; ++c) done.applyGainRamp (c, (int) (74 * beat), (int) (8 * beat), 1.0f, 0.0f);
    writeWav (done, "show song"); std::cout << "song " << rms (done, 13, 25) << " dB, peak " << done.getMagnitude (0, done.getNumSamples()) << std::endl;

    // Before and after. Both are set to the same loudness, so louder does not win by itself.
    Buf kick (2, (int) (16 * beat)); kick.clear(); const auto k = playPlugin ({ "DrumLab", 3, { { "vol1", 0 }, { "vol2", 0 }, { "vol3", 0 }, { "vol4", 0 }, { "vol5", 0 }, { "vol6", 0 }, { "vol7", 0 } } }, 16, bpm); mix (kick, k, 0, 1);
    const std::pair<const char*, const Buf*> sources[] = { { "drums", &drums }, { "lead", &lead }, { "chords", &chords }, { "bass", &bass }, { "song", &loop }, { "kick", &kick } };
    auto firstBars = [&] (const Buf& b) { Buf o (2, (int) (16 * beat)); for (int c = 0; c < 2; ++c) { o.copyFrom (c, 0, b, c, 0, o.getNumSamples()); o.applyGainRamp (c, 0, 200, 0.0f, 1.0f); o.applyGainRamp (c, o.getNumSamples() - 400, 400, 1.0f, 0.0f); } return level (o, -17); };
    auto save = [&] (Buf b, const juce::String& name) { const float m = b.getMagnitude (0, b.getNumSamples()); if (m > 0.97f) b.applyGain (0.97f / m); writeWav (b, name); };
    for (auto& [name, b] : sources) save (firstBars (*b), juce::String ("show dry ") + name);
    struct Pair { const char* key; int preset; const char* source; };
    for (auto& p : std::initializer_list<Pair> { { "PixelCrush", 1, "lead" }, { "Glitter", 0, "lead" }, { "RaveGate", 0, "chords" }, { "TimeWarp", 0, "song" }, { "PumpIt", 1, "chords" }, { "Wobble", 0, "bass" }, { "NightcoreMachine", 0, "song" }, { "OldInternet", 0, "song" }, { "BigStack", 1, "lead" },
              { "HardKick", 1, "kick" }, { "DreamVerb", 0, "lead" }, { "EchoIdol", 1, "lead" }, { "ChordGhost", 0, "drums" }, { "WideEyes", 1, "lead" }, { "DrumEnhancer", 1, "drums" }, { "Maxxer", 1, "song" }, { "Dizzy", 1, "chords" } })
        for (auto& [name, b] : sources) if (juce::String (name) == p.source) save (firstBars (playPlugin ({ p.key, p.preset, juce::String (p.key) == "ChordGhost" ? std::vector<std::pair<const char*, float>> { { "key", 5 }, { "chord", 1 } } : std::vector<std::pair<const char*, float>> {} }, 32, bpm, b)), juce::String ("show ") + p.key);
    // The instruments.
    juce::MidiBuffer tune; { const int notes[] = { 60, 63, 67, 70, 72, 70, 67, 63 }; for (int i = 0; i < 16; ++i) { const int at = (int) (i * beat); for (int q : { 0, 7 }) { tune.addEvent (juce::MidiMessage::noteOn (1, notes[i % 8] + (i >= 8 ? 5 : 0) + q, 0.8f), at); tune.addEvent (juce::MidiMessage::noteOff (1, notes[i % 8] + (i >= 8 ? 5 : 0) + q), at + (int) (beat * 0.8)); } } }
    save (firstBars (playPlugin ({ "IdolSynth", 0, {} }, 32, bpm, nullptr, 0, tune)), "show IdolSynth");
    save (firstBars (drums), "show DrumLab"); save (firstBars (loop), "show HookMachine");
    { Buf d (2, (int) (32 * beat)); d.clear(); int q = 0; for (int pr : { 0, 2, 6, 1 }) mix (d, playPlugin ({ "DropMaker", pr, { { "bars", 2 } } }, 4, bpm, nullptr, 0, key), 4.0 * q++, 1); save (firstBars (d), "show DropMaker"); }
    { juce::MidiBuffer chops; const int order[] = { 0, 0, 2, 3, 8, 8, 10, 5, 0, 1, 2, 2, 12, 13, 14, 15 }; for (int i = 0; i < 32; ++i) { const int at = (int) (i * beat * 0.5); chops.addEvent (juce::MidiMessage::noteOn (1, 36 + order[i % 16], 0.9f), at); chops.addEvent (juce::MidiMessage::noteOff (1, 36 + order[i % 16]), at + (int) (beat * 0.47)); } save (firstBars (playPlugin ({ "SampleLab", 0, {} }, 32, bpm, nullptr, 0, chops)), "show SampleLab"); }
}
