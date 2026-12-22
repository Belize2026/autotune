// FxTests <folder> showcase4: a song and a clip of each plugin from the third set. The robot sings real words.
static void showcase4()
{
    const double bpm = 160.0, beat = 60.0 / bpm * SR; using Set = std::vector<std::pair<const char*, float>>;
    auto mix = [&] (Buf& to, const Buf& from, double atBeat, float gain = 1.0f) { const int at = (int) (atBeat * beat), n = std::min (from.getNumSamples(), to.getNumSamples() - at); for (int c = 0; c < 2; ++c) if (n > 0) to.addFrom (c, at, from, c, 0, n, gain); };
    auto level = [] (Buf b, double want) { const double now = std::max (rms (b), rms (b, 0, 1.0e9, 1)); b.applyGain ((float) std::pow (10.0, (want - now) / 20.0)); return b; };
    auto blank = [&] (double beats) { Buf b (2, (int) (beats * beat)); b.clear(); return b; };
    auto cut = [&] (const Buf& b, double from, double beats) { Buf o = blank (beats); const int a = (int) (from * beat), n = std::min (o.getNumSamples(), b.getNumSamples() - a); for (int c = 0; c < 2; ++c) o.copyFrom (c, 0, b, c, a, n); return o; };
    auto known = [] (const char* key, const Set& s) { for (auto& e : allPlugins()) if (juce::String (e.key) == key) for (auto& x : s) { bool ok = juce::String (x.first) == "mix"; for (auto& q : e.info().params) ok = ok || juce::String (q.id) == x.first; if (! ok) std::cout << "!! " << key << " has no control called " << x.first << std::endl; } };
    auto inst = [&] (const char* key, int preset, Set s, double beats, const Tune& t, double start = 0.0) { known (key, s); return playPlugin ({ key, preset, s }, beats, bpm, nullptr, start, t.m); };
    auto fx = [&] (const char* key, int preset, const Buf& in, Set s = {}, double start = 0.0) { known (key, s); return playPlugin ({ key, preset, s }, in.getNumSamples() / beat, bpm, &in, start); };
    // Am F C G. Every chord lasts a bar.
    const int roots[] = { 57, 53, 60, 55 }; auto third = [] (int root) { return root == 57 ? 3 : 4; };
    auto chords = [&] (double beats, double step, double len, int up = 0) { Tune t (beat); for (double b = 0; b < beats; b += step) { const int r = roots[(int) (b / 4) % 4]; for (int q : { 0, third (r), 7 }) t.add (r + up + q, b, len, 0.8f); } return t; };
    auto single = [&] (double beats, std::initializer_list<double> hits, double len, int up) { Tune t (beat); for (double b = 0; b < beats; b += 4) for (double h : hits) t.add (roots[(int) (b / 4) % 4] + up, b + h, len, 0.95f); return t; };
    // Four lines, one note for each piece of a word.
    const juce::String words = "I drew a heart on a broken screen\nyou are the best bug I ever seen\nglitter and static I'm wide awake\nlove me again when the servers break";
    struct N { int note; double at, len; }; const std::vector<N> line {
        { 69, 0, 0.5 }, { 72, 0.5, 0.5 }, { 72, 1, 0.5 }, { 76, 1.5, 1 }, { 74, 2.5, 0.5 }, { 72, 3, 0.5 }, { 72, 3.5, 0.75 }, { 74, 4.5, 0.5 }, { 69, 5, 2.5 },
        { 72, 8, 0.5 }, { 74, 8.5, 0.5 }, { 74, 9, 0.5 }, { 76, 9.5, 1 }, { 79, 10.5, 1 }, { 76, 11.5, 0.5 }, { 74, 12, 0.75 }, { 72, 13, 0.5 }, { 74, 13.5, 2 },
        { 76, 16, 0.5 }, { 76, 16.5, 0.5 }, { 74, 17, 0.5 }, { 72, 17.5, 0.75 }, { 72, 18.5, 0.5 }, { 74, 19, 0.5 }, { 77, 19.5, 1 }, { 76, 20.5, 0.5 }, { 72, 21, 2.5 },
        { 79, 24, 0.75 }, { 76, 25, 0.5 }, { 74, 25.5, 0.5 }, { 76, 26, 1 }, { 74, 27, 0.5 }, { 74, 27.5, 0.5 }, { 76, 28, 0.5 }, { 74, 28.5, 0.5 }, { 74, 29, 2.5 } };
    auto sing = [&] (const juce::String& text, int preset, Set s, double beats, const Tune& t) { for (auto& e : allPlugins()) if (juce::String (e.key) == "RobotPopstar") { Rig r (e); r.proc.setCurrentProgram (preset); for (auto& [id, v] : s) r.set (id, v); dynamic_cast<RobotPopstar&> (*r.proc.engine).setText (text); r.head.bpm = bpm; const int n = (int) (beats * beat); auto in = blank (beats + 4); const auto all = r.run (in, 480, SR, t.m, 0.0); Buf o (2, n); for (int c = 0; c < 2; ++c) o.copyFrom (c, 0, all, c, r.proc.getLatencySamples(), n); return o; } return blank (beats); };
    auto lines = [&] (double beats, int up) { Tune t (beat); for (auto& n : line) if (n.at * 2 < beats) t.add (n.note + up, n.at * 2, n.len * 1.8, 0.9f); return t; };
    // Half speed, so you can hear the words. A quiet copy sings one octave up.
    const auto vocal = [&] { auto v = sing (words, 0, { { "letters", 80 } }, 64, lines (64, -12)); mix (v, sing (words, 1, { { "letters", 80 } }, 64, lines (64, 0)), 0, 0.35f); return v; }(), sad = sing (words, 3, { { "letters", 80 } }, 16, lines (16, -12));
    const auto dry = sing (words, 0, { { "echo", 0 }, { "room", 0 }, { "friends", 0 }, { "letters", 80 } }, 16, Tune (beat).add (57, 2, 0.7).add (60, 3, 0.8).add (60, 4, 0.4).add (64, 4.5, 2).add (62, 9, 0.7).add (60, 10, 0.4).add (62, 10.5, 1.2).add (64, 12, 0.6).add (57, 13, 2.5));
    const auto pads = inst ("Stardust", 0, {}, 32, chords (32, 4, 3.9)), arp = inst ("ArpAttack", 0, {}, 32, Tune (beat)), hats = inst ("HatTrick", 1, { { "human", 50 } }, 32, Tune (beat));
    const auto growl = inst ("MonsterGrowl", 0, {}, 32, single (32, { 0, 1.5, 2.5 }, 0.95, -24)), slap = inst ("SlapHappy", 0, {}, 32, single (32, { 0, 0.75, 1.5, 2.5, 3.25 }, 0.45, -12));
    const auto kicks = inst ("KickFactory", 0, { { "play", 1 }, { "note", 10 }, { "hard", 55 } }, 32, Tune (beat)), ravekick = inst ("KickFactory", 7, { { "note", 10 } }, 32, Tune (beat)), breaks = inst ("BreakMachine", 2, {}, 32, Tune (beat)), straight = inst ("BreakMachine", 5, {}, 16, Tune (beat));

    auto s = blank (116);
    // Start: a sad robot, a cloud and rain.
    { auto b = blank (16); mix (b, level (pads, -22), 0); mix (b, level (inst ("AnythingKeys", 0, {}, 16, chords (16, 2, 0.8, 12)), -27), 0); mix (b, level (sad, -19), 0); mix (s, fx ("RainyDay", 0, b, { { "amount", 35 } }), 0); }
    // Build up.
    mix (s, level (fx ("Doodle", 5, arp, { { "what", 1 } }), -19), 16); mix (s, level (cut (pads, 0, 16), -24), 16); mix (s, level (inst ("DramaQueen", 2, { { "drama", 85 } }, 16, chords (16, 0.5, 0.25)), -20), 16); mix (s, level (cut (hats, 0, 16), -24), 16); mix (s, level (fx ("BreatheIn", 0, cut (vocal, 48, 16)), -16), 16); mix (s, level (cut (kicks, 0, 12), -18), 16);
    // Drop.
    mix (s, level (kicks, -14), 32); mix (s, level (fx ("DrumSwap", 1, breaks, { { "old", 60 } }), -19), 32); mix (s, level (hats, -24), 32); mix (s, level (growl, -17), 32); mix (s, level (arp, -20), 32); mix (s, level (cut (vocal, 0, 32), -13), 32); mix (s, level (fx ("HypeCrew", 0, cut (vocal, 16, 16), { { "me", 0 } }), -17), 48);
    // Rave.
    mix (s, level (ravekick, -13), 64); mix (s, level (hats, -25), 64); mix (s, level (inst ("FlipIt", 4, { { "pitch", 0 } }, 32, Tune (beat)), -18), 64); mix (s, level (inst ("DramaQueen", 4, {}, 32, chords (32, 1.5, 0.6)), -19), 64); mix (s, level (slap, -19), 64); mix (s, level (fx ("VoiceCrack", 0, cut (vocal, 32, 32)), -13), 64);
    // Goodbye.
    { auto b = blank (20); mix (b, level (cut (sad, 0, 8), -19), 0); mix (b, level (inst ("Stardust", 3, {}, 20, chords (12, 4, 3.9)), -22), 0); mix (b, level (inst ("DramaQueen", 7, {}, 20, [&] { Tune t (beat); int k = 0; for (int q : { 57, 60, 64, 69, 72, 76, 81, 84 }) t.add (q, 8 + 0.25 * k++, 3, 0.7f); return t; }()), -25), 0); mix (s, fx ("RainyDay", 0, b, { { "amount", 40 } }), 96); }
    // Song Map makes the hole and the boom. Ready To Upload keeps it safe.
    auto done = fx ("ReadyToUpload", 0, fx ("Maxxer", 1, fx ("SongMap", 0, s, { { "drama", 80 }, { "rise", 45 } }, 32.0), { { "amount", 30 }, { "loud", 4 } })); for (int c = 0; c < 2; ++c) done.applyGainRamp (c, (int) (106 * beat), (int) (10 * beat), 1.0f, 0.0f);
    writeWav (done, "four song"); std::cout << "song " << done.getNumSamples() / SR << " s, intro " << rms (done, 0, 6) << ", build " << rms (done, 6, 12) << ", drop " << rms (done, 12, 24) << ", rave " << rms (done, 24, 36) << " dB, end " << rms (done, 36, 41) << ", peak " << done.getMagnitude (0, done.getNumSamples()) << std::endl;

    // Clips. Before and after have the same loudness.
    auto ends = [&] (Buf b) { const int n = b.getNumSamples(); for (int c = 0; c < 2; ++c) { b.applyGainRamp (c, 0, 200, 0.0f, 1.0f); b.applyGainRamp (c, n - 2000, 2000, 1.0f, 0.0f); } return b; };
    auto save = [&] (Buf b, const juce::String& name, double want = -17.0) { b = level (ends (std::move (b)), want); const float m = b.getMagnitude (0, b.getNumSamples()); if (m > 0.95f) b.applyGain (0.95f / m); writeWav (b, "four " + name); };
    const auto piano = inst ("SadPiano", 0, {}, 16, chords (16, 4, 3.8)), saws = inst ("IdolSynth", 0, {}, 16, chords (16, 4, 3.95)); auto band = blank (16); mix (band, level (cut (kicks, 0, 16), -15), 0); mix (band, level (cut (hats, 0, 16), -24), 0); mix (band, level (cut (slap, 0, 16), -18), 0); mix (band, level (cut (arp, 0, 16), -18), 0);
    struct Source { const char* name; const Buf* b; }; const std::vector<Source> sources { { "vocal", &dry }, { "drums", &straight }, { "chords", &saws }, { "piano", &piano }, { "song", &band } }; for (auto& q : sources) save (*q.b, juce::String ("dry-") + q.name);
    struct Pair { const char* key; int preset; const char* source; Set set; double start; };
    for (auto& p : std::initializer_list<Pair> { { "HypeCrew", 0, "vocal", {}, 0 }, { "VoiceCrack", 0, "vocal", { { "chance", 100 }, { "length", 230 } }, 0 }, { "BreatheIn", 0, "vocal", { { "ghost", 100 } }, 0 }, { "DrumSwap", 2, "drums", {}, 0 }, { "SwingSet", 2, "drums", {}, 0 }, { "Doodle", 2, "chords", {}, 0 }, { "FingerPaint", 7, "song", {}, 0 }, { "SplitPersonality", 1, "song", {}, 0 }, { "RainyDay", 0, "piano", { { "amount", 60 } }, 0 }, { "SongMap", 0, "song", { { "drama", 100 }, { "gap", 3 }, { "noise", 60 }, { "boom", 70 } }, 56 } })
        for (auto& q : sources) if (juce::String (q.name) == p.source) save (fx (p.key, p.preset, *q.b, p.set, p.start), p.key);
    // The band listens to the voice first, then plays with it. Slower, so there is time to hear the chords.
    for (auto& e : allPlugins()) if (juce::String (e.key) == "BackMeUp")
    {
        const auto tune = cut (vocal, 0, 16);
        Rig r (e); auto& b = dynamic_cast<BackMeUp&> (*r.proc.engine); r.head.bpm = bpm; b.forget = true; b.learning = true; r.run (tune, 480, SR, {}, 0.0); b.learning = false; const auto g = b.think (4); std::cout << "band hears"; for (int k = 0; k < 4; ++k) std::cout << " " << BackMeUp::chordName (g.key, g.minor, g.degrees[(size_t) k]); std::cout << std::endl;
        r.set ("key", (float) g.key); r.set ("scale", g.minor ? 1.0f : 0.0f); for (size_t k = 0; k < 8; ++k) b.degrees[k] = g.degrees[k]; save (r.run (level (tune, -17), 480, SR, {}, 0.0), "BackMeUp");
    }
    save (cut (vocal, 0, 16), "RobotPopstar"); save (cut (pads, 0, 16), "Stardust"); save (cut (arp, 0, 16), "ArpAttack"); save (cut (hats, 0, 16), "HatTrick", -22); save (inst ("FlipIt", 0, {}, 16, Tune (beat)), "FlipIt");
    save (inst ("AnythingKeys", 0, {}, 16, [&] { Tune t (beat); for (auto& n : line) if (n.at < 16) t.add (n.note, n.at, n.len, 0.85f); return t; }()), "AnythingKeys");
    { auto b = blank (16); int k = 0; for (int p : { 0, 1, 3, 6 }) mix (b, level (inst ("MonsterGrowl", p, {}, 4, single (4, { 0, 1.5, 2.5 }, 0.95, -24)), -15), 4.0 * k++); save (b, "MonsterGrowl", -14); }
    { auto b = blank (16); int k = 0; for (int p : { 0, 1, 2, 4 }) mix (b, level (inst ("KickFactory", p, { { "play", p == 0 ? 2.0f : 1.0f }, { "note", 10 } }, 4, Tune (beat)), -14), 4.0 * k++); save (b, "KickFactory", -14); }
    { auto b = blank (24); mix (b, level (inst ("DramaQueen", 1, {}, 8, chords (8, 4, 3.8)), -16), 0); mix (b, level (inst ("DramaQueen", 3, {}, 4, chords (4, 1.5, 0.7)), -18), 8); mix (b, level (inst ("DramaQueen", 4, {}, 4, Tune (beat).add (64, 0, 0.7).add (69, 0.75, 0.7).add (72, 1.5, 1).add (76, 2.5, 1.4)), -18), 12); mix (b, level (inst ("DramaQueen", 6, {}, 8, Tune (beat).add (33, 0, 1).add (33, 0.75, 0.2, 0.5f).add (33, 1, 1).add (29, 2, 1).add (28, 3, 4)), -16), 16); save (b, "DramaQueen"); }
    { auto b = blank (16); int k = 0; for (int p : { 0, 1, 2, 4 }) mix (b, level (inst ("SlapHappy", p, {}, 4, single (4, { 0, 0.75, 1.5, 2.5, 3.25 }, 0.5, -12)), -16), 4.0 * k++); save (b, "SlapHappy", -15); }
}
