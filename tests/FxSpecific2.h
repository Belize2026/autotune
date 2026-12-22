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
    auto still = [] (double sec) { Buf b (2, (int) (sec * SR)); b.clear(); return b; };
    auto part = [] (const Buf& b, double from, double sec) { Buf o (2, (int) (sec * SR)); for (int c = 0; c < 2; ++c) o.copyFrom (c, 0, b, c, (int) (from * SR), o.getNumSamples()); return o; };
    // A note that is quiet for two seconds, then loud for two. gap() says how far apart they are after the plugin.
    auto steps = [] (double hz = 330) { auto b = sine (4, hz, 0.5f); for (int c = 0; c < 2; ++c) b.applyGain (c, 0, (int) (2 * SR), 0.1f); return b; };
    auto gap = [&] (double hz = 330) { const auto o = r.run (steps (hz)); return rms (o, 3.3, 3.9) - rms (o, 1.3, 1.9); };
    juce::ignoreUnused (steps, gap, part, still, play, cents, hzOf, same, noteFile, dropped, quietBut);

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
        for (auto* q : { "sparkle", "detune", "room", "echo" }) r.set (q, 0);
        r.set ("attack", 2); r.set ("grain", 500); double worst = 0;
        for (int q : { 48, 60, 67, 76 }) { auto o = play (q, 3, 3); float is = 0; o.applyGainRamp (0, (int) (0.5 * SR), 0, 1); worst = std::max (worst, findNote (o, SR, is) ? std::abs (is - q) * 100.0 : 999.0); }
        check (worst < 10, "the cloud plays in tune (" + juce::String (worst, 0) + " cents off at worst)");
        check (rms (play (60, 0.5, 4.0), 3.6, 4.0) < rms (play (60, 4.0, 4.0), 3.6, 4.0) - 6, "it fades after you let go"); Stardust other; check (same (d, other) && other.crate.get()->length() == d.crate.get()->length(), "your sound is saved with the song");
    }
    if (k == "AnythingKeys")
    {
        auto& d = dynamic_cast<AnythingKeys&> (*r.proc.engine); check (dropped (d.crate, noteFile ("anything note.wav", 311.1, 1.2)) && std::abs (d.crate.get()->note - 63.0f) < 0.1f, "it hears that the sound is a D#");
        for (auto* q : { "punch", "twins", "echo", "room" }) r.set (q, 0);
        double worst = 0;
        for (int q : { 48, 60, 67, 76 }) worst = std::max (worst, std::abs (cents (play (q, 0.5, 0.5), hzOf (q), 0.05, 0.45)));
        check (worst < 6, "every key is in tune (" + juce::String (worst, 0) + " cents off at worst)");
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
    if (k == "Doodle")
    {
        auto& d = dynamic_cast<Doodle&> (*r.proc.engine); const auto in = sine (4, 440, 0.4f); for (size_t q = 0; q < 64; ++q) d.line[q] = q < 32 ? 1.0f : 0.0f; r.set ("smooth", 0); r.set ("length", 1);
        auto o = r.run (in); check (std::abs (rms (o, 0.03, 0.22) - rms (in, 0.03, 0.22)) < 0.3 && rms (o, 0.29, 0.47) < -70 && rms (o, 1.03, 1.22) > -15, "the volume follows your line, in time"); r.set ("upside", 1); o = r.run (in); check (rms (o, 0.04, 0.22) < -70 && rms (o, 0.29, 0.47) > -15, "Upside down flips it"); r.set ("upside", 0); r.set ("length", 4); o = r.run (in); check (rms (o, 0.1, 1.9) > -15 && rms (o, 2.1, 3.9) < -70, "2 bars is 2 bars");
        r.set ("length", 3); r.set ("what", 3); o = r.run (in); check (rms (o, 0.1, 0.9, 1) > -20 && o.getRMSLevel (0, (int) (0.2 * SR), 4000) < 0.002f && o.getRMSLevel (1, (int) (1.2 * SR), 4000) < 0.002f, "Left and right moves it across"); for (auto& q : d.line) q = 1.0f; r.set ("what", 0); check (diffDb (in, r.run (in)) < -90, "a full line changes nothing"); d.line[5] = 0.25f; Doodle other; check (same (d, other) && std::abs (other.line[5] - 0.25f) < 0.01f, "your drawing is saved");
    }
    if (k == "FingerPaint")
    {
        auto& f = dynamic_cast<FingerPaint&> (*r.proc.engine); auto in = song (4.0); in.applyGain (0.5f); r.set ("x", 0); r.set ("y", 0); check (diffDb (in, r.run (in)) < -60, "the corner is clean"); r.set ("x", 100); const auto o = r.run (in); check (tone (o, 6000, 1, 3) < tone (in, 6000, 1, 3) - 20, "Water: right is muffled");
        for (int c = 0; c < 8; ++c) { r.set ("colour", (float) c); r.set ("x", 90); r.set ("y", 0); const auto a = r.run (in); r.set ("x", 0); r.set ("y", 90); const auto b = r.run (in); if (! (diffDb (in, a) > -25 && diffDb (in, b) > -25 && diffDb (a, b) > -25)) check (false, juce::String ("both ways work in ") + FingerPaint::info().params[1].choices[(size_t) c]); }
        r.set ("colour", 0); r.set ("y", 0); r.set ("bars", 0); r.set ("loop", 0); r.set ("soft", 0); f.recording = true; r.set ("x", 100); r.run (still (1.0)); r.set ("x", 0); r.run (still (0.98), 512, SR, {}, 2.0); f.recording = false; r.set ("loop", 1); check (f.moveX[20] > 0.9f && f.moveX[100] > 0.9f && f.moveX[150] < 0.1f && f.moveX[240] < 0.1f, "it records your movement"); const auto p = r.run (in); check (tone (p, 6000, 0.1, 0.9) < tone (in, 6000, 0.1, 0.9) - 15 && tone (p, 6000, 2.1, 2.9) < tone (in, 6000, 2.1, 2.9) - 15 && std::abs (tone (p, 6000, 1.2, 1.9) - tone (in, 6000, 1.2, 1.9)) < 2, "and plays it again and again in time"); FingerPaint other; check (same (f, other), "your movement is saved");
    }
    if (k == "SplitPersonality")
    {
        r.set ("all", 0); const auto in = song (3.0), o = r.run (in); bool flat = true; for (double hz : { 60.0, 120.0, 180.0, 300.0, 900.0, 2000.0, 3000.0, 4500.0, 9000.0 }) { const auto a = sine (1.0, hz, 0.3f), b = r.run (a); flat = flat && std::abs (rms (a, 0.4, 0.9) - rms (b, 0.4, 0.9)) < 0.15; } check (flat, "the three parts fit together with no holes"); check (std::abs (rms (in) - rms (o)) < 0.3, "Personality at 0 leaves your sound alone");
        r.set ("all", 100); r.set ("lowfx", 0); r.set ("midfx", 0); r.set ("topfx", 4); r.set ("topamount", 90); const auto low = sine (1.0, 60, 0.3f), top = sine (1.0, 8000, 0.3f); check (std::abs (rms (r.run (low), 0.4, 0.9) - rms (low, 0.4, 0.9)) < 0.2 && tone (r.run (low), 60 * 5, 0.4, 0.9) < -60, "an effect on the top never touches the bass"); check (tone (r.run (top), 8000, 0.4, 0.9) < tone (top, 8000, 0.4, 0.9) - 3, "but it does change the top"); r.set ("lowlevel", -60); check (rms (r.run (low), 0.4, 0.9) < -45, "Low volume can remove the bass");
    }
    if (k == "SwingSet")
    {
        // Straight sixteenth clicks at 120. Where does each one land?
        auto in = still (4); for (int h = 0; h < 32; ++h) for (int c = 0; c < 2; ++c) for (int i = 0; i < 300; ++i) in.setSample (c, (int) (h * 0.125 * SR) + i, 0.7f * std::sin (0.4f * (float) i) * std::exp (-(float) i / 60.0f)); auto starts = [&] (const Buf& b) { std::vector<double> t; int hold = 0; for (int i = 0; i < b.getNumSamples(); ++i) { if (--hold < 0 && std::abs (b.getSample (0, i)) > 0.15f) { t.push_back (i / SR); hold = (int) (0.03 * SR); } } return t; };
        auto offs = [&] (float sw) { r.set ("swing", sw); const auto t = starts (r.run (in)); double worst = 0; if (t.size() != 32) return 99.0; for (size_t h = 0; h < 32; ++h) worst = std::max (worst, std::abs (t[h] - (h * 0.125 + (h & 1 ? 0.0625 * sw / 100.0 : 0.0)))); return worst * 1000; }; const double a = offs (0), b = offs (45), c = offs (66), d = offs (100); check (a < 0.5 && b < 0.5 && c < 0.5 && d < 0.5, "every second hit is late by the right amount, no hit is lost or doubled (" + juce::String (std::max (std::max (a, b), std::max (c, d)), 2) + " ms off)");
        r.set ("swing", 0); check (diffDb (in, r.run (in)) < -80, "Swing 0 changes nothing"); r.set ("swing", 60); r.set ("straight", 200); const auto s = sine (3.0, 50, 0.4f), so = r.run (s); check (std::abs (rms (s, 1, 2.5) - rms (so, 1, 2.5)) < 0.6 && tone (so, 58, 1, 2.8) < tone (so, 50, 1, 2.8) - 25, "Leave bass alone keeps the bass smooth");
    }
    if (k == "RainyDay")
    {
        r.set ("second", 0); r.set ("moves", 0); r.set ("amount", 100); r.set ("tone", 100); juce::String levels; bool ok = true; for (int q = 0; q < 10; ++q) { r.set ("what", (float) q); const auto o = r.run (still (12)); const double x = rms (o, 1, 12); levels << juce::String (x, 0) << " "; ok = ok && finite (o) && x > -32 && x < -12; if (q != 5) writeWavFile (o, SR, outDir.getChildFile ("rainy " + juce::String (q) + ".wav")); } check (ok, "every background is easy to hear, and none is too loud: " + levels);
        r.set ("what", 0); r.head.playing = false; check (rms (r.run (still (1)), 0.5) < -80, "it stops when the song stops"); r.set ("when", 2); check (rms (r.run (still (1)), 0.5) > -40, "unless you want it all the time"); r.head.playing = true; r.set ("when", 1); check (rms (r.run (still (1)), 0.5) < -80, "or only with your sound"); r.set ("when", 0); r.set ("hide", 100); const auto in = sine (2.0, 100, 0.6f); check (tone (r.run (in), 3000, 1, 2) < tone (r.run (still (2)), 3000, 1, 2) - 8, "Hide makes room for your music");
    }
    if (k == "Oops")
    {
        auto& o = dynamic_cast<Oops&> (*r.proc.engine); const auto in = song (12.5); check (diffDb (in, r.run (in)) < -100, "it changes nothing");
        const auto a = o.lastBars (4); const auto t = o.cut (a, false, false); double worst = 0; for (int i = 200; i < t.getNumSamples() - 200; ++i) worst = std::max (worst, (double) std::abs (t.getSample (0, i) - in.getSample (0, (int) (4 * SR) + i))); check (t.getNumSamples() == (int) (8 * SR) && worst < 1e-6, "Last 4 bars is exactly the last 4 whole bars"); const auto p = o.cut (o.sincePlay(), false, false); check (std::abs (p.getNumSamples() - in.getNumSamples()) < 600, "Since play has everything");
        r.head.playing = false; r.run (still (10)); check (std::abs (o.cut (o.lastBars (4), false, false).getSample (0, 5000) - t.getSample (0, 5000)) < 1e-6, "stopping your DAW does not lose it"); check ((double) (o.count.load() - in.getNumSamples()) / SR < 2.6, "it does not remember silence"); r.head.playing = true;
        auto quietIn = still (4.0); for (int c = 0; c < 2; ++c) quietIn.copyFrom (c, (int) SR, sine (1.0, 300, 0.05f), c, 0, (int) SR); r.run (quietIn); const auto tidy = o.cut (o.sincePlay(), true, true); check (std::abs (tidy.getMagnitude (0, tidy.getNumSamples()) - 0.89f) < 0.02f && std::abs (tidy.getNumSamples() / SR - 1.17) < 0.05, "Make it loud and Cut the silence work"); o.hear (o.sincePlay()); r.set ("back", 100); const auto h = r.run (still (2.0)); check (rms (h, 1.1, 1.9) > -32, "Hear it plays it");
        for (int q = 0; q < 11; ++q) r.run (in);
        const auto w = o.whole(); check ((double) (w.to - w.from) / SR > 119 && (double) (w.to - w.from) / SR < 120.1, "it remembers 2 minutes");
    }
    if (k == "SideBySide")
    {
        auto& b = dynamic_cast<SideBySide&> (*r.proc.engine); const auto in = song (6.0); auto ref = song (12.0); { Filter f[2]; for (int c = 0; c < 2; ++c) { f[c].set (SR, 300, 0.7f); for (int i = 0; i < ref.getNumSamples(); ++i) ref.setSample (c, i, 0.3f * (ref.getSample (c, i) - 0.85f * f[c].lowpass (ref.getSample (c, i)))); } } const auto refFile = writeWavFile (ref, SR, outDir.getChildFile ("reference.wav")); check (dropped (*b.crates[0], refFile), "it takes your file"); b.learn (0); r.set ("hear", 0); const auto own = r.run (in); check (diffDb (in, own) < -90, "it changes nothing on your song");
        r.set ("hear", 1); r.run (in); for (int q = 0; q < 2; ++q) r.run (in); const auto theirs = r.run (in); msg::LoudnessMeter m1, m2; m1.prepare (SR); m2.prepare (SR); for (int i = (int) (3 * SR); i < in.getNumSamples(); ++i) { m1.process (in.getSample (0, i), in.getSample (1, i)); m2.process (theirs.getSample (0, i), theirs.getSample (1, i)); } check (diffDb (in, theirs) > -6 && std::abs (m1.integrated - m2.integrated) < 1.6f, "you hear their song, as loud as yours (" + juce::String (m2.integrated - m1.integrated, 1) + " dB)"); check (b.advice (0).contains ("You have more"), "it hears that yours has more bass: " + b.advice (0));
        r.proc.setNonRealtime (true); check (diffDb (in, r.run (in)) < -100, "when you export it is always your song"); r.proc.setNonRealtime (false); r.set ("hear", 2); check (diffDb (in, r.run (in)) < -90, "an empty place plays your song"); SideBySide other; check (same (b, other) && other.crates[0]->get() != nullptr && other.crates[0]->get()->length() == b.crates[0]->get()->length(), "their songs are saved");
        r.set ("hear", 0); r.set ("part", 1); const auto low = r.run (in); r.set ("part", 2); const auto mid = r.run (in); r.set ("part", 3); const auto top = r.run (in); check (tone (low, 60, 1, 5) > tone (mid, 60, 1, 5) + 15 && tone (top, 9000, 1, 5) > tone (mid, 9000, 1, 5) + 10, "Bass, Middle and Top work");
    }
    if (k == "ReadyToUpload")
    {
        auto& u = dynamic_cast<ReadyToUpload&> (*r.proc.engine); auto light = [&] (const char* n) { for (auto& q : u.rows()) if (q.name == n) return q.light; return -1; }; r.set ("safe", 0); auto in = song (8.0); in.applyGain (0.35f); r.run (in); msg::LoudnessMeter m; m.prepare (SR); for (int i = 0; i < in.getNumSamples(); ++i) m.process (in.getSample (0, i), in.getSample (1, i)); check (std::abs (u.shownLoud - m.integrated) < 0.3f, "it measures the loudness"); check (light ("Peaks") == 1 && light ("Broken bits") == 1 && light ("Length") == 2, "a clean short song: good peaks, but short");
        { TruePeak p; float high = 0; for (int i = 0; i < 4000; ++i) { const float x = p.process (0.5f * (float) std::sin (6.283185307 * 0.25 * i + 0.785398)); if (i > 100) high = std::max (high, x); } check (std::abs (high - 0.5f) < 0.01f, "it sees peaks between the samples"); }
        auto hot = song (8.0); for (int c = 0; c < 2; ++c) for (int i = 0; i < hot.getNumSamples(); ++i) hot.setSample (c, i, juce::jlimit (-1.0f, 1.0f, hot.getSample (c, i) * 4)); r.run (hot); check (light ("Peaks") == 3 && light ("Broken bits") >= 2, "a broken song: it tells you"); r.set ("safe", 1); auto o = r.run (hot); check (light ("Peaks") == 1 && o.getMagnitude (0, o.getNumSamples()) < 0.895f, "Safe peaks stays under -1 dB (" + juce::String (u.shownPeak.load(), 2) + ", " + juce::String (db (o.getMagnitude (0, o.getNumSamples())), 2) + ")");
        auto late = still (6.0); for (int c = 0; c < 2; ++c) late.copyFrom (c, (int) (3 * SR), in, c, 0, (int) (3 * SR)); r.run (late); check (light ("Silence at the start") == 2 && std::abs (u.shownSilence - 3.0f) < 0.1f, "it finds silence at the start"); auto flip = in; flip.applyGain (1, 0, flip.getNumSamples(), -1); flip.addFrom (1, 0, in, 1, 0, in.getNumSamples(), 0.15f); r.run (flip); check (light ("On a phone") == 3 && light ("Bass") == 2, "it finds sounds that disappear in mono"); r.set ("push", 6); o = r.run (in); check (u.shownLoud > m.integrated + 4, "Louder is louder");
        r.set ("hearas", 1); r.run (hot); o = r.run (hot); msg::LoudnessMeter s; s.prepare (SR); for (int i = (int) (4 * SR); i < o.getNumSamples(); ++i) s.process (o.getSample (0, i), o.getSample (1, i)); check (std::abs (s.integrated + 14) < 1.5f, "Spotify plays it at -14 (" + juce::String (s.integrated, 1) + ")"); r.proc.setNonRealtime (true); const auto x = r.run (hot); r.set ("hearas", 0); check (diffDb (x, r.run (hot)) < -90, "but never in your export"); r.proc.setNonRealtime (false);
    }
    if (k == "SongMap")
    {
        auto& m = dynamic_cast<SongMap&> (*r.proc.engine); const auto in = sine (12.0, 300, 0.3f); r.set ("drama", 0); check (diffDb (in, r.run (in)) < -80, "Drama at 0 is only a map"); r.set ("drama", 100); r.set ("noise", 0); r.set ("boom", 0); r.set ("rise", 0); r.set ("soft", 0);
        // Hyperpop plan: intro 4, verse 8, build 4, drop at bar 16, beat 64.
        const auto p = m.find (62.5); check (p.bit == 2 && p.next == SongMap::drop && std::abs (p.left - 1.5) < 1e-6 && m.find (64).bit == 3 && m.allBars() == 64, "the map knows where you are"); auto o = r.run (in, 512, SR, {}, 56.0); check (rms (o, 3.55, 3.97) < -50 && rms (o, 3.0, 3.45) > -16 && std::abs (rms (o, 4.02, 4.2) - rms (in, 4.02, 4.2)) < 0.5, "a hole of 1 beat, and the drop is on time"); r.set ("boom", 100); o = r.run (still (6), 512, SR, {}, 56.0); check (rms (o, 3.5, 3.99) < -70 && rms (o, 4.0, 4.3) > -25, "Boom hits on the drop"); r.set ("rise", 100); const auto low = sine (8.0, 60, 0.3f); o = r.run (low, 512, SR, {}, 48.0); check (rms (o, 6, 7) < rms (o, 0.2, 1) - 10, "builds get thin"); r.set ("rise", 0); r.set ("boom", 0); r.set ("noise", 100); o = r.run (still (8), 512, SR, {}, 48.0); check (rms (o, 6.5, 7.4) > rms (o, 1, 2) + 15 && rms (o, 6.5, 7.4) > -45, "Rising wind grows"); o = r.run (in, 512, SR, {}, 240.0); check (rms (o, 7.5, 7.9) < rms (o, 0, 0.5) - 6, "the outro fades");
        m.bits[1].bars = 12; m.count = 7; SongMap other; check (same (m, other) && other.count == 7 && other.bits[1].bars == 12, "your plan is saved"); r.head.playing = false; check (diffDb (in, r.run (in, 512, SR, {}, 60.0)) < -60, "nothing happens when the DAW is stopped"); r.head.playing = true;
    }
    if (k == "BackMeUp")
    {
        auto& b = dynamic_cast<BackMeUp&> (*r.proc.engine); r.set ("me", 100); auto sing = [&] (std::vector<int> notes) { auto o = still (notes.size() * 0.5); double p = 0; for (size_t n = 0; n < notes.size(); ++n) for (int i = 0; i < (int) (0.5 * SR); ++i) { p += hzOf (notes[n]) / SR; const double env = std::min (1.0, std::min (i / 400.0, (0.5 * SR - i) / 400.0)); double x = 0; for (int h = 1; h < 8; ++h) x += std::sin (6.283185307 * p * h) / h; for (int c = 0; c < 2; ++c) o.setSample (c, (int) (n * 0.5 * SR) + i, (float) (0.2 * env * x)); } return o; };
        auto names = [&] (const BackMeUp::Guess& g) { juce::String s; for (int q = 0; q < 4; ++q) s << BackMeUp::chordName (g.key, g.minor, g.degrees[(size_t) q]) << " "; return s.trim(); }; auto learn = [&] (std::vector<int> n) { b.forget = true; b.learning = true; const auto o = r.run (sing (n)); b.learning = false; check (rms (o) < -8 && rms (o) > -30, "the band is quiet while it learns"); return b.think (4); };
        // Melodies made of clear chords: A minor, F, C, G and C, G, A minor, F.
        const auto g1 = learn ({ 69, 72, 76, 72, 65, 69, 72, 69, 67, 72, 76, 72, 67, 71, 74, 71 }); check (g1.ok && names (g1) == "Am F C G", "it finds Am F C G: " + names (g1)); const auto g2 = learn ({ 62, 66, 69, 74, 64, 69, 73, 69, 66, 71, 74, 71, 67, 71, 74, 62 }); check (g2.ok && names (g2) == "D A Bm G", "it finds D A Bm G: " + names (g2)); b.forget = true; b.learning = true; r.run (still (4)); b.learning = false; check (! b.think (4).ok, "with no singing it says so");
        r.set ("key", 9); r.set ("scale", 1); r.set ("beatlike", 5); r.set ("basslike", 3); r.set ("chordslike", 3); r.set ("room", 0); r.set ("bright", 100); static const int fits[4][3] = { { 57, 60, 64 }, { 57, 60, 65 }, { 60, 64, 67 }, { 59, 62, 67 } }; auto o = r.run (still (8)); bool ok = true; for (int q = 0; q < 4; ++q) for (int h = 0; h < 3; ++h) ok = ok && tone (o, hzOf (fits[q][h]), q * 2 + 0.4, q * 2 + 1.9) > -34; check (ok, "it plays Am F C G when you did not sing yet"); r.set ("loop", 0); o = r.run (still (8)); check (tone (o, hzOf (65), 6.4, 7.9) > -34 && tone (o, hzOf (67), 6.4, 7.9) < -45, "a loop of 2 bars starts again after 2 bars"); r.set ("loop", 1);
        r.set ("chordslike", 4); check (rms (r.run (still (4))) < -80, "Nothing is nothing"); r.set ("beatlike", 2); o = r.run (still (4)); for (int q = 1; q < 8; ++q) ok = ok && rms (o, q * 0.5, q * 0.5 + 0.05) > -22; check (ok, "Rave has a kick on every beat"); r.head.playing = false; check (rms (r.run (still (2)), 0.5) < -70, "the band stops when your DAW stops"); r.head.playing = true; b.degrees[2] = 4; BackMeUp other; check (same (b, other) && other.degrees[2] == 4, "your chords are saved"); { bool sweet = true; for (int q = 0; q < 12; ++q) for (int d = 0; d < 7; ++d) for (bool m : { false, true }) sweet = sweet && ! BackMeUp::chordName (q, m, d).contains ("dim"); check (sweet, "no broken chords in any key"); } check (b.midi (valuesOf (r.proc)).getTrack (0)->getNumEvents() == 33, "Drag MIDI has the chords and the bass");
    }
    if (k == "WeightedBlanket")
    {
        for (auto* q : { "warm", "tuck", "match", "bottom" }) r.set (q, 0);
        r.set ("weight", 0); const double free = gap(); r.set ("weight", 70); const double one = gap(); r.set ("kind", 1); const double two = gap(); check (std::abs (free - 20) < 0.3 && one < 15 && two < one - 2, "it holds loud parts down (" + juce::String (free, 1) + ", " + juce::String (one, 1) + ", " + juce::String (two, 1) + " dB apart)");
        // After a loud part it lets go in two steps: some at once, the rest slowly.
        auto in = steps(); for (int c = 0; c < 2; ++c) { in.applyGain (c, 0, (int) (2 * SR), 10.0f); in.applyGain (c, (int) (2 * SR), (int) (2 * SR), 0.1f); } auto back = [&] (float lift) { r.set ("lift", lift); const auto o = r.run (in); return rms (o, 3.7, 3.99) - rms (o, 2.2, 2.35); }; const double a = back (0), b = back (100); check (b > a + 0.5 || rms (r.run (in), 3.7, 3.99) < -27, "a heavy blanket lifts slowly (" + juce::String (a, 1) + " and " + juce::String (b, 1) + " dB)");
    }
    if (k == "Fidget")
    {
        r.set ("match", 0); r.set ("dirt", 0); r.set ("amount", 70); double before = 99; bool ok = true; juce::String all; for (int q = 0; q < 4; ++q) { r.set ("buttons", (float) q); const double g = gap(); ok = ok && g < before - 0.2; before = g; all << juce::String (g, 1) << " "; } check (ok, "bigger buttons hold tighter: " + all);
        r.set ("attack", 0); r.set ("buttons", 3); auto in = steps(); const auto o = r.run (in); check (o.getMagnitude ((int) (2 * SR), 2400) < 2.0f * o.getMagnitude ((int) (3 * SR), 2400), "it grabs a sudden sound at once");
        const auto hold = r.run (in); r.set ("busy", 100); const auto move = r.run (in); double lo = 99, hi = -99; for (double q = 2.05; q < 3.9; q += 0.25) { const double x = rms (move, q, q + 0.2) - rms (hold, q, q + 0.2); lo = std::min (lo, x); hi = std::max (hi, x); } check (hi - lo > 3, "it presses its own buttons in time (" + juce::String (hi - lo, 1) + " dB)");
    }
    if (k == "Routine")
    {
        r.set ("match", 0); r.set ("bottom", 0); r.set ("amount", 80); r.set ("same", 0); auto in = sine (12, 220, 0.06f); for (int q = 0; q < 24; ++q) for (int c = 0; c < 2; ++c) in.applyGain (c, (int) (q * 0.5 * SR), (int) (0.08 * SR), 9.0f);
        auto calm_ = in; for (int c = 0; c < 2; ++c) for (int q = 16; q < 24; ++q) calm_.applyGain (c, (int) (q * 0.5 * SR), (int) (0.08 * SR), 1.0f / 9.0f); auto dip = [&] (const Buf& o) { return rms (o, 10.4, 10.48) - rms (o, 10.09, 10.14); };
        const double live = dip (r.run (calm_)); r.set ("same", 100); const double routine = dip (r.run (calm_)); check (live < 0.5 && routine > 3, "it still moves in the same way when the drums stop (" + juce::String (live, 1) + " and " + juce::String (routine, 1) + " dB)");
        // Calm View.
        const bool was = calm::on(); std::unique_ptr<juce::AudioProcessorEditor> ed (r.proc.createEditor()); ed->setSize (1100, 740); auto shot = [&] { const auto im = ed->createComponentSnapshot (ed->getLocalBounds()); double colour = 0; for (int y = 0; y < im.getHeight(); y += 4) for (int x = 0; x < im.getWidth(); x += 4) { const auto c = im.getPixelAt (x, y); colour += std::max ({ c.getRed(), c.getGreen(), c.getBlue() }) - std::min ({ c.getRed(), c.getGreen(), c.getBlue() }); } return std::make_pair (im, colour); };
        std::function<int (juce::Component&)> knobs = [&] (juce::Component& c) { int n = 0; for (auto* q : c.getChildren()) if (q->isVisible()) n += dynamic_cast<KnobCell*> (q) != nullptr || dynamic_cast<ChoiceCell*> (q) != nullptr || dynamic_cast<ToggleCell*> (q) != nullptr ? 1 : knobs (*q); return n; };
        auto look = [&] (bool on) { calm::apply (on); for (auto* w : calm::windows()) { dynamic_cast<Look&> (w->getLookAndFeel()).refresh(); w->sendLookAndFeelChange(); } }; look (false); const auto loud = shot(); const int many = knobs (*ed); look (true); const auto soft = shot(); const int few = knobs (*ed);
        check (soft.second < 0.5 * loud.second && many == 8 && few == 4, "Calm View has softer colours and " + juce::String (few) + " controls instead of " + juce::String (many)); { auto f = outDir.getChildFile ("calm Routine.png"); f.deleteFile(); juce::FileOutputStream s (f); juce::PNGImageFormat().writeImageToStream (soft.first, s); } look (was);
    }
    if (k == "OldHoodie")
    {
        for (auto* q : { "worn", "loose", "cosy", "match" }) r.set (q, 0);
        r.set ("amount", 0); const auto in = sine (4, 440, 0.3f), plain = r.run (in); check (diffDb (in, plain, r.proc.getLatencySamples()) < -90, "with everything down it changes nothing"); r.set ("amount", 70); check (gap() < 14, "it hugs loud parts (" + juce::String (gap(), 1) + " dB apart)"); r.set ("amount", 0); r.set ("worn", 60); const auto o = r.run (in); check (tone (o, 880, 1, 3) > -60 && tone (o, 1320, 1, 3) > -50, "worn tape adds warm extra tones"); r.set ("worn", 0); r.set ("loose", 100); check (tone (r.run (in), 440, 0.5, 3.5) < tone (in, 440, 0.5, 3.5) - 1.0, "loose threads wobble the note");
    }
    if (k == "BigFeelings")
    {
        for (auto* q : { "much", "match", "bottom", "edge" }) r.set (q, 0);
        auto in = sine (6, 330, 0.3f); for (int q = 0; q < 12; ++q) if (q & 1) for (int c = 0; c < 2; ++c) in.applyGain (c, (int) (q * 0.5 * SR), (int) (0.5 * SR), 0.3f); auto apart = [&] (float f) { r.set ("feel", f); const auto o = r.run (in); return rms (o, 5.2, 5.45) - rms (o, 5.7, 5.95); };
        const double none = apart (0), held = apart (-80), free = apart (80); check (std::abs (none - 10.5) < 0.2 && held < 5 && free > 15, "left holds in, right lets out (" + juce::String (held, 1) + ", " + juce::String (none, 1) + ", " + juce::String (free, 1) + " dB)");
        r.set ("feel", 0); r.set ("much", 100); const auto flat = sine (3, 330, 0.3f); r.set ("colour", 1); const auto w = r.run (flat); r.set ("colour", 2); const auto a = r.run (flat); check (tone (w, 660, 1, 2.9) > tone (a, 660, 1, 2.9) + 15 && tone (a, 990, 1, 2.9) > -40, "Warm and Angry have their own tones");
    }
    if (k == "ParallelPlay")
    {
        const auto in = song (4); r.set ("buddy", 0); check (diffDb (in, r.run (in)) < -120, "with no friend your sound is not touched"); r.neutral(); r.set ("buddy", 80); r.set ("smile", 0); r.set ("dirt", 0); check (gap() < 15, "the friend fills in the quiet parts (" + juce::String (gap(), 1) + " dB apart)"); auto side = [&] (float w) { r.set ("wide", w); auto o = r.run (in); double d = 0, m = 0; for (int i = 0; i < o.getNumSamples(); ++i) { const double x = o.getSample (0, i) - o.getSample (1, i), y = o.getSample (0, i) + o.getSample (1, i); d += x * x; m += y * y; } return 10 * std::log10 (d / m); }; const double a = side (0), b = side (100); check (b > a + 2, "Sits apart makes it wider (" + juce::String (b - a, 1) + " dB)");
    }
    if (k == "EverythingAtOnce")
    {
        r.set ("guard", 0); r.set ("depth", 0); const double free = gap(); r.set ("depth", 100); r.set ("lift", 100); r.set ("hold", 100); const double g = gap(); check (std::abs (free - 20) < 0.5 && g < 8, "quiet and loud become close (" + juce::String (free, 1) + " to " + juce::String (g, 1) + " dB)");
        r.set ("depth", 0); auto flat = [&] (double hz) { const auto in = sine (1.5, hz, 0.2f); return rms (r.run (in), 0.5, 1.4) - rms (in, 0.5, 1.4); }; double worst = 0; for (double hz : { 60, 110, 300, 1000, 2500, 5000, 9000 }) worst = std::max (worst, std::abs (flat (hz))); check (worst < 0.2, "the three parts fit back together (" + juce::String (worst, 2) + " dB)"); r.set ("depth", 80); auto fizz = [&] (float q) { r.set ("guard", q); return tone (r.run (sine (2, 9000, 0.3f)), 9000, 1, 1.9); }; const double raw = fizz (0), safe = fizz (100); check (safe < raw - 4, "Protect my ears softens the top (" + juce::String (raw - safe, 1) + " dB)");
    }
    if (k == "InsideVoice")
    {
        for (auto* q : { "ess", "close", "air", "match", "quiet", "place" }) r.set (q, 0);
        r.set ("control", 80); check (gap() < 14, "every word gets closer in level (" + juce::String (gap(), 1) + " dB apart)"); r.set ("quiet", 100); auto in = sine (4, 330, 0.3f); for (int c = 0; c < 2; ++c) in.applyGain (c, (int) (2 * SR), (int) (2 * SR), 0.01f); const auto o = r.run (in); check (rms (o, 3, 3.9) < rms (in, 3, 3.9) - 20 && rms (o, 0.5, 1.9) > -34, "the room between words goes quiet (" + juce::String (rms (o, 3, 3.9), 1) + ", " + juce::String (rms (in, 3, 3.9), 1) + ", " + juce::String (rms (o, 0.5, 1.9), 1) + " dB)"); r.set ("quiet", 0);
        const auto s = sine (2, 8000, 0.25f); const double a = rms (r.run (s), 1, 1.9); r.set ("ess", 100); check (rms (r.run (s), 1, 1.9) < a - 6, "S sounds get soft"); r.set ("ess", 0); r.set ("control", 0); auto bright = [&] (float p) { r.set ("place", p); return rms (r.run (sine (2, 2700, 0.1f)), 1, 1.9) - rms (r.run (sine (2, 200, 0.1f)), 1, 1.9); }; const double bo = bright (100), bi = bright (-100); check (bo > bi + 6, "outside is brighter than inside (" + juce::String (bo - bi, 1) + " dB)");
    }
    if (k == "Startle")
    {
        auto in = still (4); for (int q = 0; q < 8; ++q) for (int i = 0; i < 20000; ++i) for (int c = 0; c < 2; ++c) in.setSample (c, q * 24000 + 100 + i, 0.25f * (float) (std::sin (0.08 * i) * std::exp (-i / 5000.0) * std::min (1.0, i / 40.0))); r.set ("guard", 0);
        auto head = [&] (const Buf& o) { return rms (o, 2.002, 2.012) - rms (in, 2.002, 2.012); }; auto tail = [&] (const Buf& o) { return rms (o, 2.2, 2.35) - rms (in, 2.2, 2.35); }; r.set ("jump", 0); check (diffDb (in, r.run (in)) < -100, "in the middle it changes nothing"); r.set ("jump", 90); const auto u = r.run (in); r.set ("jump", -90); const auto d = r.run (in); check (head (u) > 4 && head (d) < -4 && std::abs (tail (u)) < 1.5, "the start jumps or goes soft (" + juce::String (head (u), 1) + " and " + juce::String (head (d), 1) + " dB)");
        r.set ("jump", 0); r.set ("body", 100); const double lng = tail (r.run (in)); r.set ("body", -100); const double sht = tail (r.run (in)); check (lng > 4 && sht < -4, "the tail gets longer or shorter (" + juce::String (lng, 1) + " and " + juce::String (sht, 1) + " dB)");
    }
    if (k == "ComfortZone")
    {
        r.set ("strict", 100); r.set ("bottom", 0); r.set ("speed", 80); r.set ("quietest", -20); r.set ("loudest", -12); auto at = [&] (float amp) { const auto o = r.run (sine (3, 330, amp)); return db (o.getMagnitude ((int) (2.5 * SR), 9600)); }; const double q = at (0.02f), m = at (0.16f), l = at (0.9f), z = at (0.0005f); check (std::abs (q + 20) < 2.0 && std::abs (m + 15.9) < 1.0 && std::abs (l + 12) < 2.0, "sounds stay between the lines (" + juce::String (q, 1) + ", " + juce::String (m, 1) + ", " + juce::String (l, 1) + " dB)"); check (std::abs (z + 66) < 1.0, "silence is left alone"); r.set ("quietest", -5); r.set ("loudest", -40); check (finite (r.run (song (1))), "crossed lines are safe");
    }
    if (k == "SafeFood")
    {
        r.set ("match", 0); r.set ("same", 100); r.set ("portion", 0); auto flavour = [&] (float amp) { const auto o = r.run (sine (3, 330, amp)); return tone (o, 990, 1.5, 2.9) - tone (o, 330, 1.5, 2.9); }; const double a = flavour (0.05f), b = flavour (0.4f); check (std::abs (a - b) < 1.0, "quiet and loud sounds taste the same (" + juce::String (std::abs (a - b), 1) + " dB apart)"); r.set ("same", 0); check (std::abs (flavour (0.05f) - flavour (0.4f)) > 5, "and not when that is off");
        r.neutral(); auto level = [&] (float f) { r.set ("amount", f); return rms (r.run (song (4)), 1, 4); }; const double lo = level (5), hi = level (90); check (hi > lo + 2, "more Yum is louder (" + juce::String (hi - lo, 1) + " dB)");
    }
    if (k == "SocialBattery")
    {
        auto& b = dynamic_cast<SocialBattery&> (*r.proc.engine); const auto in = sine (8, 3000, 0.4f); r.set ("wobble", 0); r.set ("dull", 0); r.set ("runs", 70); auto o = r.run (in); check (rms (o, 7, 7.9) < rms (o, 0.1, 0.4) - 8 && b.left() < 0.2f, "loud sounds use up the battery (" + juce::String (rms (o, 7, 7.9) - rms (o, 0.1, 0.4), 1) + " dB)"); auto rest = in; for (int c = 0; c < 2; ++c) rest.applyGain (c, (int) (4 * SR), (int) (3 * SR), 0.0f); r.set ("charge", 90); o = r.run (rest); check (rms (o, 7.02, 7.3) > rms (o, 3.7, 3.95) + 6, "a rest charges it");
        r.set ("charge", 0); r.set ("every", 2); o = r.run (in); check (rms (o, 4.1, 4.3) > rms (o, 3.7, 3.95) + 5, "it is full again every 2 bars"); r.set ("every", 0); r.set ("empty", 1); r.set ("amount", 100); r.set ("runs", 90); check (rms (r.run (in), 5, 7) < -50, "it shuts down when it is empty");
    }
    if (k == "Masking")
    {
        for (auto* q : { "slips", "both", "wild" }) r.set (q, 0);
        r.set ("polish", 90); r.set ("mask", 0); const double tidy = gap(); r.set ("mask", 100); const double raw = gap(); check (tidy < raw - 4 && raw > 18, "the mask makes everything even, and off is free (" + juce::String (tidy, 1) + " and " + juce::String (raw, 1) + " dB apart)");
        const auto in = sine (4, 300, 0.3f); r.set ("wild", 100); r.set ("under", 3); const auto low = r.run (in); r.set ("under", 2); const auto high = r.run (in); check (tone (low, 150, 1, 3.5) > tone (low, 600, 1, 3.5) && tone (high, 600, 1, 3.5) > tone (high, 150, 1, 3.5) + 20, "Monster is an octave down and Sparkly an octave up"); r.set ("mask", 0); r.set ("slips", 80); r.set ("under", 3); r.set ("length", 2); const auto o = r.run (in); double a = 200, b = -200; for (double q = 0.25; q < 3.6; q += 0.5) { const double x = tone (o, 150, q, q + 0.2); a = std::min (a, x); b = std::max (b, x); } check (b > a + 15, "it slips by itself, in time");
    }
    if (k == "Echolalia")
    {
        // One word on a G, then silence.
        auto in = still (5); for (int i = 0; i < (int) (0.45 * SR); ++i) { double x = 0; for (int h = 1; h < 8; ++h) x += std::sin (6.283185307 * 196.0 * h * i / SR) / h; for (int c = 0; c < 2; ++c) in.setSample (c, 9600 + i, (float) (0.25 * x * std::min (1.0, std::min (i, (int) (0.45 * SR) - i) / 500.0))); } r.set ("amount", 100); r.set ("room", 0); r.set ("fade", 0); r.set ("back", 0); r.set ("tune", 0);
        auto o = r.run (in); check (rms (o, 1.0, 4.5) > -40 && std::abs (cents (o, 196, 1, 4.5)) < 12, "it says the word again on the same note (" + juce::String (rms (o, 1.0, 4.5), 1) + " dB)"); check (diffDb (part (in, 0, 0.6), part (o, 0, 0.6)) < -100, "it waits until you stop"); r.set ("fade", 80); check (rms (r.run (in), 3.5, 4.5) < -60, "Slowly forgets makes it stop");
        r.set ("fade", 0); r.set ("tune", 2); r.set ("key", 0); r.set ("scale", 0); o = r.run (in); double in_ = -200, out_ = -200; for (double n : { 55, 57, 59, 60, 62, 64, 65, 67 }) in_ = std::max (in_, tone (o, hzOf ((int) n), 1, 4.5)); for (double n : { 56, 58, 61, 63, 66 }) out_ = std::max (out_, tone (o, hzOf ((int) n), 1, 4.5)); check (in_ > out_ + 6, "the climb stays in the key (" + juce::String (in_ - out_, 1) + " dB)");
    }
    if (k == "Infodump")
    {
        for (auto* q : { "skip", "layers", "pitch" }) r.set (q, 0);
        // A pip on each beat. At twice the speed there are two pips for each beat.
        auto in = still (6); for (int b = 0; b < 12; ++b) for (int i = 0; i < 3600; ++i) for (int c = 0; c < 2; ++c) in.setSample (c, b * 24000 + 200 + i, 0.4f * (float) (std::sin (0.0654498 * i) * std::exp (-i / 900.0))); r.set ("length", 2); r.set ("when", 0); r.set ("speed", 33.3333f); auto count = [&] (const Buf& o, double from, double to) { int n = 0; bool up = false; for (double q = from; q < to; q += 0.01) { const double x = rms (o, q, q + 0.01); if (! up && x > -28) { ++n; up = true; } else if (up && x < -42) up = false; } return n; };
        const auto o = r.run (in); check (count (o, 2.98, 4.97) >= 7 && count (o, 2.98, 4.97) <= 10 && count (in, 2.98, 4.97) == 4, "it talks twice as fast (" + juce::String (count (o, 2.98, 4.97)) + " instead of 4)"); check (tone (o, 500, 3, 5) > tone (o, 1000, 3, 5) + 15, "the note stays the same"); r.set ("pitch", 100); const auto h = r.run (in); check (tone (h, 500, 3, 5) < tone (o, 500, 3, 5) - 6, "Voice goes up lifts it"); r.set ("pitch", 0); r.set ("when", 1); const auto e_ = r.run (in); check (diffDb (part (in, 2.02, 0.95), part (e_, 2.02, 0.95)) < -60, "in between you hear your own sound");
    }
    if (k == "Hyperfocus")
    {
        auto two = sine (4, 300, 0.2f); const auto top = sine (4, 4000, 0.1f); for (int c = 0; c < 2; ++c) two.addFrom (c, 0, top, c, 0, two.getNumSamples()); r.set ("focus", 100); r.set ("rest", 100); r.set ("far", 0); r.set ("glow", 0); r.set ("width", 30); r.set ("place", 4000); auto apart = [&] { const auto o = r.run (two); return tone (o, 4000, 2, 3.8) - tone (o, 300, 2, 3.8); }; const double a = apart(); r.set ("place", 300); const double b = apart(); check (a > 25 && b < -30, "only the thing in the light is left (" + juce::String (a, 1) + " and " + juce::String (b, 1) + " dB)"); r.set ("place", 9000); r.set ("lock", 1); check (apart() < -25, "it finds the loudest by itself"); r.set ("focus", 0); check (diffDb (two, r.run (two)) < -100, "at zero nothing changes");
        r.set ("lock", 0); std::unique_ptr<juce::AudioProcessorEditor> ed (r.proc.createEditor()); check (dynamic_cast<Hyperfocus&> (*r.proc.engine).createExtra (r.proc) != nullptr, "it has a light to drag");
    }
    if (k == "TooManyTabs")
    {
        auto& t = dynamic_cast<TooManyTabs&> (*r.proc.engine); auto in = song (6); in.applyGain (0.5f); r.set ("order", 2); r.set ("lost", 0); r.set ("ping", 0); r.set ("speed", 1); r.set ("strong", 90); const auto o = r.run (in); int clean = 0, other = 0; for (int b = 0; b < 12; ++b) { const bool same_ = diffDb (part (in, b * 0.5 + 0.08, 0.38), part (o, b * 0.5 + 0.08, 0.38)) < -60; if (b & 1) other += ! same_; else clean += same_; } check (clean == 6 && other >= 5, "every second beat is your clean song, the others are not (" + juce::String (clean) + " and " + juce::String (other) + ")");
        t.kinds[3] = AnyEffect::space; Rig z (e); check (same (*r.proc.engine, *z.proc.engine) && dynamic_cast<TooManyTabs&> (*z.proc.engine).kinds[3] == AnyEffect::space, "it remembers what is in each tab"); r.set ("open", 1); check (diffDb (in, r.run (in)) < -60, "with one tab open it is only your song"); r.set ("open", 4); r.set ("ping", 100); check (rms (r.run (still (4)), 0.4, 4) > -50, "pings can be heard");
    }
    if (k == "TimeBlindness")
    {
        using T = TimeBlindness; bool ok = true; for (int kind = 0; kind < 4; ++kind) for (float a : { 0.0f, 0.5f, 1.0f }) for (int bar = 0; bar < 5; ++bar) { double before = 0; for (int q = 0; q <= 1000; ++q) { const double x = std::min (0.999999, q / 1000.0), lag = T::behind (x, a, kind, (juce::uint32) bar); ok = ok && lag > -1e-9 && x - lag >= before - 1e-9; before = x - lag; } ok = ok && T::behind (0.0, a, kind, (juce::uint32) bar) < 1e-6 && T::behind (0.999999, a, kind, (juce::uint32) bar) < 1e-4; } check (ok, "it is always on time when it lands, and time never goes back");
        auto in = song (6); in.applyGain (0.5f); r.set ("amount", 0); check (diffDb (in, r.run (in)) < -100, "at zero nothing changes"); const auto n = sine (6, 440, 0.3f); r.set ("amount", 80); r.set ("note", 0); r.set ("length", 2); const auto a = r.run (n); r.set ("note", 1); const auto b = r.run (n); check (tone (a, 440, 0.5, 5.5) > tone (b, 440, 0.5, 5.5) + 3 && std::abs (cents (a, 440, 0.5, 5.5)) < 6, "notes stay in tune, or bend like a tape");
        auto click = still (6); for (int c = 0; c < 2; ++c) for (int i = 0; i < 300; ++i) click.setSample (c, 96000 * 2 - 24000 + i, 0.5f * (float) std::sin (0.3 * i)); r.set ("note", 1); const auto o = r.run (click); int at = 0; float big = 0; for (int i = 0; i < o.getNumSamples(); ++i) if (std::abs (o.getSample (0, i)) > big) { big = std::abs (o.getSample (0, i)); at = i; } const double late = (at - (96000 * 2 - 24000)) / SR; check (late > 0.1 && late < 0.5, "a sound on beat 4 comes late, but before the next bar (" + juce::String (late, 2) + " s, " + juce::String (rms (o), 1) + " dB, " + juce::String (rms (click), 1) + ")");
    }
    if (k == "SensoryOverload")
    {
        auto in = song (8); in.applyGain (0.4f); r.set ("ringing", 0); r.set ("amount", 90); r.set ("when", 1); const double bar = 4 * 60.0 / r.head.bpm; auto o = r.run (in); auto rise = [&] (const Buf& b) { return rms (b, bar * 1.7, bar * 1.85) - rms (in, bar * 1.7, bar * 1.85); }; const double safe = rise (o); check (rms (o, bar * 1.965, bar * 1.995) < -50 && rms (o, bar * 2.05, bar * 2.3) > -40, "it stops at the end of the bar and starts again"); check (safe < 4.0, "the ear guard keeps it safe (" + juce::String (safe, 1) + " dB louder)"); r.set ("guard", 0); check (rise (r.run (in)) > safe + 2, "and it is much louder without the guard (" + juce::String (rise (r.run (in)), 1) + " dB)");
        r.set ("when", 5); r.set ("by", 0); r.set ("amount", 100); check (diffDb (in, r.run (in), r.proc.getLatencySamples()) < -80, "my own build at zero is just your song"); r.set ("by", 100); check (rms (r.run (in), 1, 7) < -60, "and full is quiet");
    }
    if (k == "SafePlace")
    {
        for (auto* q : { "sharp", "sudden", "warm", "room", "fan", "breath" }) r.set (q, 0);
        r.set ("amount", 100); auto in = song (3); in.applyGain (0.4f); const auto same_ = r.run (in); check (diffDb (in, same_, r.proc.getLatencySamples()) < -60, "with everything down it changes nothing"); r.set ("sharp", 100); auto cut_ = [&] (double hz) { const auto b = sine (3, hz, 0.2f); return rms (r.run (b), 1.5, 2.8) - rms (b, 1.5, 2.8); }; check (cut_ (4400) < -8 && cut_ (400) > -2, "a sharp whistle is turned down, a soft note is not (" + juce::String (cut_ (4400), 1) + " and " + juce::String (cut_ (400), 1) + " dB)");
        r.set ("sharp", 0); r.set ("sudden", 100); auto hit = still (3); const auto tn = sine (3, 300, 0.4f); for (int c = 0; c < 2; ++c) hit.copyFrom (c, (int) SR, tn, c, 0, (int) SR); const auto o = r.run (hit); check (rms (o, 1.004, 1.02) < rms (hit, 1.004, 1.02) - 8 && rms (o, 1.6, 1.9) > rms (hit, 1.6, 1.9) - 2, "a sudden sound starts softly"); r.set ("sudden", 0); r.set ("fan", 100); const double f = rms (r.run (still (4)), 2, 4); check (f > -52 && f < -25, "the fan is soft (" + juce::String (f, 1) + " dB)"); r.head.playing = false; check (rms (r.run (still (4)), 1, 4) < -80, "and it is off when the song stops");
    }
    if (k == "Dopamine")
    {
        r.set ("sparkle", 0); r.set ("rush", 0); r.set ("notes", 100); r.set ("chance", 100); r.set ("chase", 100); r.set ("amount", 100); r.set ("key", 2); r.set ("scale", 0); auto in = still (4); for (int q = 0; q < 6; ++q) for (int i = 0; i < 1200; ++i) for (int c = 0; c < 2; ++c) in.setSample (c, 2400 + q * 24000 + i, 0.5f * (float) (std::sin (0.012 * i) * std::exp (-i / 300.0) * std::min (1.0, i / 20.0))); auto o = r.run (in); auto best = [&] (double from) { int at = 0; double top = -200; for (int m = 70; m < 108; ++m) { const double x = tone (o, hzOf (m), from, from + 0.12); if (x > top) { top = x; at = m; } } return at; }; juce::String all; bool up = true, key = true; int before = 0; for (int q = 0; q < 6; ++q) { const int m = best (0.06 + q * 0.5); all << m << " "; up = up && m > before; key = key && juce::String ("2 4 6 9 11").contains (juce::String (m % 12)); before = m; } check (up && key, "the notes climb up in the key: " + all);
        r.set ("notes", 0); r.set ("sparkle", 100); const auto s = sine (2, 4000, 0.2f); check (tone (r.run (s), 8000, 1, 1.9) > -40, "it makes new shine an octave up");
    }
    if (k == "HappyFlap")
    {
        for (auto* q : { "side", "bend", "bright", "free" }) r.set (q, 0);
        r.set ("amount", 100); r.set ("speed", 2); const auto in = sine (4, 440, 0.3f); auto count = [&] (const Buf& o, double from, double to) { int n = 0; bool up = false; for (double q = from; q < to; q += 0.004) { const double x = rms (o, q, q + 0.004); if (! up && x > -16) { ++n; up = true; } else if (up && x < -24) up = false; } return n; }; const double beat = 60.0 / r.head.bpm; const int n = count (r.run (in), beat * 1.1, beat * 5.1); check (n >= 15 && n <= 17, "sixteen flaps in a bar of 1/16 (" + juce::String (n) + ")"); r.set ("bursts", 1); const auto o = r.run (in); check (diffDb (part (in, beat * 1.2, beat * 1.6), part (o, beat * 1.2 + r.proc.getLatencySamples() / SR, beat * 1.6)) < -40 && count (o, beat * 3.1, beat * 3.95) >= 3, "bursts come on the last beat only");
        r.set ("bursts", 0); r.set ("speed", 0); r.set ("side", 100); const auto w = r.run (in); double a = 0; for (double q = beat; q < beat * 5; q += beat * 0.5) a = std::max (a, std::abs (rms (w, q - 0.03, q + 0.03, 0) - rms (w, q - 0.03, q + 0.03, 1))); check (a > 10, "it goes from side to side (" + juce::String (a, 1) + " dB)");
    }
    if (k == "ThreeAmThoughts")
    {
        // Three seconds of a note, then silence.
        auto in = still (14); const auto s = sine (3, 440, 0.3f); for (int c = 0; c < 2; ++c) in.copyFrom (c, 0, s, c, 0, s.getNumSamples()); for (auto* q : { "slow", "dark", "worry", "far" }) r.set (q, 0); r.set ("amount", 100); r.set ("often", 100); auto o = r.run (in); check (diffDb (part (in, 0.1, 2.8), part (o, 0.1, 2.8)) < -60 && rms (o, 4.5, 14) > -40, "old bits come back in the quiet, and not before (" + juce::String (rms (o, 4.5, 14), 1) + " dB)"); r.set ("slow", 100); o = r.run (in); check (std::max (tone (o, 220, 4, 14), tone (o, 165, 4, 14)) > tone (o, 440, 4, 14) + 10, "slow is an octave deeper"); r.set ("how", 1); o = r.run (in); check (diffDb (part (in, 1.5, 1.4), part (o, 1.5, 1.4)) > -30, "it can think all the time");
    }
    if (k == "ZonedOut")
    {
        r.set ("float", 0); r.set ("bass", 0); r.set ("dull", 100); r.set ("amount", 100); r.set ("time", 1); auto in = still (6); const auto s = sine (3, 5000, 0.3f); for (int c = 0; c < 2; ++c) for (int q = 0; q < 2; ++q) in.copyFrom (c, (int) ((0.2 + 2.9 * q) * SR), s, c, 0, (int) (2.6 * SR)); const auto o = r.run (in); const double a = rms (o, 0.25, 0.4), b = rms (o, 2.5, 2.75), c2 = rms (o, 3.2, 3.3); check (b < a - 15 && c2 > a - 4, "a long note drifts away and a new one is close again (" + juce::String (a, 1) + ", " + juce::String (b, 1) + ", " + juce::String (c2, 1) + " dB)"); r.set ("dull", 0); const auto w = r.run (in); check (rms (w, 5.72, 5.9) > -60, "the dream rings on");
    }
    if (k == "NoEyeContact")
    {
        r.set ("deep", 0); r.set ("behind", 0); r.set ("middle", 0); r.set ("amount", 100); r.set ("move", 1); r.set ("quick", 100); const auto in = sine (6, 900, 0.3f); auto o = r.run (in); const double b = 30.0 / r.head.bpm; int left = 0, right = 0, mid = 0; for (int q = 1; q < 14; ++q) { const double x = rms (o, (q + 0.4) * b, (q + 0.95) * b, 0) - rms (o, (q + 0.4) * b, (q + 0.95) * b, 1); x > 6 ? ++left : x < -6 ? ++right : ++mid; } check (left > 2 && right > 2 && mid == 0, "it looks left and right and never at you (" + juce::String (left) + " left, " + juce::String (right) + " right)"); r.set ("deep", 100); const auto low = sine (3, 50, 0.3f); o = r.run (low); double apart = 0; for (double q = 1; q < 2.8; q += 0.2) apart = std::max (apart, std::abs (rms (o, q, q + 0.2, 0) - rms (o, q, q + 0.2, 1))); check (apart < 1.5, "the bass stays in the middle (" + juce::String (apart, 1) + " dB)"); r.set ("amount", 0); check (diffDb (in, r.run (in)) < -60, "at zero nothing changes");
    }
//NEXT
    for (auto& f : mine) f.deleteFile();
}
