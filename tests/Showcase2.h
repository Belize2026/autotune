// FxTests <folder> showcase2: a song and a clip of each plugin from the second set.
struct Tune
{
    juce::MidiBuffer m; double beat;
    explicit Tune (double beatSamples) : beat (beatSamples) {}
    Tune& add (int note, double at, double len, float vel = 0.85f) { m.addEvent (juce::MidiMessage::noteOn (1, note, vel), (int) (at * beat)); m.addEvent (juce::MidiMessage::noteOff (1, note), (int) ((at + len) * beat) - 8); return *this; }
};

static void showcase2()
{
    const double bpm = 160.0, beat = 60.0 / bpm * SR; using Set = std::vector<std::pair<const char*, float>>;
    auto mix = [&] (Buf& to, const Buf& from, double atBeat, float gain = 1.0f) { const int at = (int) (atBeat * beat), n = std::min (from.getNumSamples(), to.getNumSamples() - at); for (int c = 0; c < 2; ++c) if (n > 0) to.addFrom (c, at, from, c, 0, n, gain); };
    auto level = [] (Buf b, double want) { const double now = std::max (rms (b), rms (b, 0, 1.0e9, 1)); b.applyGain ((float) std::pow (10.0, (want - now) / 20.0)); return b; };
    auto blank = [&] (double beats) { Buf b (2, (int) (beats * beat)); b.clear(); return b; };
    auto cut = [&] (const Buf& b, double from, double beats) { Buf o = blank (beats); const int a = (int) (from * beat), n = std::min (o.getNumSamples(), b.getNumSamples() - a); for (int c = 0; c < 2; ++c) o.copyFrom (c, 0, b, c, a, n); return o; };
    auto inst = [&] (const char* key, int preset, Set s, double beats, const Tune& t, double start = 0.0) { return playPlugin ({ key, preset, s }, beats, bpm, nullptr, start, t.m); };
    auto fx = [&] (const char* key, int preset, const Buf& in, Set s = {}, double start = 0.0) { return playPlugin ({ key, preset, s }, in.getNumSamples() / beat, bpm, &in, start); };
    // Am F C G. Every chord lasts a bar.
    const int roots[] = { 57, 53, 60, 55 }; auto third = [] (int root) { return root == 57 ? 3 : 4; };
    auto chords = [&] (double beats, double step, double len, int up = 0) { Tune t (beat); for (double b = 0; b < beats; b += step) { const int r = roots[(int) (b / 4) % 4] + up; for (int q : { 0, third (r - up), 7, 12 }) t.add (r + q, b, len, 0.75f); } return t; };
    auto single = [&] (double beats, std::initializer_list<double> hits, double len, int up) { Tune t (beat); for (double b = 0; b < beats; b += 4) for (double h : hits) t.add (roots[(int) (b / 4) % 4] + up, b + h, len, 0.95f); return t; };
    struct N { int note; double at, len; };
    const std::vector<N> song { { 69, 0, 1 }, { 72, 1, 0.5 }, { 74, 1.5, 0.5 }, { 76, 2, 1.5 }, { 74, 4, 0.5 }, { 72, 4.5, 0.5 }, { 69, 5, 1 }, { 65, 6.5, 1 }, { 67, 8, 1 }, { 72, 9, 0.5 }, { 74, 9.5, 0.5 }, { 76, 10, 1 }, { 79, 11, 0.75 }, { 74, 12, 1 }, { 71, 13, 0.5 }, { 72, 13.5, 0.5 }, { 74, 14, 1.25 } };
    auto melody = [&] (double beats, int up, double gate = 1.0) { Tune t (beat); for (double b = 0; b < beats; b += 16) for (auto& n : song) if (b + n.at < beats) t.add (n.note + up, b + n.at, n.len * gate, 0.9f); return t; };

    const Set plain { { "stack", 0 }, { "echo", 0 }, { "room", 0 } };
    const auto vocal = inst ("FakeSinger", 0, plain, 32, melody (32, -12)), high = inst ("FakeSinger", 1, { { "octave", 2 } }, 32, melody (32, 0, 0.8));
    const auto drums = inst ("BreakMachine", 2, {}, 32, Tune (beat)), straight = inst ("BreakMachine", 5, {}, 16, Tune (beat));
    const auto low = inst ("Idol808", 1, {}, 32, single (32, { 0, 1.5, 2.5 }, 1.0, -24)), guitar = inst ("SceneGuitar", 0, {}, 32, single (32, { 0, 1.5, 3 }, 1.4, -12)), toys = inst ("ToyBox", 5, { { "octave", 2 } }, 32, melody (32, 0));
    const auto stabs = inst ("RaveBox", 0, { { "chord", 0 } }, 32, chords (32, 1.5, 0.7)), piano = inst ("SadPiano", 4, {}, 16, chords (16, 4, 3.8)), pads = inst ("ChordBuddy", 0, { { "space", 0 } }, 16, [&] { Tune t (beat); const int white[] = { 60, 69, 64, 71 }; for (int b = 0; b < 4; ++b) t.add (white[b], b * 4, 3.9); return t; }());

    auto s = blank (124);
    // Start: a piano and a voice from the next room.
    mix (s, level (piano, -25), 0); mix (s, level (fx ("WhereAmI", 1, cut (vocal, 0, 16)), -24), 0); mix (s, level (inst ("RubberToys", 0, {}, 16, single (16, { 1, 2.5 }, 0.2, 12)), -31), 0);
    // Build up: everything goes through one knob.
    { auto b = blank (16); mix (b, level (inst ("AcidIdol", 5, { { "squelch", 45 } }, 16, Tune (beat)), -20), 0); mix (b, level (inst ("BreakMachine", 3, {}, 16, Tune (beat)), -19), 0); mix (b, level (fx ("HarmonySquad", 0, cut (vocal, 16, 16)), -18), 0); mix (b, level (piano, -23), 0); mix (s, fx ("BuildUp", 0, b, { { "bars", 2 }, { "gap", 2 } }), 16); }
    // Drop.
    mix (s, level (inst ("RubberToys", 2, {}, 4, Tune (beat).add (36, 0, 2)), -17), 32); mix (s, level (drums, -15), 32); mix (s, level (low, -16), 32); mix (s, level (guitar, -18), 32); mix (s, level (toys, -20), 32);
    { auto v = high; mix (v, fx ("SliceShuffle", 3, cut (high, 24, 8)), 24, 0.7f); mix (s, level (v, -16), 32); }
    mix (s, level (inst ("GameSounds", 4, {}, 4, Tune (beat).add (60, 0, 1)), -20), 60);
    // Second half: rave.
    mix (s, level (drums, -15), 64); mix (s, level (low, -17), 64); mix (s, level (stabs, -17), 64); mix (s, level (inst ("RaveBox", 1, {}, 32, single (32, { 0, 1.5, 2.25, 3 }, 0.4, 12)), -19), 64); mix (s, level (fx ("ScreamMachine", 0, cut (vocal, 0, 32)), -21), 64); mix (s, level (fx ("ScratchIt", 0, high, { { "chop", 60 } }), -17), 64);
    // Goodbye: robots, a frozen voice and an old piano.
    { auto v = blank (24); mix (v, cut (vocal, 0, 8), 0); mix (s, level (fx ("RobotChoir", 0, v, { { "chords", 1 } }), -20), 96); mix (s, level (fx ("FreezeFrame", 0, v), -22), 96); } mix (s, level (inst ("SadPiano", 2, {}, 24, chords (12, 4, 3.8, 12)), -20), 96);
    auto done = fx ("Maxxer", 1, fx ("EasySqueeze", 3, s), { { "amount", 35 }, { "loud", 4 } }); for (int c = 0; c < 2; ++c) done.applyGainRamp (c, (int) (112 * beat), (int) (12 * beat), 1.0f, 0.0f);
    writeWav (done, "two song"); std::cout << "song " << done.getNumSamples() / SR << " s, intro " << rms (done, 0, 6) << ", build " << rms (done, 6, 12) << ", drop " << rms (done, 12, 24) << ", rave " << rms (done, 24, 36) << " dB, end " << rms (done, 36, 41) << ", peak " << done.getMagnitude (0, done.getNumSamples()) << std::endl;

    // Clips. Before and after have the same loudness.
    auto ends = [&] (Buf b) { const int n = b.getNumSamples(); for (int c = 0; c < 2; ++c) { b.applyGainRamp (c, 0, 200, 0.0f, 1.0f); b.applyGainRamp (c, n - 2000, 2000, 1.0f, 0.0f); } return b; };
    auto save = [&] (Buf b, const juce::String& name, double want = -17.0) { b = level (ends (std::move (b)), want); const float m = b.getMagnitude (0, b.getNumSamples()); if (m > 0.95f) b.applyGain (0.95f / m); writeWav (b, "two " + name); };
    const auto dry = cut (vocal, 0, 16); auto band = blank (16); mix (band, level (cut (drums, 0, 16), -15), 0); mix (band, level (cut (low, 0, 16), -17), 0); mix (band, level (cut (stabs, 0, 16), -18), 0); mix (band, level (cut (toys, 0, 16), -21), 0);
    auto dirty = dry; { Noise z; for (int k = 0; k < 40; ++k) { const int at = (int) (z.next01() * (float) (dirty.getNumSamples() - 100)); const float a = 0.25f + 0.3f * z.next01(); for (int i = 0; i < 6; ++i) for (int c = 0; c < 2; ++c) dirty.addSample (c, at + i, a * (i & 1 ? -1.0f : 1.0f) * (1.0f - (float) i / 6.0f)); } }
    auto uneven = dry; for (int b = 0; b < 16; ++b) { static const float g[] = { 1.0f, 0.2f, 0.7f, 0.1f, 0.5f, 1.0f, 0.15f, 0.35f }; for (int c = 0; c < 2; ++c) uneven.applyGain (c, (int) (b * beat), (int) beat, g[b % 8]); }
    auto harsh = dry; for (int c = 0; c < 2; ++c) { Filter a, b; a.set (SR, 3300.0f, 9.0f); b.set (SR, 6200.0f, 9.0f); for (int i = 0; i < harsh.getNumSamples(); ++i) harsh.setSample (c, i, b.bell (a.bell (harsh.getSample (c, i), 9.0f), 9.0f)); }
    auto dull = band; for (int c = 0; c < 2; ++c) { Filter a, b; a.set (SR, 1500.0f, 0.5f); b.set (SR, 250.0f, 0.7f); for (int i = 0; i < dull.getNumSamples(); ++i) dull.setSample (c, i, b.bell (a.lowpass (dull.getSample (c, i)), 2.0f)); }
    const auto lead = inst ("IdolSynth", 0, {}, 16, melody (16, 0));
    Buf mouthBeat = blank (16); { const auto q = mouth (6.0, SR); mix (mouthBeat, q, 0); }
    struct Source { const char* name; const Buf* b; }; const std::vector<Source> sources { { "vocal", &dry }, { "drums", &straight }, { "chords", &pads }, { "lead", &lead }, { "song", &band }, { "dirty", &dirty }, { "uneven", &uneven }, { "harsh", &harsh }, { "dull", &dull }, { "mouth", &mouthBeat } };
    for (auto& q : sources) save (*q.b, juce::String ("dry-") + q.name, juce::String (q.name) == "dirty" ? -20.0 : -17.0);
    struct Pair { const char* key; int preset; const char* source; Set set; };
    for (auto& p : std::initializer_list<Pair> { { "HarmonySquad", 0, "vocal", {} }, { "VoiceSwap", 0, "vocal", {} }, { "RobotChoir", 0, "vocal", { { "chords", 1 } } }, { "ScreamMachine", 0, "vocal", {} }, { "LevelBuddy", 1, "uneven", { { "amount", 100 } } }, { "LastWord", 0, "vocal", {} }, { "OuchRemover", 0, "harsh", { { "amount", 100 }, { "most", 24 } } }, { "ClickFixer", 0, "dirty", { { "clicks", 100 } } }, { "HumSynth", 0, "vocal", {} }, { "BeatboxBuddy", 0, "mouth", {} },
              { "HotSauce", 1, "lead", {} }, { "SceneAmp", 5, "lead", { { "gain", 60 } } }, { "BuildUp", 0, "song", { { "bars", 2 } } }, { "SliceShuffle", 3, "drums", {} }, { "SayAh", 0, "chords", {} }, { "FreezeFrame", 0, "vocal", {} }, { "SpinMe", 0, "vocal", { { "speed", 1 }, { "amount", 100 } } }, { "ScratchIt", 0, "song", { { "length", 2 } } }, { "AlienRadio", 0, "vocal", {} }, { "WhereAmI", 0, "song", {} }, { "EasyEq", 3, "dull", { { "air", 12 }, { "bite", 12 }, { "voice", 8 }, { "lowcut", 30 }, { "ess", 10 } } }, { "EasySqueeze", 2, "drums", { { "amount", 85 }, { "hit", 60 } } }, { "VibeMatch", 0, "dull", { { "amount", 100 }, { "most", 15 } } }, { "CarTest", 0, "song", {} } })
    {
        Set ok; for (auto& e : allPlugins()) if (juce::String (e.key) == p.key) for (auto& x : p.set) for (auto& q : e.info().params) if (juce::String (q.id) == x.first) ok.push_back (x); if (ok.size() != p.set.size()) std::cout << "!! " << p.key << " has no such control" << std::endl;
        for (auto& q : sources) if (juce::String (q.name) == p.source)
        {
            auto in = *q.b; if (juce::String (p.key) == "VibeMatch") { auto twice = blank (32); mix (twice, in, 0); mix (twice, in, 16); save (cut (fx (p.key, p.preset, twice, ok), 16, 16), p.key); }      // it needs a moment to listen
            else save (fx (p.key, p.preset, in, ok), p.key, juce::String (p.source) == "dirty" ? -20.0 : -17.0);
        }
    }
    save (cut (inst ("FakeSinger", 0, {}, 16, melody (16, 0)), 0, 16), "FakeSinger"); save (cut (guitar, 0, 16), "SceneGuitar"); save (cut (drums, 0, 16), "BreakMachine"); save (inst ("AcidIdol", 1, {}, 16, Tune (beat)), "AcidIdol"); save (inst ("ToyBox", 0, {}, 16, melody (16, 0)), "ToyBox");
    save (inst ("Idol808", 0, {}, 16, Tune (beat).add (33, 0, 2.1).add (45, 2, 2.1).add (33, 4, 1.4).add (29, 5.5, 2.6).add (41, 8, 1.6).add (36, 9.5, 2.5).add (31, 12, 2.1).add (43, 14, 1.9)), "Idol808", -14);
    save (inst ("ChordBuddy", 1, { { "scale", 1 }, { "key", 9 } }, 16, [&] { Tune t (beat); const int white[] = { 60, 69, 64, 71 }; for (int b = 0; b < 4; ++b) t.add (white[b], b * 4, 3.9); return t; }()), "ChordBuddy");
    save (inst ("SadPiano", 0, {}, 16, [&] { auto t = chords (16, 4, 3.8); for (auto& n : song) t.add (n.note, n.at, n.len, 0.6f); return t; }()), "SadPiano");
    { auto b = blank (16); mix (b, inst ("RaveBox", 0, {}, 4, chords (4, 1.5, 0.7)), 0); int k = 1; for (int p : { 1, 5, 4 }) mix (b, level (inst ("RaveBox", p, {}, 4, Tune (beat).add (57, 0, 0.7).add (57, 1.5, 0.7).add (60, 2.25, 0.6).add (62, 3, 0.8)), -17), 4.0 * k++); save (b, "RaveBox"); }
    { auto b = blank (16); int k = 0; for (int p : { 0, 1, 5, 7, 3, 4, 2, 0 }) mix (b, level (inst ("RubberToys", p, {}, 2, Tune (beat).add (60, 0, 0.5).add (67, 0.75, 0.4).add (64, 1.25, 0.4)), -18), 2.0 * k++); save (b, "RubberToys"); }
    { auto b = blank (16); int k = 0; for (int p : { 0, 1, 2, 4, 5, 6, 7, 3 }) mix (b, level (inst ("GameSounds", p, {}, 2, Tune (beat).add (60, 0, 1)), -20), 2.0 * k++); save (b, "GameSounds"); }
    { Tune t (beat); for (int b = 0; b < 16; b += 4) { for (double q : { 0.0, 0.75, 2.5 }) t.add (36, b + q, 0.5); for (double q : { 1.0, 3.0 }) t.add (37, b + q, 0.5); for (int q = 0; q < 8; ++q) t.add (38, b + q * 0.5, 0.25, 0.6f); t.add (b & 4 ? 50 : 48, b + 3.5, 0.4); t.add (b & 4 ? 51 : 49, b + 1.5, 0.4); } save (inst ("PadLab", 0, {}, 16, t), "PadLab"); }
    {   // Three things, one after another, on top of each other.
        for (auto& e : allPlugins()) if (juce::String (e.key) == "LoopPedal") { Rig r (e); r.head.bpm = bpm; r.set ("bars", 3); r.set ("level", 100); auto b = blank (32); int k = 0; for (auto* in : { &pads, &straight, &dry }) { r.set ("mode", k == 0 ? 1.0f : 3.0f); mix (b, r.run (level (cut (*in, 0, 8), -20), 480, SR, {}, 0.0), 8.0 * k++); } r.set ("mode", 2); mix (b, r.run (blank (8), 480, SR, {}, 0.0), 24); save (b, "LoopPedal"); }
    }
    { auto x = std::make_shared<SpeedShop::Song>(); auto twice = blank (32); mix (twice, band, 0); mix (twice, band, 16); writeWavFile (twice, SR, outDir.getChildFile ("two shop.wav")); SpeedShop o; o.sr = SR; if (o.open (outDir.getChildFile ("two shop.wav"))) for (auto& e : allPlugins()) if (juce::String (e.key) == "SpeedShop") { Rig r (e, false); std::atomic<float> p { 0 }; std::atomic<bool> stop { false }; const auto out = outDir.getChildFile ("two shop out.wav"); SpeedShop::render (o.getSong(), valuesOf (r.proc), out, p, stop); Buf b; readSound (out, b, SR, 7.5); save (b, "SpeedShop"); out.deleteFile(); } outDir.getChildFile ("two shop.wav").deleteFile(); }
    {   // The same mix, with and without the music making room.
        auto run = [&] (float much) { for (auto& e : allPlugins()) if (juce::String (e.key) == "MakeRoom") { Rig v (e), m (e); v.set ("role", 1); m.set ("amount", much); auto a = level (dry, -20), b = level (band, -15), out = blank (16); for (auto* q : { &v, &m }) { q->proc.setPlayConfigDetails (2, 2, SR, 256); q->proc.prepareToPlay (SR, 256); } for (int at = 0; at + 256 <= out.getNumSamples(); at += 256) { Buf x (2, 256), y (2, 256); for (int c = 0; c < 2; ++c) { x.copyFrom (c, 0, a, c, at, 256); y.copyFrom (c, 0, b, c, at, 256); } juce::MidiBuffer none; v.proc.processBlock (x, none); m.proc.processBlock (y, none); for (int c = 0; c < 2; ++c) { out.copyFrom (c, at, x, c, 0, 256); out.addFrom (c, at, y, c, 0, 256); } } return out; } return blank (1); };
        save (run (0), "dry-room"); save (run (85), "MakeRoom");
    }
}
