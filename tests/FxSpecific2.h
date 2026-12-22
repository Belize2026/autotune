// Checks for the plugins of the third set. One block per plugin.
static void specific2 (const Entry& e)
{
    const juce::String k (e.key);
    Rig r (e);
    juce::ignoreUnused (k, r);
    // Plays one key. Says how far a sound is from a note, in cents.
    auto play = [&] (int note, double held, double sec, float vel = 0.9f) { juce::MidiBuffer m; m.addEvent (juce::MidiMessage::noteOn (1, note, vel), 0); m.addEvent (juce::MidiMessage::noteOff (1, note), (int) (held * SR)); return r.run (Buf (2, (int) (sec * SR)), 512, SR, m); };
    auto cents = [&] (const Buf& b, double hz, double from, double to) { double best = -200, at = 0; for (double c = -80; c <= 80; c += 2) { const double x = tone (b, hz * std::pow (2.0, c / 1200.0), from, to); if (x > best) { best = x; at = c; } } return best > -60 ? at : 999.0; };
    auto hzOf = [] (int note) { return 440.0 * std::pow (2.0, (note - 69) / 12.0); };
    auto same = [&] (Engine& a, Engine& b) { juce::ValueTree x ("x"), y ("x"); a.save (x); b.load (x); b.save (y); return x.isEquivalentTo (y); };
    juce::Array<juce::File> mine;
    // A file on disk with one note in it, for the plugins you drop a sound on.
    auto noteFile = [&] (const char* name, double hz, double sec) { auto b = sine (sec, hz, 0.4f); for (int c = 0; c < 2; ++c) for (int h = 2; h < 5; ++h) for (int i = 0; i < b.getNumSamples(); ++i) b.addSample (c, i, 0.25f / (float) h * (float) std::sin (6.283185307 * hz * h * i / SR)); return writeWavFile (b, SR, outDir.getChildFile (name)); };
    // Loading a sound keeps a copy. The test takes away only the copy it made.
    auto dropped = [&] (Crate& c, const juce::File& f) { const auto before = c.folder().findChildFiles (juce::File::findFiles, false, "*.flac"); const bool ok = c.loadFile (f); for (auto& q : c.folder().findChildFiles (juce::File::findFiles, false, "*.flac")) if (! before.contains (q)) mine.add (q); return ok; };
    auto quietBut = [&] (std::initializer_list<const char*> off) { for (auto* q : off) r.set (q, 0); };
    juce::ignoreUnused (play, cents, hzOf, same, noteFile, dropped, quietBut);

    if (k == "RobotPopstar")
    {
        auto& p = dynamic_cast<RobotPopstar&> (*r.proc.engine); auto count = [&] (const char* w) { p.setText (w); return (int) p.script()->syllables.size(); };
        check (count ("beautiful") == 3 && count ("love") == 1 && count ("keyboard") == 2 && count ("strength") == 1 && count ("") == 0, "it knows how many notes a word needs");
        check (count ("xd uwu rawr soooo skrrt 2009") == 13, "it reads internet words and numbers too (" + juce::String (count ("xd uwu rawr soooo skrrt 2009")) + " notes)");
        r.set ("friends", 0); r.set ("vibrato", 0); r.set ("echo", 0); r.set ("room", 0); r.set ("robot", 100); p.setText ("ah"); double worst = 0; for (int q : { 50, 57, 64, 69 }) worst = std::max (worst, std::abs (cents (play (q, 1.4, 1.5), hzOf (q), 0.4, 1.3))); check (worst < 5, "it sings in tune (" + juce::String (worst, 0) + " cents off at worst)");
        p.setText ("one two three four"); juce::MidiBuffer m; for (int q = 0; q < 6; ++q) { m.addEvent (juce::MidiMessage::noteOn (1, 60, 0.9f), (int) (q * 0.4 * SR)); m.addEvent (juce::MidiMessage::noteOff (1, 60), (int) ((q + 0.8) * 0.4 * SR)); } r.run (Buf (2, (int) (2.6 * SR)), 512, SR, m); check (p.shown == 1, "every key sings the next word, and it starts again after the last one");
        { juce::MidiBuffer c; for (int q : { 60, 64, 67 }) c.addEvent (juce::MidiMessage::noteOn (1, q, 0.9f), q * 4); const auto o = r.run (Buf (2, (int) (1.5 * SR)), 512, SR, c); check (p.shown == 0 && tone (o, hzOf (60), 0.4, 1.4) > -45 && tone (o, hzOf (64), 0.4, 1.4) > -45 && tone (o, hzOf (67), 0.4, 1.4) > -45, "a chord sings one word together"); }
        r.set ("each", 2); p.setText ("one two three four five"); play (60, 3.5, 4.0); check (p.shown == 4, "The whole line keeps talking on one key");
        r.set ("each", 0); r.set ("restart", 1); p.setText ("one two three four"); { juce::MidiBuffer q; for (int i = 0; i < 5; ++i) { q.addEvent (juce::MidiMessage::noteOn (1, 60, 0.9f), (int) (i * 0.25 * SR)); q.addEvent (juce::MidiMessage::noteOff (1, 60), (int) ((i + 0.8) * 0.25 * SR)); } r.run (Buf (2, (int) (1.2 * SR)), 480, SR, q, 14.5); } check (p.shown == 1, "Words start again every 4 bars when you ask for it");
        RobotPopstar other; check (same (p, other) && other.getText() == p.getText(), "your words are saved");
        for (auto* odd : { "'", "...", "\xf0\x9f\x92\x96", "a", "zzzzzzzzzzzzzzzzzzzzzz", "strengths strengths strengths", "y", "ng" }) { p.setText (juce::String::fromUTF8 (odd)); if (! finite (play (60, 0.3, 0.6))) check (false, "strange words are safe"); }
    }
    if (k == "HypeCrew")
    {
        r.set ("me", 0); r.set ("hall", 0); r.set ("shout", 0); r.set ("sizes", 0); r.set ("sloppy", 0); r.set ("people", 6); const auto o = r.run (sine (3.0, 300, 0.3f)); check (rms (o, 1, 3) > -30, "the crew is there without you");
        r.set ("who", 100); const auto hi = r.run (sine (3.0, 300, 0.3f)); double up = -99, stay = -99; for (double c = -60; c <= 60; c += 6) { up = std::max (up, tone (hi, 300 * std::pow (2.0, (5.5 + c / 100) / 12), 1, 3)); stay = std::max (stay, tone (hi, 300 * std::pow (2.0, c / 1200), 1, 3)); } check (up > stay + 12, "small people have higher voices");
        r.set ("who", 0); r.set ("low", 100); check (tone (r.run (sine (3.0, 300, 0.3f)), 150, 1, 3) > -30, "Giant is an octave lower");
        r.neutral(); const auto v = r.run (voice (4.0)); Buf side (1, v.getNumSamples()); for (int i = 0; i < v.getNumSamples(); ++i) side.setSample (0, i, 0.5f * (v.getSample (0, i) - v.getSample (1, i))); check (rms (side) > rms (v) - 18, "people stand on both sides");
    }
    if (k == "VoiceCrack")
    {
        r.set ("chance", 100); r.set ("slide", 0); Buf in (2, (int) (4 * SR)); in.clear(); const auto s = sine (0.6, 300, 0.3f); for (int q = 0; q < 4; ++q) for (int c = 0; c < 2; ++c) in.copyFrom (c, (int) (q * SR), s, c, 0, s.getNumSamples());
        r.set ("length", 200); const auto o = r.run (in); check (tone (o, 600, 1.04, 1.18) > -20 && tone (o, 300, 1.04, 1.18) < -30 && tone (o, 300, 1.3, 1.55) > -14, "Flip in starts an octave up and snaps back");
        r.set ("kind", 1); r.set ("length", 150); const auto y = r.run (in); check (tone (y, 300, 1.0, 1.08) > -16 && tone (y, 600, 1.12, 1.22) > -20 && tone (y, 300, 1.32, 1.55) > -14, "Yodel breaks in the middle"); r.set ("chance", 0); check (diffDb (in, r.run (in)) < -100, "at zero nothing happens");
    }
    if (k == "BreatheIn")
    {
        const int lat = (r.run (Buf (2, 480)), r.proc.getLatencySamples()); Buf in (2, (int) (4 * SR)); in.clear(); const auto s = noiseBuf (0.4, 0.3f); for (int c = 0; c < 2; ++c) in.copyFrom (c, (int) (2 * SR), s, c, 0, s.getNumSamples()); r.set ("me", 0); r.set ("duck", 0); const auto o = r.run (in); const double at = 2.0 + lat / SR;
        check (rms (o, at - 0.12, at - 0.02) > rms (o, at - 0.45, at - 0.35) + 5 && rms (o, at - 0.12, at - 0.02) > -40, "the ghost grows until the word starts"); check (rms (o, at - 0.95, at - 0.8) < -70, "and it starts when Length says"); check (rms (o, at + 0.6, at + 0.9) < -55, "it is gone after the word");
        r.set ("me", 100); r.set ("ghost", 0); check (diffDb (in, r.run (in), lat) < -100, "at zero only your sound is left");
    }
    if (k == "Stardust")
    {
        auto& d = dynamic_cast<Stardust&> (*r.proc.engine); check (dropped (d.crate, noteFile ("stardust note.wav", 185.0, 3.0)) && d.crate.get()->tuned && std::abs (d.crate.get()->note - 54.0f) < 0.1f, "it hears that the sound is an F#");
        for (auto* q : { "sparkle", "detune", "room", "echo" }) r.set (q, 0); r.set ("attack", 2); r.set ("grain", 500); double worst = 0; for (int q : { 48, 60, 67, 76 }) { auto o = play (q, 3, 3); float is = 0; o.applyGainRamp (0, (int) (0.5 * SR), 0, 1); worst = std::max (worst, findNote (o, SR, is) ? std::abs (is - q) * 100.0 : 999.0); } check (worst < 10, "the cloud plays in tune (" + juce::String (worst, 0) + " cents off at worst)");
        check (rms (play (60, 0.5, 4.0), 3.6, 4.0) < rms (play (60, 4.0, 4.0), 3.6, 4.0) - 6, "it fades after you let go"); Stardust other; check (same (d, other) && other.crate.get()->length() == d.crate.get()->length(), "your sound is saved with the song");
    }
    if (k == "AnythingKeys")
    {
        auto& d = dynamic_cast<AnythingKeys&> (*r.proc.engine); check (dropped (d.crate, noteFile ("anything note.wav", 311.1, 1.2)) && std::abs (d.crate.get()->note - 63.0f) < 0.1f, "it hears that the sound is a D#");
        for (auto* q : { "punch", "twins", "echo", "room" }) r.set (q, 0); double worst = 0; for (int q : { 48, 60, 67, 76 }) worst = std::max (worst, std::abs (cents (play (q, 0.5, 0.5), hzOf (q), 0.05, 0.45))); check (worst < 6, "every key is in tune (" + juce::String (worst, 0) + " cents off at worst)");
        r.set ("release", 50); check (rms (play (63, 3, 3), 2, 3) < -60, "Play once stops at the end"); r.set ("hold", 1); const auto o = play (63, 5, 5); double lo = 99, hi = -99; for (double q = 1; q < 4.8; q += 0.05) { const double x = rms (o, q, q + 0.05); lo = std::min (lo, x); hi = std::max (hi, x); } check (hi - lo < 1.5, "Hold goes on for ever with no bump (" + juce::String (hi - lo, 1) + " dB)");
        r.set ("hold", 2); check (rms (play (63, 5, 5), 4, 5) > -30, "Forwards and back goes on too"); r.set ("hold", 0); r.set ("from", 60); check (rms (play (63, 3, 3), 0.55, 1.0) < -60, "Start and End choose a part"); check (dropped (d.crate, noteFile ("tiny.wav", 900, 0.01)) && finite (play (60, 1, 1)), "a very short sound is safe"); AnythingKeys other; check (same (d, other), "your sound is saved with the song");
    }
    if (k == "FlipIt")
    {
        auto& d = dynamic_cast<FlipIt&> (*r.proc.engine); const auto f = writeWavFile (song (16.0), SR, outDir.getChildFile ("flip song.wav")); check (dropped (d.crate, f), "it reads a song"); d.study(); check (std::abs (d.known()->bpm - 120.0) < 1.0 && d.known()->beats >= 28, "it hears that the song is 120 BPM (" + juce::String (d.known()->bpm, 1) + ")");
        d.seed = 5; const auto a = r.run (Buf (2, (int) (8 * SR))); d.seed = 6; const auto b = r.run (Buf (2, (int) (8 * SR))); check (diffDb (a, b) > -10, "Flip makes something new"); d.seed = 5; check (diffDb (a, r.run (Buf (2, (int) (8 * SR)))) < -100, "and the old one is not lost");
        r.set ("echo", 0); r.set ("room", 0); const auto o = r.run (Buf (2, (int) (8 * SR))); Buf p (2, (int) (4 * SR)), q (2, (int) (4 * SR)); for (int c = 0; c < 2; ++c) { p.copyFrom (c, 0, o, c, 0, (int) (4 * SR)); q.copyFrom (c, 0, o, c, (int) (4 * SR), (int) (4 * SR)); } check (diffDb (p, q) < -25, "the pattern comes back every 2 bars (" + juce::String (diffDb (p, q), 0) + " dB off)");
        r.set ("bars", 0); { const auto w = r.run (Buf (2, (int) (4 * SR))); Buf x (2, (int) (2 * SR)), y (2, (int) (2 * SR)); for (int c = 0; c < 2; ++c) { x.copyFrom (c, 0, w, c, 0, (int) (2 * SR)); y.copyFrom (c, 0, w, c, (int) (2 * SR), (int) (2 * SR)); } check (diffDb (x, y) < -20, "or every bar"); }
        r.set ("holes", 100); r.set ("crazy", 0); check (rms (r.run (Buf (2, (int) (8 * SR)))) < rms (o) - 5, "Holes leaves gaps"); r.head.playing = false; check (rms (r.run (Buf (2, (int) SR)), 0.3) < -70, "silent when the DAW is stopped"); r.head.playing = true; FlipIt other; check (same (d, other) && std::abs (other.known()->bpm - d.known()->bpm) < 0.1, "your flip is saved with the song");
    }
    if (k == "DrumSwap")
    {
        auto& d = dynamic_cast<DrumSwap&> (*r.proc.engine); const auto in = mouth (4.0); auto count = [&] (float w) { r.neutral(); r.set ("which", w); r.set ("new", 0); r.run (in); return d.found.load(); }; const int a = count (0), b = count (1), c = count (2), all = count (3); check (std::abs (a - 5) <= 1 && std::abs (b - 4) <= 1 && std::abs (c - 7) <= 1 && std::abs (all - 16) <= 1, "it finds 5 kicks, 4 snares, 7 hats and 16 hits: " + juce::String (a) + ", " + juce::String (b) + ", " + juce::String (c) + ", " + juce::String (all));
        r.neutral(); r.run (song (4.0)); check (std::abs (d.found - 8) <= 1, "it finds the kick inside a whole song (" + juce::String (d.found) + " of 8)");
        Buf one (2, (int) SR); one.clear(); const auto q = mouth (0.24); for (int ch = 0; ch < 2; ++ch) one.copyFrom (ch, (int) (0.5 * SR), q, ch, 0, q.getNumSamples()); r.set ("old", 100); r.set ("room", 0); const auto o = r.run (one); const int lat = r.proc.getLatencySamples(); int at = 0; for (int i = 0; i < o.getNumSamples(); ++i) if (std::abs (o.getSample (0, i) - (i >= lat ? one.getSample (0, i - lat) : 0.0f)) > 0.05f) { at = i; break; } check (std::abs (at - lat - 0.5 * SR) < 0.004 * SR, "the new drum lands on time (" + juce::String ((at - lat - 0.5 * SR) / SR * 1000, 1) + " ms off)");
        check (dropped (d.crate, noteFile ("my drum.wav", 500, 0.2)), "your own drum loads"); r.set ("own", 1); check (tone (r.run (one), 500, 0.52, 0.68) > -20, "and plays");
    }
    if (k == "ArpAttack")
    {
        auto& a = dynamic_cast<ArpAttack&> (*r.proc.engine); r.set ("chords", 0); r.set ("sound", 1); r.set ("bright", 100); quietBut ({ "detune", "echo", "room", "pump", "swing" }); r.set ("length", 90); for (auto& q : a.steps) { q.row = -1; q.a = q.b = false; } a.steps[0].row = 0; a.steps[4].row = 1; a.steps[8].row = 3; a.steps[12].row = 5;
        juce::MidiBuffer m; for (int q : { 60, 64, 67 }) m.addEvent (juce::MidiMessage::noteOn (1, q, 0.9f), 0); const auto o = r.run (Buf (2, (int) (2 * SR)), 512, SR, m); const int want[] = { 60, 64, 72, 79 }; bool ok = true; for (int q = 0; q < 4; ++q) ok = ok && tone (o, hzOf (want[q]), q * 0.5 + 0.01, q * 0.5 + 0.1) > -26 && rms (o, q * 0.5 + 0.3, q * 0.5 + 0.48) < -55; check (ok, "it plays the notes you draw, and nothing else");
        r.run (Buf (2, 4800)); a.allNotesOff(); check (rms (r.run (Buf (2, (int) SR)), 0.2) < -70, "silent when you hold nothing"); r.set ("chords", 1); check (rms (r.run (Buf (2, (int) SR))) > -40, "or it brings its own chords"); check (a.midi (valuesOf (r.proc)).getTrack (0)->getNumEvents() == 33, "Drag MIDI has the same notes"); r.head.playing = false; check (rms (r.run (Buf (2, (int) SR)), 0.2) < -70, "silent when the DAW is stopped"); r.head.playing = true; ArpAttack other; check (same (a, other) && other.steps[8].row == 3, "your pattern is saved");
        r.set ("chords", 0); r.set ("latch", 1); juce::MidiBuffer tap; tap.addEvent (juce::MidiMessage::noteOn (1, 60, 0.9f), 0); tap.addEvent (juce::MidiMessage::noteOff (1, 60), 4800); check (rms (r.run (Buf (2, (int) (2 * SR)), 512, SR, tap), 1.0) > -45, "Keep going carries on after you let go"); r.set ("latch", 0); check (rms (r.run (Buf (2, (int) SR)), 0.2) < -70, "and stops when you turn it off");
        int c[3]; bool fits = true; for (int st = 0; st < 5; ++st) for (int ky = 0; ky < 12; ++ky) for (int b = 0; b < 4; ++b) { ArpAttack::chordOf (st, b, ky, c); for (int q : c) { const int d = ((q - ky) % 12 + 12) % 12; fits = fits && (d == 0 || d == 2 || d == 3 || d == 5 || d == 7 || d == 8 || d == 10 || (st == 2 && b == 3 && d == 11)) && q >= 36 && q < 72; } } check (fits, "its chords fit every key");
    }
    if (k == "MonsterGrowl")
    {
        quietBut ({ "sub", "wide", "room", "glide", "squash" }); r.set ("speed", 2); r.set ("from", 0); r.set ("to", 4); r.set ("talk", 100); const auto o = play (36, 2, 2); auto top = [&] (double a, double b) { double x = 0; for (int h = 30; h < 45; ++h) x += std::pow (10.0, tone (o, hzOf (36) * h, a, b) / 10); return db (std::sqrt (x)) - rms (o, a, b); }; check (top (0.7, 0.8) > top (0.95, 1.03) + 6, "the mouth opens and closes in time");
        r.neutral(); r.set ("sub", 100); check (std::abs (cents (play (36, 2, 2), hzOf (36), 0.4, 1.9)) <= 4, "the low end is in tune"); r.set ("wide", 100); const auto w = play (36, 2, 2); check (std::abs (tone (w, hzOf (36), 0.5, 1.9, 0) - tone (w, hzOf (36), 0.5, 1.9, 1)) < 1.5, "and stays in the middle"); check (rms (play (36, 0.5, 2), 1.5, 2) < -60, "it stops when you let go");
        auto two = [&] (float ms) { r.neutral(); quietBut ({ "sub", "wide", "room" }); r.set ("glide", ms); juce::MidiBuffer m; m.addEvent (juce::MidiMessage::noteOn (1, 36, 0.9f), 0); m.addEvent (juce::MidiMessage::noteOn (1, 48, 0.9f), (int) SR / 2); m.addEvent (juce::MidiMessage::noteOff (1, 36), (int) (0.6 * SR)); return r.run (Buf (2, (int) (2 * SR)), 512, SR, m); }; check (diffDb (two (0), two (400)) > -20, "Glide slides between notes that overlap");
    }
    if (k == "KickFactory")
    {
        r.set ("room", 0); r.set ("click", 0); r.set ("length", 80); r.set ("kind", 6); double worst = 0; for (int q = 1; q <= 12; ++q) { r.set ("note", (float) q); worst = std::max (worst, std::abs (cents (play (40, 1, 1.5), hzOf ((int) KickFactory::rootOf (q, 0)), 0.25, 1.2))); } check (worst <= 6, "every kick is in tune (" + juce::String (worst, 0) + " cents off at worst)");
        r.neutral(); r.set ("play", 1); const auto o = r.run (Buf (2, (int) (4 * SR))); bool ok = true; for (int b = 1; b < 8; ++b) ok = ok && rms (o, b * 0.5, b * 0.5 + 0.05) > -12 && rms (o, b * 0.5 - 0.05, b * 0.5 - 0.004) < -26; check (ok, "Every beat lands on every beat"); r.set ("rev", 100); check (rms (r.run (Buf (2, (int) (4 * SR))), 1.3, 1.45) > -24, "Reverse bass fills the gaps"); r.head.playing = false; check (rms (r.run (Buf (2, (int) SR)), 0.1) < -70, "silent when the DAW is stopped"); r.head.playing = true;
        for (int q = 0; q < 8; ++q) { r.proc.setCurrentProgram (q); const auto b = KickFactory::one (valuesOf (r.proc)); if (! (finite (b) && b.getMagnitude (0, b.getNumSamples()) > 0.4f && b.getRMSLevel (0, b.getNumSamples() - 500, 500) < 0.01f)) check (false, "Drag kick makes a good file for " + r.proc.getProgramName (q)); }
    }
    if (k == "HatTrick")
    {
        auto& h = dynamic_cast<HatTrick&> (*r.proc.engine); quietBut ({ "room", "length", "human", "move" }); for (auto& q : h.steps) { q.row = -1; q.a = q.b = false; } h.steps[0].row = 0; h.steps[4].row = 3; h.steps[8].row = 0; h.steps[8].a = true;
        const auto o = r.run (Buf (2, (int) (2 * SR))); auto hits = [&] (double a, double b) { int c = 0; double was = -99; for (double q = a; q < b; q += 0.004) { const double x = rms (o, q, q + 0.004); if (x > was + 9 && x > -45) ++c; was = x; } return c; }; check (rms (o, 0, 0.02) > -40 && rms (o, 0.2, 0.45) < -60 && hits (0.49, 0.64) == 4, "it plays the boxes you draw, and a roll of 4 is 4 hats (" + juce::String (hits (0.49, 0.64)) + ")"); check (rms (o, 1.08, 1.12) > -45, "open hats ring longer"); check (h.midi (valuesOf (r.proc)).getTrack (0)->getNumEvents() == 13, "Drag MIDI has the same hats");
        h.drawn = true; r.set ("busy", 100); r.run (Buf (2, 4800)); check (h.steps[4].row == 3 && h.steps[1].row == -1, "Busy never changes hats you drew yourself"); HatTrick other; check (same (h, other) && other.steps[4].row == 3, "your hats are saved"); auto countOf = [&] (float busy, float rolls) { int a = 0, b = 0; for (juce::uint32 q = 0; q < 30; ++q) { h.write (q, busy, rolls, 0); for (auto& x : h.steps) { a += x.row >= 0; b += x.row > 0; } } return std::pair<int, int> (a, b); }; const auto lo = countOf (0.1f, 0), hi = countOf (1, 1); check (hi.first > lo.first * 3 / 2 && lo.second == 0 && hi.second > 80, "Busy and Rolls change what it writes"); r.head.playing = false; check (rms (r.run (Buf (2, (int) SR)), 0.1) < -70, "silent when the DAW is stopped"); r.head.playing = true;
    }
    if (k == "DramaQueen")
    {
        r.neutral(); quietBut ({ "hall", "vibrato", "low", "swell", "tremble" }); r.set ("attack", 0); for (int w : { 0, 1, 2, 3, 4, 7 }) { r.set ("who", (float) w); double worst = 0; for (int q : { 48, 60, 72 }) { auto o = play (q, 1.0, 1.0); worst = std::max (worst, std::abs (cents (o, hzOf (q), w == 1 ? 0.03 : 0.12, w == 1 ? 0.3 : w == 2 ? 0.5 : 0.95))); } check (worst <= (w == 1 ? 24 : 14), juce::String (DramaQueen::info().params[1].choices[(size_t) w]) + " are in tune (" + juce::String (worst, 0) + " cents)"); }
        r.set ("who", 0); auto air = [&] { const auto o = play (60, 1.5, 1.5); double x = 0; for (int h = 10; h < 25; ++h) x += std::pow (10.0, tone (o, hzOf (60) * h, 0.5, 1.5) / 10); return db (std::sqrt (x)); }; r.set ("drama", 10); const double a = air(); r.set ("drama", 100); check (air() > a + 15, "more drama is louder and brighter"); r.neutral(); r.set ("swell", 100); r.set ("hall", 0); const auto o = play (60, 4, 4); check (rms (o, 3, 4) > rms (o, 0.9, 1.3) + 1.5, "Swell grows");
    }
    if (k == "SlapHappy")
    {
        quietBut ({ "sub", "room", "wide", "dirt", "mute" }); r.set ("octave", 2); for (int st = 0; st < 6; ++st) { r.set ("style", (float) st); double worst = 0; for (int q : { 28, 33, 40, 47, 55 }) worst = std::max (worst, std::abs (cents (play (q, 1.5, 1.5), hzOf (q), 0.2, 1.2))); check (worst <= 8, juce::String (SlapHappy::info().params[1].choices[(size_t) st]) + ": every string is in tune (" + juce::String (worst, 0) + " cents)"); }
        r.set ("style", 0); juce::MidiBuffer m; m.addEvent (juce::MidiMessage::noteOn (1, 40, 0.9f), 0); m.addEvent (juce::MidiMessage::noteOn (1, 45, 0.9f), (int) SR / 2); m.addEvent (juce::MidiMessage::noteOff (1, 40), (int) (0.6 * SR)); const auto o = r.run (Buf (2, (int) (2 * SR)), 512, SR, m); check (tone (o, hzOf (45), 0.9, 1.8) > tone (o, hzOf (40), 0.9, 1.8) + 15, "notes that overlap slide"); r.set ("slide", 0); check (diffDb (o, r.run (Buf (2, (int) (2 * SR)), 512, SR, m)) > -30, "and Slide changes how"); r.set ("mute", 100); check (rms (play (40, 1, 1), 0.6, 1) < -45, "Palm mute is short");
    }
//NEXT
    for (auto& f : mine) f.deleteFile();
}
