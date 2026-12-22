static void stress (const Entry& e, const juce::File& file)
{
        // Play without stopping while songs load and everything on screen is clicked.
        Rig busy (e, false); auto& b = dynamic_cast<SampleLab&> (*busy.proc.engine); busy.proc.setPlayConfigDetails (0, 2, SR, 256); busy.proc.prepareToPlay (SR, 256);
        busy.set ("play", 1); busy.set ("clonevol", 60); std::atomic<bool> stop { false }, good { true };
        std::thread sound ([&] { double at = 0; int note = 36; while (! stop) { Buf x (2, 256); juce::MidiBuffer m; m.addEvent (juce::MidiMessage::noteOff (1, note), 0); note = 36 + (note - 35) % 40; m.addEvent (juce::MidiMessage::noteOn (1, note, 0.7f), 60); busy.head.ppq = at; at += 256 / SR * 2; busy.proc.processBlock (x, m); if (! finite (x)) good = false; } });
        for (int k = 0; k < 3; ++k)
        {
            if (k == 1) b.loadDemo(); else b.loadFile (file);
            for (int q = 0; q < 60 || (q < 4000 && b.busy()); ++q) { b.setRegion (q * 9000.0 * (q % 7), 1 << (q % 4)); if (q % 25 == 0) b.findMelody (q & 1); if (q % 11 == 0) b.setSpeed (80 + q % 90); busy.set ("chop", (float) (q % 5)); busy.set ("play", (float) (q % 4)); b.audition = q % 16; juce::Thread::sleep (4); if (b.busy() && q > 200) juce::Thread::sleep (10); }
        }
        stop = true; sound.join(); check (good, "nothing breaks while it plays, loads and is clicked at the same time");
}

// Checks that a control does what its description says. One block per plugin.
static void specific (const Entry& e)
{
    const juce::String k (e.key);
    Rig r (e);
    std::cout << "  -- does what it says --" << std::endl;
    auto bare = [&] { r.neutral(); for (auto& p : e.info().params) if (p.choices.empty() && juce::String (p.unit) != "Hz" && juce::String (p.unit) != "ms") r.set (p.id, juce::jlimit (p.minValue, p.maxValue, 0.0f)); };
    juce::ignoreUnused (bare);

    if (k == "RaveGate")
    {
        r.set ("pattern", 1); r.set ("smooth", 0); r.set ("bite", 0); r.set ("length", 100);
        const auto o = r.run (sine (3.0, 1000, 0.3f));
        // Off beat pattern: silent for the first two 1/16 steps of a beat, open for the next two.
        check (rms (o, 1.02, 1.23) < -45.0 && rms (o, 1.27, 1.48) > -18.0, "Off beat plays between the beats only");
        r.set ("swing", 100); r.set ("pattern", 0); r.set ("length", 50);
        const auto s = r.run (sine (3.0, 1000, 0.3f));
        check (rms (s, 1.0 + 0.128, 1.0 + 0.160) < -40.0 && rms (s, 1.0 + 0.172, 1.0 + 0.19) > -20.0, "Swing makes the second step late");
    }
    if (k == "TimeWarp")
    {
        auto toneAt = [&] (int mode, double hz) { r.neutral(); r.set ("mode", (float) mode); r.set ("length", 2); r.set ("crush", 0); return tone (r.run (sine (6.0, 1000, 0.3f)), hz, 4.2, 5.7); };
        check (toneAt (0, 500) > -14.0 && toneAt (0, 1000) < -40.0, "Half speed plays an octave lower");
        check (toneAt (5, 2000) > -14.0, "Double speed plays an octave higher");
        r.neutral(); r.set ("mode", 1); r.set ("smooth", 0);
        Buf ramp (2, (int) (6 * SR)); for (int c = 0; c < 2; ++c) for (int i = 0; i < ramp.getNumSamples(); ++i) ramp.setSample (c, i, (float) (std::fmod (i / SR, 2.0) * 0.4) * (float) std::sin (0.13 * i));
        const auto b = r.run (ramp);
        check (rms (b, 4.1, 4.4) > rms (b, 5.6, 5.9) + 8.0, "Backwards: a sound that grows now shrinks");
        r.neutral(); r.set ("mode", 2); r.set ("when", 1); r.set ("length", 4);
        const auto t = r.run (sine (6.0, 1000, 0.3f));
        check (diffDb (sine (1.4, 1000, 0.3f), t) < -60.0 && rms (t, 1.96, 1.99) < -40.0, "Tape stop only touches the last beat of the bar");
    }
    if (k == "PumpIt")
    {
        const auto o = r.run (sine (3.0, 300, 0.3f));
        check (rms (o, 1.005, 1.03) < rms (o, 1.4, 1.49) - 8.0, "dips on the beat and comes back");
        r.set ("where", 1); const auto low = r.run (sine (3.0, 3000, 0.3f));
        check (std::abs (rms (low, 1.0, 1.05) - rms (low, 1.4, 1.49)) < 0.5, "Only the low end leaves the top alone");
    }
    if (k == "NightcoreMachine")
    {
        r.set ("sparkle", 0);
        for (float st : { -12.0f, -3.0f, 4.0f, 7.0f, 12.0f })
        {
            r.set ("pitch", st);
            const double want = 440.0 * std::pow (2.0, st / 12.0);
            const auto o = r.run (sine (3.0, 440, 0.3f));
            const double at = tone (o, want, 1.0, 2.8), near = std::max (tone (o, want * 1.012, 1.0, 2.8), tone (o, want / 1.012, 1.0, 2.8));
            check (std::abs (at - db (0.3)) < 1.5 && near < at - 20.0, "Pitch " + juce::String ((int) st) + ": 440 Hz becomes " + juce::String (want, 1) + " Hz at " + juce::String (at - db (0.3), 1) + " dB");
        }
        r.set ("pitch", 4); r.set ("sparkle", 0);
        Buf chord = sine (3.0, 261.6, 0.15f); for (double hz : { 329.6, 392.0 }) { const auto s = sine (3.0, hz, 0.15f); for (int c = 0; c < 2; ++c) chord.addFrom (c, 0, s, c, 0, s.getNumSamples()); }
        const auto o = r.run (chord); const double q = std::pow (2.0, 4.0 / 12.0);
        double worst = 0.0; for (double hz : { 261.6, 329.6, 392.0 }) worst = std::max (worst, std::abs (tone (o, hz * q, 1.0, 2.8) - db (0.15)));
        check (worst < 2.0, "a chord moves as a chord (each note within " + juce::String (worst, 1) + " dB)");
    }
    if (k == "RoomCleaner")
    {
        // Talking-like bursts over steady noise.
        const auto hiss = noiseBuf (8.0, 0.02f); Buf voice (2, hiss.getNumSamples()); voice.clear();
        for (int i = 0; i < voice.getNumSamples(); ++i) { const double t = i / SR, g = std::fmod (t, 1.0) < 0.55 ? 1.0 : 0.0; float v = 0; for (int h = 1; h < 9; ++h) v += (float) std::sin (6.283185 * 180 * h * t) / (float) h; for (int c = 0; c < 2; ++c) voice.setSample (c, i, v * 0.12f * (float) g); }
        Buf in = voice; for (int c = 0; c < 2; ++c) in.addFrom (c, 0, hiss, c, 0, hiss.getNumSamples());
        r.set ("amount", 100); r.set ("hiss", 100); r.set ("echo", 0); r.set ("ess", 0); r.set ("boxy", 0); r.set ("warmth", 0); r.set ("hum", 0); r.set ("rumble", 0);
        const auto o = r.run (in); const double lat = r.proc.getLatencySamples() / SR;
        const double before = rms (in, 6.65, 6.95), after = rms (o, 6.65 + lat, 6.95 + lat), body = rms (o, 6.1 + lat, 6.5 + lat) - rms (in, 6.1, 6.5);
        check (after < before - 15.0 && std::abs (body) < 1.5, "Noise in the gaps drops " + juce::String (before - after, 0) + " dB, the voice changes " + juce::String (body, 1) + " dB");
        r.neutral(); r.set ("hiss", 0); r.set ("echo", 0); r.set ("amount", 100);
        const auto hum = r.run (sine (4.0, 50, 0.1f));
        check (rms (hum, 2.0, 3.9) < -40.0, "Hum at 50 Hz is removed");
        // A burst with a room tail.
        juce::Reverb rev; rev.setSampleRate (SR); juce::Reverb::Parameters rp; rp.roomSize = 0.7f; rp.wetLevel = 0.25f; rp.dryLevel = 0.5f; rev.setParameters (rp);
        Buf wet = voice; rev.processStereo (wet.getWritePointer (0), wet.getWritePointer (1), wet.getNumSamples());
        r.set ("echo", 100); r.set ("ess", 0); r.set ("boxy", 0); r.set ("warmth", 0); r.set ("hum", 0); r.set ("rumble", 0);
        const auto d = r.run (wet);
        const double tail = rms (d, 6.62 + lat, 6.95 + lat) - rms (wet, 6.62, 6.95), words = rms (d, 6.1 + lat, 6.5 + lat) - rms (wet, 6.1, 6.5);
        check (tail < words - 5.0 && words > -4.0, "Room echo: tails drop " + juce::String (-tail, 0) + " dB, words only " + juce::String (-words, 1) + " dB");
    }
    if (k == "OldInternet")
    {
        r.set ("machine", 0); r.set ("noise", 0); r.set ("wobble", 0); r.set ("squash", 0);
        const auto o = r.run (noiseBuf (3.0, 0.2f));
        check (tone (o, 100, 1, 2.9) < tone (o, 1500, 1, 2.9) - 20.0, "a phone has no bass");
    }
    if (k == "BigStack")
    {
        const auto in = sine (4.0, 330, 0.2f);
        r.set ("up", 100); const auto o = r.run (in);
        double up = -200; for (double hz = 655; hz < 665; hz += 0.25) up = std::max (up, tone (o, hz, 1.0, 3.9));
        check (up > -35.0 && rms (o, 1.0, 3.9) > rms (in) - 3.0, "Octave up adds 660 Hz on 330 Hz");
        float side = 0; for (int i = (int) SR; i < o.getNumSamples(); ++i) side = std::max (side, std::abs (o.getSample (0, i) - o.getSample (1, i)));
        check (side > 0.03f, "a mono sound becomes wide");
    }
    if (k == "HardKick")
    {
        Buf kick (2, (int) (2 * SR)); kick.clear(); double p = 0;
        for (int i = 0; i < kick.getNumSamples(); ++i) { const double t = std::fmod (i / SR, 0.5); if (t < 1 / SR) p = 0; p += (50 + 220 * std::exp (-t * 35)) / SR; const float v = 0.6f * (float) (std::sin (6.283185 * p) * std::exp (-t * 9)); kick.setSample (0, i, v); kick.setSample (1, i, v); }
        writeWav (kick, "HardKick 0 original kick");
        r.set ("tail", 0); const double a = rms (r.run (kick), 1.3, 1.48); r.set ("tail", 100); const double b = rms (r.run (kick), 1.3, 1.48);
        check (b > a + 5.0, "Tail makes the end of the kick " + juce::String (b - a, 0) + " dB louder");
        for (int i = 0; i < 6; ++i) { r.proc.setCurrentProgram (i); writeWav (r.run (kick), "HardKick on a kick " + r.proc.getProgramName (i)); }
    }
    if (k == "DreamVerb")
    {
        Buf hit (2, (int) (8 * SR)); hit.clear(); const auto nb = noiseBuf (0.05, 0.4f); for (int c = 0; c < 2; ++c) hit.copyFrom (c, 0, nb, c, 0, nb.getNumSamples());
        r.set ("amount", 100); r.set ("shimmer", 0); r.set ("duck", 0); r.set ("tone", 100); r.set ("drift", 0);
        for (float len : { 1000.0f, 3000.0f })
        {
            r.set ("length", len); const auto o = r.run (hit); const double sec = len / 1000.0;
            const double fall = rms (o, 0.2, 0.2 + sec * 0.1) - rms (o, 0.2 + sec * 0.5, 0.2 + sec * 0.6);
            check (std::abs (fall - 30.0) < 6.0, "Length " + juce::String (sec, 0) + " s falls " + juce::String (fall, 0) + " dB in half of it (should be 30)");
        }
        r.neutral(); r.set ("freeze", 0); r.set ("length", 20000); r.set ("shimmer", 100); r.set ("amount", 100);
        const auto o = r.run (song (12.0)); check (rms (o, 10, 12) < rms (o, 3, 5) + 6.0, "Shimmer at full does not run away");
    }
    if (k == "EchoIdol")
    {
        Buf hit (2, (int) (3 * SR)); hit.clear(); const auto burst = sine (0.05, 700, 0.5f); for (int c = 0; c < 2; ++c) hit.copyFrom (c, 0, burst, c, 0, burst.getNumSamples());
        r.set ("amount", 100); r.set ("time", 2); r.set ("sides", 0); r.set ("duck", 0); r.set ("repeats", 60); r.set ("wobble", 0);
        const auto o = r.run (hit);
        check (rms (o, 0.5, 0.55) > -22.0 && rms (o, 0.3, 0.48) < -50.0 && rms (o, 1.0, 1.05) > -30.0, "echoes land on every beat");
        r.set ("climb", 12); const auto c = r.run (hit);
        check (tone (c, 1400, 0.47, 0.58) > tone (c, 700, 0.47, 0.58) + 6.0, "Climb 12 makes the first echo an octave higher");
        r.neutral(); r.set ("repeats", 100); r.set ("amount", 100); const auto z = r.run (song (12.0)); check (rms (z, 10, 12) < 0.0, "endless repeats stay under control");
    }
    if (k == "ChordGhost")
    {
        r.set ("key", 9); r.set ("chord", 0); r.set ("ring", 3000); r.set ("octave", 2); r.set ("amount", 100);
        const auto o = r.run (noiseBuf (5.0, 0.1f));
        auto near = [&] (double hz) { double m = -200; for (double d = -0.006; d <= 0.006; d += 0.0005) m = std::max (m, tone (o, hz * (1 + d), 1.0, 4.9)); return m; };
        const double root = near (220.0), third = near (261.6), fifth = near (329.6), wrong = std::max (near (233.1), near (277.2));
        check (std::min ({ root, third, fifth }) > wrong + 10.0, "noise turns into A, C and E (" + juce::String (std::min ({ root, third, fifth }) - wrong, 0) + " dB above other notes)");
    }
    if (k == "WideEyes")
    {
        const auto in = song (3.0); r.set ("amount", 80); r.set ("make", 100); const auto o = r.run (in);
        Buf a (1, in.getNumSamples()), b (1, in.getNumSamples()); for (int i = 0; i < in.getNumSamples(); ++i) { a.setSample (0, i, in.getSample (0, i) + in.getSample (1, i)); b.setSample (0, i, o.getSample (0, i) + o.getSample (1, i)); }
        check (std::abs (rms (a) - rms (b)) < 0.3, "the mono sound keeps its level (" + juce::String (rms (b) - rms (a), 2) + " dB)");
        r.neutral(); r.set ("amount", -100); const auto m = r.run (in); double d = 0; for (int i = 0; i < m.getNumSamples(); ++i) d = std::max (d, (double) std::abs (m.getSample (0, i) - m.getSample (1, i)));
        check (d < 1.0e-4, "Width fully left is mono");
    }
    if (k == "DrumEnhancer")
    {
        r.set ("boom", 100); r.set ("amount", 100); r.set ("crunch", 0); r.set ("clip", 0); r.set ("boomHz", 60); const auto o = r.run (song (4.0)); r.set ("boom", 0); auto p = r.run (song (4.0));
        for (int c = 0; c < 2; ++c) p.addFrom (c, 0, o, c, 0, p.getNumSamples(), -1.0f);
        check (rms (p) > -24.0 && tone (p, 60, 1.08, 1.4) > tone (p, 120, 1.08, 1.4) + 12.0, "Boom adds its note under the kick (" + juce::String (rms (p), 0) + " dB, " + juce::String (tone (p, 60, 1.08, 1.4), 0) + ", " + juce::String (tone (p, 120, 1.08, 1.4), 0) + ")");
    }
    if (k == "Maxxer")
    {
        r.set ("amount", 100); r.set ("loud", 0); r.set ("drive", 0);
        const double loud = rms (r.run (sine (3.0, 700, 0.5f)), 1, 2.9), quiet = rms (r.run (sine (3.0, 700, 0.01f)), 1, 2.9);
        check (loud - quiet < 20.0, "34 dB between loud and quiet becomes " + juce::String (loud - quiet, 0) + " dB");
        r.proc.setCurrentProgram (1); check (r.run (song (3.0)).getMagnitude (0, (int) (3 * SR)) < 0.95f, "the limiter holds");
        r.neutral(); r.set ("amount", 0); r.set ("loud", 0); r.set ("drive", 0);
        double worst = 0; for (double hz : { 40.0, 120.0, 500.0, 2500.0, 9000.0 }) worst = std::max (worst, std::abs (tone (r.run (sine (1.5, hz, 0.1f)), hz, 0.5, 1.4) + 20.0));
        check (worst < 0.4, "the three bands add back up flat (within " + juce::String (worst, 2) + " dB)");
    }
    if (k == "Dizzy")
    {
        // Rising: a shifted copy sits above the note.
        r.set ("kind", 2); r.set ("amount", 100); r.set ("feedback", 0); r.set ("speed", 100); r.set ("depth", 100);
        const auto o = r.run (sine (4.0, 1000, 0.3f)); const double hz = 0.04 * 150.0 * 2.0;
        check (tone (o, 1000 + hz, 1, 3.9) > tone (o, 1000 - hz, 1, 3.9) + 20.0, "Rises for ever really only goes up (" + juce::String (tone (o, 1000 + hz, 1, 3.9), 0) + " and " + juce::String (tone (o, 1000 - hz, 1, 3.9), 0) + " dB)");
    }
    if (k == "MixBuddy")
    {
        auto& mb = dynamic_cast<MixBuddy&> (*r.proc.engine);
        const auto s1 = sine (6.0, 997, (float) std::pow (10.0, -23.0 / 20.0)); r.run (s1);
        check (std::abs (mb.loudness.load() + 23.0f) < 0.1f, "a -23 dB test tone reads " + juce::String (mb.loudness.load(), 1) + " LUFS");
        check (diffDb (s1, r.run (s1)) < -120.0, "it does not change your sound");
        Buf bassy = song (6.0); const auto extra = sine (6.0, 63, 0.7f); for (int c = 0; c < 2; ++c) bassy.addFrom (c, 0, extra, c, 0, extra.getNumSamples());
        r.run (bassy); juce::String all; for (auto& t : mb.tips (-8.0f, 1)) { all << t.text << " | "; } std::cout << "        " << all << std::endl;
        check (all.contains ("Too much bass"), "too much bass is noticed"); check (all.contains ("clipping"), "clipping is noticed");
        r.run (song (6.0));
        { std::unique_ptr<juce::AudioProcessorEditor> ed (r.proc.createEditorAndMakeActive()); check (ed != nullptr, "the window opens"); } snapshots (r);
    }
    if (k == "IdolSynth")
    {
        juce::MidiBuffer a4; a4.addEvent (juce::MidiMessage::noteOn (1, 69, 0.8f), 100); a4.addEvent (juce::MidiMessage::noteOff (1, 69), (int) (1.5 * SR));
        for (int s = 0; s < 8; ++s)
        {
            r.neutral(); r.set ("sound", (float) s); r.set ("detune", 0); r.set ("space", 0); r.set ("echo", 0); r.set ("noise", 0); r.set ("sustain", 100);
            const auto o = r.run (Buf (2, (int) (3 * SR)), 512, SR, a4);
            double at = -200, off = -200; for (double hz = 436; hz <= 444; hz += 0.5) at = std::max (at, tone (o, hz, 0.3, 1.4)); for (double hz : { 415.3, 466.2 }) off = std::max (off, tone (o, hz, 0.3, 1.4));
            check (at > -40.0 && at > off + 15.0 && rms (o, 2.6, 2.95) < -60.0, e.info().params[1].choices[(size_t) s] + juce::String (" plays the right note (") + juce::String (at, 0) + " dB) and stops after");
        }
        // High notes must not make false notes below them.
        r.neutral(); for (const char* z : { "detune", "space", "echo", "noise", "wide" }) r.set (z, 0); r.set ("cutoff", 16000);
        juce::MidiBuffer hi; hi.addEvent (juce::MidiMessage::noteOn (1, 96, 0.8f), 0);
        const auto h = r.run (Buf (2, (int) (2 * SR)), 512, SR, hi); double junk = -200; for (double hz = 150; hz < 1950; hz += 61) junk = std::max (junk, tone (h, hz, 0.5, 1.9));
        check (junk < tone (h, 2093, 0.5, 1.9) - 40.0, "a high saw stays clean (" + juce::String (tone (h, 2093, 0.5, 1.9) - junk, 0) + " dB)");
        r.neutral(); r.set ("arp", 1); r.set ("arprate", 2); r.set ("space", 0); r.set ("echo", 0); r.set ("release", 20);
        juce::MidiBuffer ch; for (int n : { 60, 64, 67 }) ch.addEvent (juce::MidiMessage::noteOn (1, n, 0.8f), 0);
        const auto ar = r.run (Buf (2, (int) (2 * SR)), 512, SR, ch);
        check (tone (ar, 261.6, 1.125 - 0.75 + 0.01, 1.125 - 0.75 + 0.11) > tone (ar, 392.0, 0.385, 0.485) + 6.0 && tone (ar, 329.6, 0.51, 0.61) > tone (ar, 261.6, 0.51, 0.61) + 6.0, "the arp plays C, then E");
    }
    if (k == "DrumLab")
    {
        r.set ("beat", 3); r.set ("room", 0); r.set ("rolls", 0); for (int d = 1; d < 8; ++d) r.set ("vol" + juce::String (d), 0);
        const auto o = r.run (Buf (2, (int) (4 * SR)));
        bool each = true; for (int b = 1; b < 8; ++b) each = each && rms (o, b * 0.5 + 0.002, b * 0.5 + 0.05) > rms (o, b * 0.5 - 0.06, b * 0.5 - 0.005) + 12.0;
        check (each, "House has a kick on every beat");
        for (int d = 0; d < 8; ++d)
        {
            r.neutral(); r.set ("play", 2); r.set ("room", 0);
            juce::MidiBuffer one; one.addEvent (juce::MidiMessage::noteOn (1, DrumLab::noteFor (d), 1.0f), 4800);
            const auto h = r.run (Buf (2, (int) (2 * SR)), 512, SR, one); writeWav (h, juce::String ("Drum Lab single ") + DrumLab::drumName (d));
            const float pk = h.getMagnitude (0, h.getNumSamples());
            check (pk > 0.12f && pk < 1.0f && rms (h, 0, 0.09) < -80.0, juce::String (DrumLab::drumName (d)) + " plays on its own note, peak " + juce::String (db (pk), 1) + " dB");
        }
        auto& lab = dynamic_cast<DrumLab&> (*r.proc.engine); auto m = lab.midi (3, valuesOf (r.proc)); int kicks = 0; for (auto* ev : *m.getTrack (0)) if (ev->message.isNoteOn() && ev->message.getNoteNumber() == 36) ++kicks;
        check (kicks == 4, "the MIDI file has the four kicks");
        lab.own[5] = 2; lab.own[127] = 1; juce::MemoryBlock mb; r.proc.getStateInformation (mb); Rig q (e); q.proc.setStateInformation (mb.getData(), (int) mb.getSize());
        auto& lab2 = dynamic_cast<DrumLab&> (*q.proc.engine); check (lab2.own[5] == 2 && lab2.own[127] == 1 && lab2.own[6] == 0, "your own beat comes back after saving");
        DrumLab copy; auto v = valuesOf (r.proc); v[DrumLab::play] = 1.0f; const auto w = renderEngine (copy, v, 150.0, 16.0); check (w.getNumSamples() == (int) (6.4 * 48000) && w.getMagnitude (0, w.getNumSamples()) > 0.3f, "the audio you drag out is exactly 4 bars");
    }
    if (k == "DropMaker")
    {
        r.set ("when", 1); r.set ("bars", 2); r.set ("space", 0); const auto o = r.run (Buf (2, (int) (9 * SR)));
        check (rms (o, 1, 5.9) < -70.0 && rms (o, 7.4, 7.9) > rms (o, 6.05, 6.3) + 4.0 && rms (o, 8.05, 8.5) < -70.0, "the riser grows and stops exactly on the drop");
        for (int s = 0; s < 10; ++s) { r.neutral(); r.set ("kind", (float) s); r.set ("bars", 3); juce::MidiBuffer key; key.addEvent (juce::MidiMessage::noteOn (1, 60, 0.9f), 0); const auto h = r.run (Buf (2, (int) (5 * SR)), 512, SR, key); writeWav (h, "Drop Maker " + juce::String (s + 1) + " " + e.info().params[1].choices[(size_t) s]); check (rms (h, 0, 4) > -35.0, juce::String (e.info().params[1].choices[(size_t) s]) + " makes a sound (" + juce::String (rms (h, 0, 4), 0) + " dB)"); }
    }
    if (k == "HookMachine")
    {
        auto v = valuesOf (r.proc); int wrong = 0, strongOff = 0, strongAll = 0, few = 0, many = 0; std::set<juce::String> tunes; double catchy = 0;
        for (int seed = 0; seed < 600; ++seed)
        {
            v[HookMachine::scale] = (float) (seed % 5); v[HookMachine::mood] = (float) (seed % 6); v[HookMachine::bars] = (float) (seed % 3); v[HookMachine::key] = (float) (seed % 12); v[HookMachine::busy] = (float) (seed % 101); v[HookMachine::jumps] = (float) (seed * 7 % 101); v[HookMachine::repeat] = (float) (seed * 13 % 101);
            HookMachine::Song s; HookMachine::write (s, v.data(), (juce::uint32) seed, (juce::uint32) seed * 3u + 1u);
            const auto& sc = HookMachine::scales()[(size_t) (seed % 5)]; juce::String tune; int melody = 0;
            for (int i = 0; i < s.count; ++i)
            {
                const auto& n = s.notes[(size_t) i]; const int deg = ((n.pitch - seed % 12) % 12 + 12) % 12;
                if (std::find (sc.begin(), sc.end(), deg) == sc.end() || n.start < 0 || n.start + n.length > s.beats + 0.01f || n.pitch < 24 || n.pitch > 100) ++wrong;
                if (n.part == HookMachine::Melody)
                {
                    ++melody; tune << n.pitch << "." << n.start << " ";
                    if (std::fmod (n.start, 1.0f) < 0.001f) { ++strongAll; bool in = false; for (int j = 0; j < s.count; ++j) { const auto& c = s.notes[(size_t) j]; if (c.part == HookMachine::Chords && (int) (c.start / (s.beats < 8.5f ? 2.0f : 4.0f)) == (int) (n.start / (s.beats < 8.5f ? 2.0f : 4.0f)) && (c.pitch - n.pitch) % 12 == 0) in = true; } if (! in) ++strongOff; }
                }
            }
            if (melody < (int) s.beats / 4 * 2)
                ++few;
            if (s.count >= 512)
                ++many;
            tunes.insert (tune);
        }
        juce::ignoreUnused (catchy);
        check (wrong == 0, "600 ideas: every note is in the key and inside the loop (" + juce::String (wrong) + " wrong)");
        check (strongOff == 0, "the melody lands on chord notes on the beat (" + juce::String (strongOff) + " of " + juce::String (strongAll) + " miss)");
        check (few == 0 && many == 0, "never empty and never too full"); check (tunes.size() > 590, juce::String ((int) tunes.size()) + " of 600 are different");
        auto& hm = dynamic_cast<HookMachine&> (*r.proc.engine); auto m = hm.midi (valuesOf (r.proc)); check (m.getNumTracks() == 3, "MIDI has a track for each part");
        r.set ("play", 2); juce::MidiBuffer none; check (rms (r.run (Buf (2, (int) SR))) < -80.0, "silent until you hold a key, when set that way");
        r.neutral(); r.set ("play", 1); r.head.bpm = 140; writeWav (r.run (Buf (2, (int) (14 * SR))), "Hook Machine long example");
    }
    if (k == "SampleLab")
    {
        // Speed and beat finding, on beats where the answer is known.
        int right = 0, close = 0, tries = 0; double worst = 0.0;
        for (double bpm : { 86.0, 100.0, 128.0, 140.0, 155.0, 172.0, 133.7 })
            for (int beat : { 0, 3, 5 })
            {
                DrumLab d; std::vector<float> v; for (auto& p : DrumLab::info().params) v.push_back (p.defaultValue);
                v[DrumLab::play] = 1.0f; v[DrumLab::beat] = (float) beat;
                const auto loop = renderEngine (d, v, bpm, 48.0, 44100.0);
                Buf late (2, loop.getNumSamples() + 11025); late.clear(); for (int c = 0; c < 2; ++c) late.copyFrom (c, 11025, loop, c, 0, loop.getNumSamples());
                const auto f = lab::findFacts (late); double q = f.bpm / bpm; ++tries;
                if (std::abs (q - 1.0) < 0.0015) ++right;
                const bool ok = std::abs (q - 1.0) < 0.0015 || std::abs (q - 2.0) < 0.003 || std::abs (q - 0.5) < 0.001; if (ok) ++close;
                const double off = f.firstBeat - 0.25, beats = off * bpm / 60.0 * 2.0; if (ok) worst = std::max (worst, std::abs (beats - std::round (beats)) * 30.0 / bpm);
                if (! ok) std::cout << "        " << bpm << " came out as " << f.bpm << " with beat " << beat << std::endl;
            }
        check (close >= tries - 1 && right >= tries * 2 / 3, "speed found: " + juce::String (right) + " of " + juce::String (tries) + " exact, " + juce::String (close - right) + " at half or double"); check (worst < 0.012, "beats line up within " + juce::String (worst * 1000.0, 1) + " ms");
        int keys = 0; for (int key = 0; key < 12; ++key) for (int minor = 0; minor < 2; ++minor)
        {
            HookMachine h; h.presetChosen (key); std::vector<float> v; for (auto& p : HookMachine::info().params) v.push_back (p.defaultValue);
            v[HookMachine::play] = 1; v[HookMachine::bars] = 0; v[HookMachine::key] = (float) key; v[HookMachine::scale] = minor ? 0.0f : 1.0f; const auto b = renderEngine (h, v, 140.0, 8.0, 44100.0);
            int gotKey = 0; bool gotMinor = false; lab::findKey (b, gotKey, gotMinor); lab::SongFacts f; f.key = gotKey; f.minor = gotMinor; if (SampleLab::keyShift (f, key + (minor ? 12 : 0)) == 0) ++keys;
        }
        check (keys >= 17, "key found (or its twin with the same notes) for " + juce::String (keys) + " of 24 short tunes");

        auto& sl = dynamic_cast<SampleLab&> (*r.proc.engine);
        r.head.bpm = 140.0; r.set ("play", 2); const auto plain = r.run (Buf (2, (int) (6 * SR))); r.set ("matchspeed", 0);
        check (diffDb (plain, r.run (Buf (2, (int) (6 * SR)))) < -60.0, "at its own speed nothing is stretched");

        // A song with a known note and clicks, through the whole path: file, speed, key, split, cache.
        Buf made (2, (int) (16 * SR)); double ph = 0; juce::Random rng (3);
        for (int i = 0; i < made.getNumSamples(); ++i) { const double t = i / SR, in = std::fmod (t, 0.6); ph += (50 + 160 * std::exp (-in * 40)) / SR; if (in < 1 / SR) ph = 0; const float v = 0.5f * (float) (std::sin (6.283185 * ph) * std::exp (-in * 14)) + (float) std::exp (-in * 200) * 0.3f * (rng.nextFloat() - 0.5f) + 0.12f * (float) (std::sin (6.283185 * 440 * t) + 0.5 * std::sin (6.283185 * 880 * t) + 0.3 * std::sin (6.283185 * 1320 * t)); made.setSample (0, i, v); made.setSample (1, i, v); }
        writeWav (made, "Sample Lab test song"); const auto file = outDir.getChildFile ("Sample Lab test song.wav");
        auto t0 = juce::Time::getMillisecondCounterHiRes(); sl.loadFile (file); sl.waitUntilReady(); const double first = juce::Time::getMillisecondCounterHiRes() - t0;
        auto s = sl.current(); check (s != nullptr && s->split && std::abs (s->facts.bpm - 100.0) < 0.05 && s->audio.length > 16 * 44100 - 20, "a 48 kHz WAV opens, splits in " + juce::String (first / 1000.0, 1) + " s and is " + juce::String (s->facts.bpm, 2) + " bpm");
        double err = 0, sum = 1.0e-9; for (int i = 5000; i < s->audio.length - 5000; ++i) { const double t = i / 44100.0; juce::ignoreUnused (t); double x = 0; for (int q = 0; q < 4; ++q) x += s->audio.data[(size_t) q][0][(size_t) i] / 32767.0; const double at = i * SR / 44100.0; const int j = (int) at; const double y = made.getSample (0, j) + (at - j) * (made.getSample (0, j + 1) - made.getSample (0, j)); err += (x - y) * (x - y); sum += y * y; }
        check (10.0 * std::log10 (err / sum) < -25.0, "the stems add back up to the song (" + juce::String (10.0 * std::log10 (err / sum), 0) + " dB)");
        r.neutral(); r.head.bpm = 120.0; r.set ("play", 2);
        const auto quick = r.run (Buf (2, (int) (6 * SR))); writeWav (quick, "Sample Lab 100 to 120 bpm");
        auto near = [] (const Buf& b, double hz, double a, double z) { double m = -200; for (double d = -0.004; d <= 0.004; d += 0.0005) m = std::max (m, tone (b, hz * (1 + d), a, z)); return m; };
        check (near (quick, 440, 1, 5.5) > near (quick, 528, 1, 5.5) + 20.0, "speeding up from 100 to 120 bpm keeps the note at 440 Hz");
        double jitter = 0; int kicks = 0; for (int b = 1; b < 11; ++b) { const int at = (int) (b * 0.5 * SR); float m = 0; for (int i = at - 2400; i < at + 2400; ++i) m = std::max (m, std::abs (quick.getSample (0, i))); for (int i = at - 2400; i < at + 2400; ++i) if (std::abs (quick.getSample (0, i)) > 0.75f * m && m > 0.4f) { jitter = std::max (jitter, std::abs (i - at) / SR); ++kicks; break; } }
        check (kicks == 10 && jitter < 0.012, "every kick lands on the beat (within " + juce::String (jitter * 1000.0, 1) + " ms)");
        r.set ("pitch", 12); const auto up = r.run (Buf (2, (int) (6 * SR))); check (near (up, 880, 1, 5.5) > near (up, 440, 1, 5.5) + 12.0, "Pitch +12 is an octave up at the same speed");
        r.neutral(); r.set ("play", 3); r.set ("drums", 0); r.set ("bass", 0); r.set ("chop", 4); juce::MidiBuffer key; key.addEvent (juce::MidiMessage::noteOn (1, 67, 0.9f), 0);
        const auto fifth = r.run (Buf (2, (int) (2 * SR)), 512, SR, key); check (near (fifth, 659.3, 0.2, 1.8) > near (fifth, 440, 0.2, 1.8) + 12.0, "as a melody, G plays the note a fifth up");
        t0 = juce::Time::getMillisecondCounterHiRes(); sl.loadFile (file); sl.waitUntilReady(); check (sl.current()->split && juce::Time::getMillisecondCounterHiRes() - t0 < std::max (900.0, first), "opening it again is quick (" + juce::String ((juce::Time::getMillisecondCounterHiRes() - t0) / 1000.0, 2) + " s)");

        // Clone a tune: write one, let it listen, compare the notes.
        HookMachine h; h.presetChosen (4); std::vector<float> v; for (auto& p : HookMachine::info().params) v.push_back (p.defaultValue);
        v[HookMachine::play] = 1; v[HookMachine::parts] = 1; v[HookMachine::busy] = 40; v[HookMachine::leadSound] = 4; const auto tune = renderEngine (h, v, 120.0, 16.0); writeWav (tune, "Sample Lab tune");
        sl.loadFile (outDir.getChildFile ("Sample Lab tune.wav")); sl.waitUntilReady(); sl.setSpeed (120.0); { const auto q = sl.current(); sl.nudge (-q->facts.firstBeat * 44100.0); } sl.setRegion (0.0, 4); sl.findMelody (1); sl.waitUntilReady();
        const auto want = h.current (v); const auto got = sl.melody(); int hit = 0, all = 0; for (int i = 0; i < want.count; ++i) { const auto& n = want.notes[(size_t) i]; if (n.part != HookMachine::Melody) continue; ++all; for (auto& q : got) if (q.pitch == n.pitch && std::abs (q.start - n.start * 0.5) < 0.07) { ++hit; break; } }
        check (hit >= all * 8 / 10 && (int) got.size() <= all * 14 / 10, "it wrote down " + juce::String (hit) + " of " + juce::String (all) + " notes of a tune correctly (" + juce::String ((int) got.size()) + " found)");
        juce::MemoryBlock mb; r.proc.getStateInformation (mb); Rig q (e, false); q.proc.setStateInformation (mb.getData(), (int) mb.getSize()); auto& s2 = dynamic_cast<SampleLab&> (*q.proc.engine); s2.waitUntilReady();
        check (s2.current() != nullptr && s2.current()->name == "Sample Lab tune" && s2.melody().size() == got.size() && std::abs (s2.currentRegion().start - sl.currentRegion().start) < 1.0, "your song, part and melody come back after saving");
        r.neutral(); r.set ("clonevol", 100); for (const char* z : { "vocals", "drums", "bass", "other" }) r.set (z, 0); r.set ("play", 2); r.head.bpm = 120; const auto cl = r.run (Buf (2, (int) (8 * SR))); writeWav (cl, "Sample Lab clone"); check (rms (cl) > -35.0, "a synth plays the copied melody");
        const auto part = sl.renderRegion (valuesOf (r.proc)); check (std::abs (part.getNumSamples() - 8 * 48000) < 4, "the part you drag out is exactly 4 bars");
        sl.loadFile (outDir.getChildFile ("not there.wav")); sl.waitUntilReady(); check (sl.message().contains ("can not find"), "a missing file is explained");
        stress (e, file);
        { SampleLab quickClose; quickClose.loadFile (file); } check (true, "closing it while it works is safe");
        Rig empty (e, false); empty.proc.setCurrentProgram (0); check (rms (empty.run (Buf (2, 48000))) < -100.0, "silent with no song"); auto ed = std::unique_ptr<juce::AudioProcessorEditor> (empty.proc.createEditorAndMakeActive()); ed->setSize (1100, 740); { auto f = outDir.getChildFile ("window Sample Lab empty.png"); f.deleteFile(); juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (ed->createComponentSnapshot (ed->getLocalBounds()), os); }
    }
    if (k == "PixelCrush")
    {
        const auto o = r.run (sine (3.0, 1000, 0.3f)); const double all = std::pow (10.0, rms (o, 0.5, 2.9) / 10.0), one = std::pow (10.0, (tone (o, 1000, 0.5, 2.9) - 3.01) / 10.0);
        const double junk = 10.0 * std::log10 ((all - one) / one); check (junk > -25.0 && junk < 3.0, "it adds rough extra notes (" + juce::String (junk, 0) + " dB next to the real one)");
    }
    if (k == "Glitter")
    {
        r.set ("shine", 0); r.set ("backwards", 0); r.set ("amount", 100); r.set ("size", 300); const auto o = r.run (sine (5.0, 500, 0.2f));
        double up = -200; for (double hz = 985; hz < 1015; hz += 1.0) up = std::max (up, tone (o, hz, 1, 4.9)); check (up > -45.0, "sparkles play one octave up");
    }

    auto buzz = [] (double sec, double hz, float amp) { Buf b (2, (int) (sec * SR)); for (int c = 0; c < 2; ++c) { double p = 0; for (int i = 0; i < b.getNumSamples(); ++i) { p = std::fmod (p + hz / SR, 1.0); double s = 0; for (int h = 1; h < 16; ++h) s += std::sin (6.283185307 * p * h) / h; b.setSample (c, i, amp * (float) s * 0.5f); } } return b; };
    auto silent = [] (Buf& b, double from, double to) { const int s = (int) (from * SR), z = std::min (b.getNumSamples(), (int) (to * SR)); if (z > s) b.clear (s, z - s); };
    if (k == "HarmonySquad")
    {
        r.set ("squad", 0); r.set ("lead", 0); r.set ("loose", 0); r.set ("robot", 100); r.set ("room", 0);
        const auto o = r.run (buzz (3.0, 220.0, 0.3f));
        check (tone (o, 261.63, 1, 3) > tone (o, 220, 1, 3) + 15.0 && tone (o, 261.63, 1, 3) > -25.0, "sing A in A minor and the squad sings C");
        r.set ("scale", 0); const auto m = r.run (buzz (3.0, 220.0, 0.3f));
        check (tone (m, 277.18, 1, 3) > tone (m, 261.63, 1, 3) + 15.0, "in A major it sings C#");
        const auto off = r.run (buzz (3.0, 226.0, 0.3f)); check (tone (off, 277.18, 1, 3) > tone (off, 284.7, 1, 3) + 10.0, "sing a bit sharp and the squad is still in tune");
    }
    if (k == "VoiceSwap")
    {
        for (float st : { -12.0f, -5.0f, 7.0f, 12.0f }) { r.set ("pitch", st); const double hz = 200.0 * std::pow (2.0, st / 12.0); const auto o = r.run (buzz (3.0, 200.0, 0.3f)); check (tone (o, hz, 1, 3) > -30.0 && tone (o, hz, 1, 3) > tone (o, hz * 1.06, 1, 3) + 15.0, "pitch " + juce::String (st) + " is in tune"); }
        r.set ("pitch", 0); r.set ("flat", 100); const auto o = r.run (buzz (3.0, 250.0, 0.3f));
        check (tone (o, 261.63, 1, 3) > tone (o, 250, 1, 3) + 12.0, "One note pulls you onto C");
        r.neutral(); r.set ("pitch", 0); r.set ("size", 100); const auto small = r.run (noiseBuf (2, 0.1f)); r.set ("size", 0);
        check (finite (small), "size is safe on noise");
    }
    if (k == "RobotChoir")
    {
        r.set ("key", 0); r.set ("scale", 0); r.set ("chords", 0); r.set ("wide", 0); r.set ("words", 0);
        auto in = noiseBuf (4.0, 0.2f); silent (in, 2.5, 4.0);
        const auto o = r.run (in);
        const double c = tone (o, 130.81, 0.5, 2.4), e1 = tone (o, 164.81, 0.5, 2.4), g = tone (o, 196.0, 0.5, 2.4), wrong = std::max (tone (o, 146.8, 0.5, 2.4), tone (o, 185.0, 0.5, 2.4));
        check (std::min ({ c, e1, g }) > wrong + 8.0, "sings C, E and G when the key is C major");
        check (rms (o, 3.0, 3.9) < -60.0, "stops when you stop");
        r.set ("hold", 1); const auto h = r.run (in); juce::ignoreUnused (h);
    }
    if (k == "ScreamMachine")
    {
        auto in = buzz (3.0, 200, 0.3f); in.applyGain ((int) SR, (int) SR, 0.25f); silent (in, 2.0, 3.0); r.set ("voice", 0); r.set ("room", 0);
        const auto o = r.run (in);
        check (std::abs (rms (o, 0.3, 0.95) - rms (o, 1.3, 1.95)) < 7.0, "quiet words scream nearly as loud as loud ones");
        check (rms (o, 2.6, 3.0) < -55.0, "no hiss when you stop: " + juce::String (rms (o, 2.6, 3.0), 1));
        check (tone (o, 200, 0.3, 0.95) < rms (o, 0.3, 0.95) - 6.0, "it is rough, not a clean note");
    }
    if (k == "LevelBuddy")
    {
        auto in = sine (6.0, 400, 0.3f); in.applyGain ((int) (3 * SR), (int) (3 * SR), 0.2f); r.set ("up", 20); r.set ("down", 20);
        const auto o = r.run (in); const double before = rms (in, 2, 3) - rms (in, 5, 6), after = rms (o, 2, 3) - rms (o, 5, 6);
        check (before > 13.0 && std::abs (after) < 3.5, "a 14 dB jump becomes " + juce::String (after, 1) + " dB");
        const auto low = sine (3.0, 400, 0.002f); check (std::abs (rms (low, 1, 3) - rms (r.run (low), 1, 3)) < 1.0, "very quiet noise is left alone");
    }
    if (k == "LastWord")
    {
        auto in = sine (6.0, 600, 0.3f); silent (in, 2.0, 6.0); r.set ("space", 0);
        const auto o = r.run (in); auto cut = o; silent (cut, 2.0, 6.0); auto dry = in;
        check (diffDb (dry, cut) < -60.0, "it stays quiet while you sing");
        check (rms (o, 2.05, 2.12) < -60.0 && rms (o, 2.2, 3.2) > -35.0, "then your last word comes back");
        r.set ("often", 1); check (rms (r.run (in), 2.1, 5.0) < -60.0, "Every 2nd line skips the first one");
    }
    if (k == "OuchRemover")
    {
        auto in = noiseBuf (3.0, 0.05f); auto whistle = sine (3.0, 3000, 0.25f); for (int c = 0; c < 2; ++c) in.addFrom (c, 0, whistle, c, 0, in.getNumSamples());
        r.set ("amount", 80); r.set ("most", 30); const auto o = r.run (in);
        check (tone (o, 3000, 1, 3) < tone (in, 3000, 1, 3) - 8.0, "a whistle at 3000 Hz drops by " + juce::String (tone (in, 3000, 1, 3) - tone (o, 3000, 1, 3), 1) + " dB");
        const auto n0 = noiseBuf (3.0, 0.1f); check (std::abs (rms (n0, 1, 3) - rms (r.run (n0), 1, 3)) < 2.0, "smooth sound is hardly touched");
    }
    if (k == "ClickFixer")
    {
        r.set ("pops", 0);
        const auto clean = voice (4.0); auto hurt = clean; juce::Random rng (3);
        for (int q = 0; q < 60; ++q) { const int at = 3000 + q * 3100 + rng.nextInt (500); const float a = rng.nextBool() ? 0.4f : -0.4f; for (int c = 0; c < 2; ++c) { hurt.addSample (c, at, a); hurt.addSample (c, at + 1, -a * 0.6f); } }
        const auto o = r.run (hurt); const int lat = r.proc.getLatencySamples(); const double before = diffDb (clean, hurt), after = diffDb (clean, o, lat), harm = diffDb (clean, r.run (clean), lat);
        check (after < before - 10.0, "60 clicks: damage goes from " + juce::String (before, 1) + " to " + juce::String (after, 1) + " dB"); check (harm < -30.0, "a clean take is hardly touched (" + juce::String (harm, 1) + " dB)");
        r.set ("clicks", 0); r.set ("clipping", 100); const auto loud = sine (3.0, 220, 0.8f); auto flat = loud; for (int c = 0; c < 2; ++c) for (int i = 0; i < flat.getNumSamples(); ++i) flat.setSample (c, i, juce::jlimit (-0.55f, 0.55f, flat.getSample (c, i)));
        auto m = r.run (flat); m.applyGain ((float) std::pow (10.0, 3.0 / 20.0));
        check (diffDb (loud, m, lat) < diffDb (loud, flat) - 6.0, "a take recorded too loud: from " + juce::String (diffDb (loud, flat), 1) + " to " + juce::String (diffDb (loud, m, lat), 1) + " dB off");
    }

    // Plays one key and says how far out of tune it is, in cents.
    auto play = [&] (int note, double held, double sec, float vel = 0.9f) { juce::MidiBuffer m; m.addEvent (juce::MidiMessage::noteOn (1, note, vel), 0); m.addEvent (juce::MidiMessage::noteOff (1, note), (int) (held * SR)); return r.run (Buf (2, (int) (sec * SR)), 512, SR, m); };
    auto cents = [&] (const Buf& b, double hz, double from, double to) { double best = -200, at = 0; for (double c = -80; c <= 80; c += 2) { const double x = tone (b, hz * std::pow (2.0, c / 1200.0), from, to); if (x > best) { best = x; at = c; } } return best > -60 ? at : 999.0; };
    auto inTune = [&] (std::initializer_list<int> notes, double from, double to, double shift, double allowed, const juce::String& what) { double worst = 0; for (int q : notes) { const double c = cents (play (q, to, to + 0.1), 440.0 * std::pow (2.0, (q + shift - 69) / 12.0), from, to); if (std::abs (c) > std::abs (worst)) worst = c; } check (std::abs (worst) <= allowed, what + " is in tune (" + juce::String (worst, 0) + " cents off at worst)"); };
    if (k == "HumSynth")
    {
        auto& h = dynamic_cast<HumSynth&> (*r.proc.engine); r.set ("sound", 1); h.log.clear();
        const auto o = r.run (buzz (3.0, 220.0, 0.3f)); const auto n = h.log.all();
        check (n.size() == 1 && n[0].pitch == 69 && n[0].start < 0.3, "one long A becomes one long A, one octave up"); check (tone (o, 440, 1, 3) > -30.0, "and you hear it");
        h.log.clear(); r.set ("octave", 2); r.run (voice (3.4)); juce::String heard; for (auto& q : h.log.all()) heard << noteName (q.pitch) << " ";
        check (heard == "A2 C3 B2 A2 G2 F2 G2 ", "it hears the tune: " + heard);
        const auto file = h.log.midi (0.25); check (file.getNumTracks() == 1 && file.getTrack (0)->getNumEvents() == 15, "the notes can be dragged out");
    }
    if (k == "BeatboxBuddy")
    {
        auto& h = dynamic_cast<BeatboxBuddy&> (*r.proc.engine); h.log.clear(); r.run (mouth (4.0)); juce::String heard; double late = 0; int q = 0;
        for (auto& n : h.log.all()) { heard << (n.pitch == 36 ? "k" : n.pitch == 38 ? "s" : "h"); late = std::max (late, std::abs (n.start - 0.5 * q++)); }
        check (heard == "khshkkshkhshkhsh", "it hears every hit right: " + heard); check (late < 0.03, "in time, at worst " + juce::String (late * 500.0, 0) + " ms off");
    }
    if (k == "SceneGuitar")
    {
        r.set ("shape", 0); r.set ("amp", 0); r.set ("gain", 20); r.set ("twin", 0); r.set ("room", 0); r.set ("tune", 3);
        inTune ({ 40, 47, 52, 59, 64, 71, 76 }, 0.4, 1.4, 0, 8, "every string");
        check (rms (play (45, 1.0, 1.1, 0.95f), 0.6, 1.0) > rms (play (45, 1.0, 1.1, 0.2f), 0.6, 1.0) + 12.0, "soft keys chug");
        r.neutral(); check (rms (play (45, 0.5, 4.0), 3.5, 4.0) < -45.0, "it goes quiet after you let go");
    }
    if (k == "RaveBox")
    {
        r.set ("chord", 0); r.set ("dirt", 0); r.set ("echo", 0); r.set ("room", 0); r.set ("length", 80); r.set ("wide", 0);
        for (int s = 0; s < 8; ++s) { r.set ("sound", (float) s); inTune ({ 45, 57, 64 }, s == 0 ? 0.03 : 0.1, s == 0 ? 0.25 : 0.5, 0, s == 0 || s == 1 || s == 7 ? 22 : 12, RaveBox::info().params[1].choices[(size_t) s]); }
        r.neutral(); r.set ("pump", 100); r.set ("room", 0); r.set ("echo", 0); r.set ("sound", 7); const auto o = play (57, 2.0, 2.0); check (rms (o, 1.0, 1.04) < rms (o, 1.35, 1.49) - 6.0, "pumps with the beat");
    }
    if (k == "Idol808")
    {
        r.set ("dirt", 0); r.set ("phone", 0); r.set ("length", 100); inTune ({ 24, 29, 36, 41, 48 }, 0.5, 2.0, 0, 4, "the 808");
        juce::MidiBuffer m; m.addEvent (juce::MidiMessage::noteOn (1, 36, 0.9f), 0); m.addEvent (juce::MidiMessage::noteOn (1, 43, 0.9f), (int) SR); m.addEvent (juce::MidiMessage::noteOff (1, 36), (int) (1.1 * SR)); r.set ("slide", 200);
        const auto o = r.run (Buf (2, (int) (3 * SR)), 512, SR, m); check (tone (o, noteToHz (43), 1.6, 2.6) > tone (o, noteToHz (36), 1.6, 2.6) + 20.0 && rms (o, 1.0, 1.05) > -20.0, "overlapping notes slide");
        r.neutral(); r.set ("dirt", 0); r.set ("phone", 80); const auto p = play (33, 1, 1); r.set ("phone", 0); check (rms (p, 0.2, 0.8) > -30 && tone (p, 165, 0.2, 0.8) > tone (play (33, 1, 1), 165, 0.2, 0.8) + 6.0, "Phone sound adds higher notes");
    }
    if (k == "AcidIdol")
    {
        auto& a = dynamic_cast<AcidIdol&> (*r.proc.engine); r.set ("echo", 0); for (auto& s : a.steps) { s.note = -1; s.loud = false; s.slide = false; } a.steps[0].note = 0; a.steps[8].note = 12;
        const auto o = r.run (Buf (2, (int) (2 * SR))); check (rms (o, 0.02, 0.06) > -30.0 && rms (o, 0.3, 0.9) < -50.0 && rms (o, 1.02, 1.06) > -30.0, "plays only the steps you draw");
        check (a.midi (valuesOf (r.proc)).getTrack (0)->getNumEvents() == 5, "Drag MIDI has the same notes");
        r.head.playing = false; check (rms (r.run (Buf (2, (int) SR)), 0.3) < -70.0, "silent when the DAW is stopped");
        { juce::MidiBuffer m; m.addEvent (juce::MidiMessage::noteOn (1, 57, 0.9f), 0); check (rms (r.run (Buf (2, (int) SR), 480, SR, m), 0.02, 0.06) > -30.0, "holding a key plays the line when the DAW is stopped"); juce::MidiBuffer off; off.addEvent (juce::MidiMessage::noteOff (1, 57), 0); r.run (Buf (2, 4800), 480, SR, off); } r.head.playing = true;
        r.set ("scale", 3); r.run (Buf (2, 4800)); a.fill (99); bool ok = true; int count = 0; for (auto& s : a.steps) { ok = ok && (s.note == -1 || s.note == 0 || s.note == 12); count += s.note >= 0; } check (ok && count > 6, "New line keeps to the scale");
        juce::ValueTree t ("x"); a.save (t); AcidIdol b; b.load (t); bool same = true; for (size_t q = 0; q < 16; ++q) same = same && a.steps[q].note == b.steps[q].note && a.steps[q].slide == b.steps[q].slide; check (same, "your line is saved");
    }
    if (k == "ToyBox")
    {
        r.set ("wonky", 0); r.set ("wobble", 0); r.set ("echo", 0); r.set ("room", 0); r.set ("knock", 0); r.set ("ring", 80);
        for (int s = 0; s < 8; ++s) { r.set ("toy", (float) s); inTune ({ 60, 67, 76 }, 0.05, 0.4, 0, 6, ToyBox::info().params[1].choices[(size_t) s]); }
        r.set ("battery", 100); check (cents (play (60, 1, 1), noteToHz (60), 0.4, 0.8) < -10.0 || cents (play (60, 1, 1), noteToHz (60), 0.4, 0.8) > 900.0, "Low battery sinks");
    }
    if (k == "RubberToys")
    {
        r.set ("thing", 7); r.set ("bounce", 90); r.set ("room", 0); r.set ("mess", 0); r.set ("length", 0); const auto o = play (60, 0.1, 2.0); int hits = 0; for (double t = 0.0; t < 1.9; t += 0.005) if (rms (o, t + 0.005, t + 0.01) > rms (o, t, t + 0.005) + 10.0 && rms (o, t + 0.005, t + 0.01) > -40.0) ++hits;
        check (hits >= 4, "Bounce: " + juce::String (hits) + " bounces"); r.set ("bounce", 0); check (rms (play (60, 0.1, 2.0), 0.5, 1.9) < -60.0, "no bounce, no bounces");
    }
    if (k == "FakeSinger")
    {
        r.set ("vibrato", 0); r.set ("echo", 0); r.set ("room", 0); r.set ("stack", 0); r.set ("glide", 0); r.set ("words", 0); inTune ({ 48, 55, 60, 67, 72 }, 0.3, 1.0, 0, 12, "the voice");
        auto top = [&] (const Buf& b) { double hi = 0; for (double hz = 2200; hz < 2900; hz += 130.8) hi = std::max (hi, std::pow (10.0, tone (b, 130.81 * std::round (hz / 130.81), 0.3, 0.9) / 20)); return db (hi) - tone (b, 130.81 * 2, 0.3, 0.9); };
        r.set ("size", 0); r.set ("words", 1); const double ooh = top (play (48, 1, 1)); r.set ("words", 0); const double ah = top (play (48, 1, 1)); check (ah > ooh + 8.0, "ah is brighter than ooh, " + juce::String (ah - ooh, 0) + " dB");
    }

    if (k == "BreakMachine")
    {
        auto& b = dynamic_cast<BreakMachine&> (*r.proc.engine); for (const char* q : { "chaos", "stutter", "backwards", "crunch", "kick", "room", "tight" }) r.set (q, 0);
        const auto o = r.run (Buf (2, (int) (4 * SR))), p = r.run (Buf (2, (int) (4 * SR)), 512, SR, {}, 8.0); check (diffDb (o, p) < -25.0, "with no chaos it plays the same two bars again");
        r.head.bpm = 200.0; const auto f = r.run (Buf (2, (int) (4 * SR))); r.head.bpm = 120.0; int bad = 0; for (int s = 0; s < 8; s += 1) if (BreakMachine::loops()[0][0].empty() || rms (f, s * 0.6 + 0.002, s * 0.6 + 0.03) < -30.0) ++bad; check (bad == 0, "the kick lands on the beat at 200 bpm");
        r.set ("chaos", 100); const auto c1 = r.run (Buf (2, (int) (4 * SR))); b.seed = 4242; check (diffDb (c1, r.run (Buf (2, (int) (4 * SR)))) > -10.0, "Cut it again gives a new one");
    }
    if (k == "ChordBuddy")
    {
        r.set ("strum", 0); r.set ("low", 0); r.set ("colour", 0); auto& c = dynamic_cast<ChordBuddy&> (*r.proc.engine);
        auto names = [&] (int note) { c.log.clear(); play (note, 0.5, 0.6); std::set<int> s; for (auto& n : c.log.all()) s.insert (n.pitch % 12); juce::String t; for (int q : s) t << noteName (q).dropLastCharacters (2) << " "; return t; };
        check (names (60) == "C E A ", "key A minor: C key plays Am: " + names (60)); check (names (69) == "C F A ", "A key plays F: " + names (69)); check (names (61) == "C# E A ", "a black key flips it to A major: " + names (61));
        check (ChordBuddy::chordName (0, 9, true) == "Am" && ChordBuddy::chordName (1, 9, true) == "Bdim" && ChordBuddy::chordName (4, 0, false) == "G", "the pads show the right names");
        r.set ("rhythm", 1); c.log.clear(); play (60, 2.0, 2.2); bool off = c.log.size() >= 9; for (auto& n : c.log.all()) off = off && std::abs (std::fmod (n.start, 1.0) - 0.5) < 0.02; check (off, "Off beats land between the beats");
        c.log.clear(); c.pressed = 3; r.run (Buf (2, (int) SR)); check (c.log.size() > 0, "clicking a pad works"); c.pressed = -1;
    }
    if (k == "GameSounds")
    {
        auto& g = dynamic_cast<GameSounds&> (*r.proc.engine); bool ok = true; int quiet = 0;
        for (int t = 0; t < 8; ++t) for (juce::uint32 s = 0; s < 25; ++s) { r.set ("sound", (float) t); g.seed = s * 977; const auto o = g.one (valuesOf (r.proc)); ok = ok && finite (o) && o.getMagnitude (0, o.getNumSamples()) < 1.1f; if (o.getMagnitude (0, o.getNumSamples()) < 0.05f || o.getNumSamples() < 1500) ++quiet; }
        check (ok && quiet == 0, "200 random sounds are all safe and loud enough"); r.neutral(); g.seed = 5; const auto a = g.one (valuesOf (r.proc)); g.seed = 6; check (diffDb (a, g.one (valuesOf (r.proc))) > -10.0, "New sound is a new sound");
        g.try_ = true; check (rms (r.run (Buf (2, (int) SR))) > -40.0, "the Play button works");
    }
    if (k == "PadLab")
    {
        auto& p = dynamic_cast<PadLab&> (*r.proc.engine); auto f = outDir.getChildFile ("pad test.wav"); auto sound = sine (1.0, 500, 0.5f); for (int c = 0; c < 2; ++c) sound.applyGainRamp (c, 0, sound.getNumSamples(), 1.0f, 0.2f); writeWavFile (sound, SR, f);
        for (const char* q : { "crunch", "room", "mess", "punch", "wide" }) r.set (q, 0);
        check (p.loadFile (4, f), "it reads a WAV file"); auto o = play (40, 0.1, 1.2); check (std::abs (cents (o, 500, 0.1, 0.8)) < 3 && rms (o, 0.05, 0.3) > -12.0, "and plays it in tune on key E1");
        p.pads[4].tune = 12; check (tone (play (40, 0.1, 1.2), 1000, 0.05, 0.4) > -20.0, "Pitch works for one pad"); p.pads[4].tune = 0; p.pads[4].back = true; o = play (40, 0.1, 1.2); check (rms (o, 0.05, 0.2) < rms (o, 0.75, 0.9) - 5.0, "Backwards");
        r.set ("mode", 1); p.pads[4].back = false; o = play (40, 0.3, 1.0); check (rms (o, 0.1, 0.28) > -15.0 && rms (o, 0.5, 0.9) < -60.0, "While I hold stops when you let go"); r.set ("mode", 0);
        juce::MemoryBlock mb; r.proc.getStateInformation (mb); f.deleteFile(); Rig other (e); other.proc.setStateInformation (mb.getData(), (int) mb.getSize()); auto& q = dynamic_cast<PadLab&> (*other.proc.engine); check (q.soundOn (4)->name == "pad test" && q.soundOn (4)->audio.getNumSamples() > 40000, "your sound is still there after saving, even with the file gone");
        p.cutUp (4); check (std::abs (p.pads[8].from - 0.5f) < 0.01f && p.soundOn (15) == p.soundOn (0), "Cut into 16 works"); p.startAgain(); check (p.soundOn (0)->name == "Kick", "First kit comes back"); PadLab::folder().getChildFile (q.soundOn (4)->id + ".flac").deleteFile();
        std::atomic<bool> stop { false }; std::thread busy ([&] { while (! stop) { p.cutUp (4); p.startAgain(); } }); bool good = true; for (int t = 0; t < 6; ++t) good = good && finite (play (36 + t, 0.1, 0.5)); stop = true; busy.join(); check (good, "changing sounds while playing is safe");
    }
    auto section = [] (const Buf& b, double from, double to) { const int a = (int) (from * SR), n = (int) ((to - from) * SR); Buf o (2, n); for (int c = 0; c < 2; ++c) o.copyFrom (c, 0, b, c, a, n); return o; };
    if (k == "HotSauce")
    {
        r.set ("heat", 70); r.set ("wide", 0); r.set ("squash", 0); r.set ("tone", 0); r.set ("bias", 0); r.set ("low", 100); r.set ("mid", 0); r.set ("high", 0);
        auto dirt = [&] (double hz) { const auto o = r.run (sine (1.5, hz, 0.4f)); return tone (o, hz * 3.0, 0.5, 1.4) - tone (o, hz, 0.5, 1.4); };
        check (dirt (60) > dirt (1000) + 20.0, "Lows only burns the lows"); r.set ("low", 0); r.set ("mid", 100); check (dirt (1000) > dirt (60) + 20.0, "Middle only burns the middle"); bool differ = true; Buf last; for (int q = 0; q < 8; ++q) { r.set ("flavour", (float) q); const auto o = r.run (sine (1.0, 500, 0.4f)); if (q > 0) differ = differ && diffDb (last, o) > -35.0; last = o; } check (differ, "all eight flavours sound different");
    }
    if (k == "SceneAmp")
    {
        r.neutral(); r.set ("room", 0); r.set ("twin", 0); Buf hiss (2, (int) SR * 2); Noise z; for (int i = 0; i < hiss.getNumSamples(); ++i) for (int c = 0; c < 2; ++c) hiss.setSample (c, i, z.next() * 0.0008f); r.set ("gate", 60); const auto shut = rms (r.run (hiss), 0.8, 1.9); r.set ("gate", 0); check (shut < rms (r.run (hiss), 0.8, 1.9) - 25.0, "the noise gate stops hiss");
        r.set ("twin", 100); const auto o = r.run (voice (2.0, SR)); double same = 0, l2 = 0, r2 = 0; for (int i = 20000; i < o.getNumSamples(); ++i) { const double a = o.getSample (0, i), b = o.getSample (1, i); same += a * b; l2 += a * a; r2 += b * b; } check (same / std::sqrt (l2 * r2) < 0.75, "Fake double makes left and right different");
    }
    if (k == "BuildUp")
    {
        const auto in = song (8.5, SR); auto o = r.run (in, 512, SR, {}, 6.0); check (diffDb (section (in, 0.05, 0.9), section (o, 0.05, 0.9)) < -40.0, "your song is untouched before the build"); check (rms (o, 4.9, 4.99) < rms (in, 4.9, 4.99) - 25.0, "silence just before the drop"); check (diffDb (section (in, 6.5, 8.4), section (o, 6.5, 8.4)) < -20.0, "and it is back to normal at the drop");
        r.set ("how", 0); r.set ("build", 90); r.set ("gap", 0); r.set ("stutter", 0); r.set ("noise", 0); r.set ("wash", 0); check (rms (r.run (sine (2.0, 60, 0.3f)), 1.0, 1.9) < -35.0, "Thin out takes the bass away");
    }
    if (k == "SliceShuffle")
    {
        // A different note in every 1/16.
        Buf in (2, (int) (SR * 4)); for (int i = 0; i < in.getNumSamples(); ++i) { const double b = i / SR * 2.0 / 0.25; const int s = (int) b % 16; for (int c = 0; c < 2; ++c) in.setSample (c, i, 0.3f * (float) std::sin (6.283185307 * (300.0 + 100.0 * s) * i / SR)); }
        auto& s = dynamic_cast<SliceShuffle&> (*r.proc.engine); r.set ("order", 6); r.set ("smooth", 0); for (auto& o : s.own) o = 0; s.own[5] = 3; s.own[15] = 8; auto o = r.run (in); auto at = [&] (int step, int note) { const double a = 2.0 + step * 0.125; return tone (o, 300.0 + 100.0 * note, a + 0.02, a + 0.11); };
        check (at (4, 4) > -16.0 && at (5, 2) > -16.0 && at (5, 5) < -30.0 && at (15, 7) > -16.0, "it plays the slices you draw"); for (auto& q : s.own) q = 0; check (diffDb (in, r.run (in)) < -100.0, "Back to normal is your own sound");
        s.own[7] = 4; juce::MemoryBlock mb; r.proc.getStateInformation (mb); Rig q (e); q.proc.setStateInformation (mb.getData(), (int) mb.getSize()); check (dynamic_cast<SliceShuffle&> (*q.proc.engine).own[7] == 4, "your drawing is saved");
    }
    if (k == "SayAh")
    {
        r.neutral(); r.set ("talk", 100); r.set ("move", 2); r.set ("says", 0); r.set ("dirt", 0); r.set ("wide", 0); r.set ("sharp", 80); const auto in = buzz (2.0, 110, 0.3f);
        auto bright = [&] (float jaw, float says) { r.set ("jaw", jaw); r.set ("says", says); const auto o = r.run (in); double hi = 0, lo = 0; for (int h = 14; h < 28; ++h) hi += std::pow (10.0, tone (o, 110.0 * h, 0.8, 1.8) / 10.0); for (int h = 2; h < 9; ++h) lo += std::pow (10.0, tone (o, 110.0 * h, 0.8, 1.8) / 10.0); return 10.0 * std::log10 (hi / lo); };
        check (bright (0, 4) > bright (100, 4) + 8.0, "Ee is bright and oo is dark"); r.set ("jaw", 0); r.set ("move", 0); r.set ("says", 2); r.set ("speed", 3); const auto o = r.run (in); check (diffDb (section (o, 1.0, 1.25), section (o, 1.25, 1.5)) > -12.0, "the mouth moves in time");
    }
    if (k == "FreezeFrame")
    {
        for (const char* q : { "sparkle", "move", "bright" }) r.set (q, 0);
        r.set ("keep", 0); r.set ("amount", 100); r.set ("blur", 5); Buf in (2, (int) (SR * 5)); in.clear(); const auto s = sine (0.8, 440, 0.3f); for (int c = 0; c < 2; ++c) in.addFrom (c, (int) SR, s, c, 0, s.getNumSamples()); auto o = r.run (in);
        check (rms (o, 3.5, 4.8) > -26.0, "one note rings forever: " + juce::String (rms (o, 3.5, 4.8), 1) + " dB"); check (std::abs (cents (o, 440, 3.0, 4.8)) < 8.0, "and stays in tune: " + juce::String (cents (o, 440, 3.0, 4.8), 1) + " cents"); r.set ("shift", 12); check (tone (r.run (in), 880, 3.0, 4.8) > -28.0, "Pitch moves the frozen sound");
    }
    if (k == "SpinMe")
    {
        r.set ("path", 4); r.set ("tail", 0); r.set ("amount", 100); auto lean = [&] (float where) { r.set ("place", where); const auto o = r.run (sine (1.0, 2500, 0.3f)); double a = 0, b = 0; for (int i = 20000; i < o.getNumSamples(); ++i) { a += std::pow (o.getSample (0, i), 2); b += std::pow (o.getSample (1, i), 2); } return 10.0 * std::log10 (b / a); };
        check (lean (90) > 6.0 && lean (-90) < -6.0 && std::abs (lean (0)) < 0.5, "90 is on your right, -90 on your left, 0 in front"); r.set ("place", 90); const auto o = r.run (sine (1.0, 60, 0.3f)); check (std::abs (o.getRMSLevel (0, 20000, 20000) / o.getRMSLevel (1, 20000, 20000) - 1.0f) < 0.15f, "the bass stays in the middle");
    }
    if (k == "ScratchIt")
    {
        const auto in = song (4.0, SR), o = r.run (in); check (diffDb (section (in, 0.1, 1.45), section (o, 0.1, 1.45)) < -60.0, "your sound is untouched between scratches"); check (diffDb (section (in, 1.55, 1.95), section (o, 1.55, 1.95)) > -6.0, "and scratched at the end of the bar"); auto& s = dynamic_cast<ScratchIt&> (*r.proc.engine); r.set ("when", 4); s.holding = true; s.grab = 0.5f; check (rms (r.run (in), 1.5, 3.5) < rms (in, 1.5, 3.5) - 20.0, "a record held still is silent"); s.holding = false; s.grab = 0.0f;
    }
    if (k == "AlienRadio")
    {
        r.neutral(); for (const char* q : { "wobble", "again", "wide", "broken" }) r.set (q, 0); r.set ("amount", 100); r.set ("kind", 1); r.set ("move", 50); const auto o = r.run (sine (2.0, 1000, 0.3f)); const double up = 2.0 * std::pow (700.0, 0.5); check (tone (o, 1000 + up, 0.5, 1.9) > tone (o, 1000, 0.5, 1.9) + 25.0 && tone (o, 1000 + up, 0.5, 1.9) > tone (o, 1000 - up, 0.5, 1.9) + 30.0, "every frequency moves up by the same amount");
        r.set ("kind", 0); r.set ("note", 9); r.set ("move", 50); const auto q = r.run (sine (2.0, 1000, 0.3f)); const double a = 440.0 * std::pow (2.0, (24 + 9 + 24 - 69) / 12.0); check (tone (q, 1000 + a, 0.5, 1.9) > -22.0, "the robot rings on the note you choose");
    }
    if (k == "WhereAmI") { r.neutral(); r.set ("amount", 100); r.set ("moving", 0); auto hi = [&] (int p) { r.set ("place", (float) p); return tone (r.run (sine (1.5, 5000, 0.3f)), 5000, 0.5, 1.4); }; check (hi (2) < hi (0) - 40.0 && hi (3) < hi (0) - 30.0, "next door and under water lose the top, the bathroom keeps it"); }
    if (k == "LoopPedal")
    {
        auto& p = dynamic_cast<LoopPedal&> (*r.proc.engine); const auto before = LoopPedal::folder().findChildFiles (juce::File::findFiles, false, "*.wav"); r.set ("bars", 2); r.set ("level", 100); r.set ("mode", 1); Buf in (2, (int) (SR * 7)); in.clear(); const auto s = sine (1.0, 500, 0.3f); for (int c = 0; c < 2; ++c) in.addFrom (c, (int) (SR * 1.2), s, c, 0, s.getNumSamples());      // one bar is 2 seconds
        auto o = r.run (in, 512, SR, {}, 0.0); check (p.has && rms (o, 3.3, 3.9) > -14.0 && rms (o, 5.3, 5.9) > -14.0 && rms (o, 2.4, 3.1) < -60.0, "it records one bar and loops it in time");
        Buf quiet (2, (int) (SR * 4)); quiet.clear(); r.set ("mode", 2); o = r.run (quiet, 256, SR, {}, 0.0); check (rms (o, 1.3, 1.9) > -14.0, "Play plays it again later"); r.set ("speed", 2); check (tone (r.run (quiet, 512, SR, {}, 0.0), 1000, 0.7, 0.9) > -16.0, "Double speed is an octave up"); r.set ("speed", 1);
        r.set ("mode", 3); const auto two = sine (2.0, 700, 0.2f); r.run (two, 512, SR, {}, 0.0); r.set ("mode", 2); o = r.run (quiet, 512, SR, {}, 0.0); check (tone (o, 500, 1.3, 1.9) > -16.0 && tone (o, 700, 1.3, 1.9) > -20.0, "Add layers keeps the first one");
        juce::MemoryBlock mb; r.proc.getStateInformation (mb); Rig q (e); q.proc.setStateInformation (mb.getData(), (int) mb.getSize()); o = q.run (quiet, 512, SR, {}, 0.0); check (tone (o, 500, 1.3, 1.9) > -16.0, "your loop is saved with the project"); r.run (quiet, 512, 96000.0, {}, 0.0); o = r.run (quiet, 512, SR, {}, 0.0); check (tone (o, 500, 1.3, 1.9) > -17.0, "and survives a change of sample rate");
        p.clearNow = true; o = r.run (quiet, 512, SR, {}, 0.0); check (rms (o) < -80.0 && ! p.has, "Clear empties it"); for (auto& f : LoopPedal::folder().findChildFiles (juce::File::findFiles, false, "*.wav")) if (! before.contains (f)) f.deleteFile();      // only what this test made
    }
    if (k == "EasyEq")
    {
        const char* ids[] = { "boom", "warmth", "mud", "body", "voice", "bite", "ess", "air" }; bool ok = true; float worst = 0; for (int b = 0; b < 8; ++b) { r.neutral(); r.set (ids[b], 6); const float hz = EasyEq::hzOf (b); const auto o = r.run (sine (1.0, hz, 0.2f)); const float got = (float) (tone (o, hz, 0.4, 0.9) - tone (sine (1.0, hz, 0.2f), hz, 0.4, 0.9)); worst = std::max (worst, std::abs (got - 6.0f)); auto v = valuesOf (r.proc); for (float f : { 100.0f, 1000.0f, 6000.0f }) { const auto x = r.run (sine (1.0, f, 0.2f)); ok = ok && std::abs (tone (x, f, 0.4, 0.9) - tone (sine (1.0, f, 0.2f), f, 0.4, 0.9) - EasyEq::curve (v, f)) < 0.4; } }
        check (worst < 0.3f, "each word lifts its own part by what it says"); check (ok, "the picture matches the sound"); r.neutral(); r.set ("lowcut", 200); check (tone (r.run (sine (1.0, 50, 0.3f)), 50, 0.4, 0.9) < -50.0, "Remove rumble removes it");
    }
    if (k == "EasySqueeze")
    {
        Buf in (2, (int) (SR * 4)); for (int i = 0; i < in.getNumSamples(); ++i) for (int c = 0; c < 2; ++c) in.setSample (c, i, (float) std::sin (0.06 * i) * ((int) (i / SR) % 2 ? 0.5f : 0.06f)); auto gap = [&] (const Buf& b) { return rms (b, 3.5, 3.95) - rms (b, 2.6, 2.95); }; r.set ("lows", 0); r.set ("amount", 80); const auto o = r.run (in); check (gap (o) < gap (in) - 6.0, "loud and quiet get closer: " + juce::String (gap (in), 1) + " to " + juce::String (gap (o), 1) + " dB"); r.set ("breathe", 100); check (gap (r.run (in)) > gap (o) + 1.0, "Your sound too brings some of it back");
    }
    if (k == "CarTest")
    {
        r.neutral(); r.set ("around", 0); check (tone (r.run (sine (1.0, 60, 0.3f)), 60, 0.4, 0.9) < -50.0, "a phone has no bass"); Buf side = sine (1.0, 1000, 0.3f); side.applyGain (1, 0, side.getNumSamples(), -1.0f); r.set ("mono", 1); check (rms (r.run (side), 0.3, 0.9) < -50.0, "One speaker shows what vanishes"); r.neutral(); const auto in = song (2.0, SR); r.proc.setNonRealtime (true); check (diffDb (in, r.run (in)) < -100.0, "it turns itself off when you export"); r.set ("safe", 0); check (diffDb (in, r.run (in)) > -20.0, "unless you tell it not to"); r.proc.setNonRealtime (false);
    }
    if (k == "MakeRoom")
    {
        MakeRoom::board()[31].always = false; MakeRoom::board()[31].used = 0; MakeRoom::board()[31].group = -1; Rig sing (e); sing.set ("role", 1); r.set ("amount", 80); r.set ("where", 0); const auto v = voice (4.0, SR), music = song (4.0, SR); Buf out (2, music.getNumSamples()); r.run (Buf (2, 512)); sing.run (Buf (2, 512));
        auto both = [&] (bool with) { for (auto* q : { &r, &sing }) { q->proc.prepareToPlay (SR, 256); } for (int s = 0; s + 256 <= music.getNumSamples(); s += 256) { Buf a (2, 256), b (2, 256); for (int c = 0; c < 2; ++c) { a.copyFrom (c, 0, v, c, s, 256); b.copyFrom (c, 0, music, c, s, 256); } if (! with) a.clear(); juce::MidiBuffer m; sing.proc.processBlock (a, m); r.proc.processBlock (b, m); for (int c = 0; c < 2; ++c) out.copyFrom (c, s, b, c, 0, 256); } return out; };
        const auto alone = both (false), moved = both (true); check (diffDb (music, alone) < -60.0, "without singing the music is untouched"); check (rms (moved) < rms (alone) - 0.7, "with singing the music steps back " + juce::String (rms (alone) - rms (moved), 1) + " dB in all"); sing.set ("group", 2); check (diffDb (alone, both (true)) < -40.0, "a copy in another team is ignored");
        check (diffDb (v, sing.run (v)) < -120.0, "the vocal copy does not change the vocal");
    }
    if (k == "PitchMirror")
    {
        auto& p = dynamic_cast<PitchMirror&> (*r.proc.engine); auto score = [&] (double hz) { p.clear = true; r.run (buzz (3.0, hz, 0.3f)); return p.score(); }; const int good = score (220.0), bad = score (220.0 * std::pow (2.0, 0.45 / 12.0)); check (good > 95 && bad < 20, "in tune scores " + juce::String (good) + "%, out of tune scores " + juce::String (bad) + "%"); check (std::abs (p.here.load() - 57.45f) < 0.12f, "it reads the exact note"); r.set ("guide", 100); r.set ("voice", 0); check (std::abs (cents (r.run (buzz (3.0, 226.0, 0.3f)), 220, 1.5, 2.9)) < 3.0, "the guide plays the right note, not yours");
    }
    if (k == "VibeMatch")
    {
        auto& m = dynamic_cast<VibeMatch&> (*r.proc.engine); const auto mine = song (10.0, SR); auto goal = mine; for (int c = 0; c < 2; ++c) { Filter a, b; a.set (SR, 150.0f, 0.7f); b.set (SR, 5000.0f, 0.6f); for (int i = 0; i < goal.getNumSamples(); ++i) goal.setSample (c, i, b.bell (a.bell (goal.getSample (c, i), 2.0f), 0.5f) * 0.6f); }
        auto f = outDir.getChildFile ("vibe goal.wav"); writeWavFile (goal, SR, f); std::atomic<bool> stop { false }; check (m.learn (f, stop) && m.songName() == "vibe goal", "it reads your song"); f.deleteFile(); r.set ("target", 0); r.set ("amount", 100); r.set ("loud", 100); r.set ("detail", 100); r.set ("most", 12); r.set ("wide", 0); const auto o = r.run (mine);
        auto off = [&] (const Buf& x) { VibeMatch::Vibe a, b; for (int q = 0; q < 2; ++q) { SpectrumBox s; s.prepare (SR, 2); const auto& src = q ? goal : x; for (int i = (int) (SR * 5); i + 512 <= src.getNumSamples(); i += 512) { float l[512], w[512]; std::copy_n (src.getReadPointer (0, i), 512, l); std::copy_n (src.getReadPointer (1, i), 512, w); s.process (l, w, 512, [&] (auto& y, auto& z) { (q ? b : a).hear (y, z, SR, 0.0); }); } } double e2 = 0; for (int q = 2; q < 22; ++q) e2 += std::abs (a.db (q) - b.db (q)); return e2 / 20.0; };
        const double was = off (mine), now = off (o); check (now < was * 0.35 && now < 1.5, "your song moves to its balance: " + juce::String (was, 1) + " dB away before, " + juce::String (now, 1) + " after"); juce::MemoryBlock mb; r.proc.getStateInformation (mb); Rig q (e); q.proc.setStateInformation (mb.getData(), (int) mb.getSize()); check (dynamic_cast<VibeMatch&> (*q.proc.engine).songName() == "vibe goal", "the match is saved with the project");
    }
    if (k == "KeyBuddy")
    {
        auto& b = dynamic_cast<KeyBuddy&> (*r.proc.engine); r.run (song (12.0, SR)); auto a = b.think(); check (a.ok && a.key == 9 && a.minor, "it hears A minor: " + lab::keyName (a.key, a.minor)); check (std::abs (a.bpm - 120.0) < 1.0, "and 120 BPM: " + juce::String (a.bpm, 1)); check (std::abs (a.cents) < 6.0f, "and normal tuning: " + juce::String (a.cents, 1) + " cents"); b.again = true; r.run (sine (0.1, 100, 0.0f)); auto s = song (12.0, SR * std::pow (2.0, -0.3 / 12.0)); r.run (s); a = b.think(); check (std::abs (a.cents - 30.0f) < 8.0f, "a song 30 cents sharp reads " + juce::String (a.cents, 1));
        r.set ("hum", 100); r.set ("yours", 0); r.set ("key", 4); check (std::abs (cents (r.run (song (2.0, SR)), noteToHz (51), 0.8, 1.9)) < 2.0, "the hum is the key note");
    }
    if (k == "SpeedShop")
    {
        auto& s = dynamic_cast<SpeedShop&> (*r.proc.engine); auto f = outDir.getChildFile ("shop test.wav"), out = outDir.getChildFile ("shop out.wav"); writeWavFile (sine (6.0, 1000, 0.3f), SR, f); check (s.open (f), "it opens a song"); for (const char* q : { "reverb", "bass", "shine", "tape", "dust", "wide", "pitch" }) r.set (q, 0); s.playing = true; const Buf none (2, (int) SR * 3);
        r.set ("speed", 80); check (std::abs (cents (r.run (none), 800, 1.0, 2.8)) < 2.0, "slower is lower"); s.go = true; r.set ("keep", 1); check (std::abs (cents (r.run (none), 1000, 1.0, 2.8)) < 6.0, "unless you keep the pitch"); s.playing = false; r.run (none); check (rms (r.run (none), 0.5, 2.9) < -80.0, "Stop stops it");
        std::atomic<float> done { 0 }; std::atomic<bool> stop { false }; r.set ("keep", 0); check (SpeedShop::render (s.getSong(), valuesOf (r.proc), out, done, stop), "it makes the whole song"); juce::AudioBuffer<float> x; readSound (out, x, SR, 60.0); check (std::abs (x.getNumSamples() / SR - (6.0 / 0.8 + 0.3)) < 0.05 && std::abs (cents (x, 800, 1.0, 6.0)) < 2.0, "with the right length and pitch"); f.deleteFile(); out.deleteFile();
    }
    if (k == "LyricPad")
    {
        const auto& b = WordBook::get(); check (b.size() > 50000, juce::String ((int) b.size()) + " words"); check (b.lineSyllables ("I'm in love with a beautiful robot") == 10, "it counts 10 syllables in a line of 10"); check (b.lineSyllables ("runnin' through the city, ayyy!") == 7 && b.lineSyllables ("") == 0, "slang and empty lines work"); const auto h = b.rhymes ("heart", false, 24), n = b.rhymes ("love", true, 60); check (h.contains ("apart") && h.contains ("start") && ! h.contains ("heart"), "heart rhymes with " + h.joinIntoString (", ").substring (0, 60)); check (n.size() > 5 && ! n.contains ("above"), "love nearly rhymes with " + n.joinIntoString (", ").substring (0, 60)); check (b.rhymes ("xqzt", false, 9).isEmpty(), "a made up word is safe");
        auto& p = dynamic_cast<LyricPad&> (*r.proc.engine); p.setText (juce::String::fromUTF8 ("line one\nd\xc3\xa9j\xc3\xa0 vu\n<b> & \"quotes\"")); juce::MemoryBlock mb; r.proc.getStateInformation (mb); Rig q (e); q.proc.setStateInformation (mb.getData(), (int) mb.getSize()); check (dynamic_cast<LyricPad&> (*q.proc.engine).getText() == p.getText(), "your lyrics are saved with the project"); r.set ("click", 100); r.set ("song", 0); const auto o = r.run (Buf (2, (int) SR * 2)); check (rms (o, 0.5, 0.52) > -25.0 && rms (o, 0.6, 0.95) < -60.0, "the click lands on the beat"); r.run (Buf (2, 4800), 512, SR, {}, 9.0); check (p.now == 1, "it follows your song line by line");
    }
    if (k == "NoteSurgeon")
    {
        auto& s = dynamic_cast<NoteSurgeon&> (*r.proc.engine); static const double sung[8] = { 220, 220, 261.6, 246.9, 220, 196, 174.6, 196 }; auto hzToNote = [] (double hz) { return (float) (69.0 + 12.0 * std::log2 (hz / 440.0)); };
        // Listens to the result the same way the plugin does.
        auto heard = [&] (const Buf& b, double from, double to) { notes::Take t; t.rate = SR; for (int c = 0; c < 2; ++c) t.audio[c].assign (b.getReadPointer (c), b.getReadPointer (c) + b.getNumSamples()); notes::study (t); return notes::middlePitch (t, t.frameAt (from), t.frameAt (to)); };
        auto hush = [] (double sec) { Buf x (2, (int) (sec * SR)); x.clear(); return x; };
        auto where = [] (const Buf& x, const Buf& y) { int at = 0; float big = 0.0f; for (int q = 0; q < std::min (x.getNumSamples(), y.getNumSamples()); ++q) if (std::abs (x.getSample (0, q) - y.getSample (0, q)) > big) { big = std::abs (x.getSample (0, q) - y.getSample (0, q)); at = q; } return " (most at " + juce::String (at / SR, 4) + " s: " + juce::String (big, 5) + ")"; };
        const auto in = voice (12.0); const auto first = s.sheet(); const int count = (int) first->notes.size(); float worst = 0.0f; double late = 0.0; int found = 0;
        for (int l = 0; l < 7; ++l) for (int q = 0; q < 4; ++q) { const double at = l * 1.7 + q * 0.3 + 0.05; if (at + 0.25 > 12.0) continue; for (auto& n : first->notes) if (std::abs (n.s0 - at) < 0.06) { ++found; worst = std::max (worst, std::abs (n.found - hzToNote (sung[q + 4 * (l % 2)]))); late = std::max (late, std::abs (n.s0 - at)); break; } }
        check (count == 29 && found == 28, "it finds " + juce::String (found) + " of 28 whole notes, and " + juce::String (count - found) + " that is cut off at the end"); check (worst < 0.12f && late < 0.03, "their pitch is right within " + juce::String (worst * 100.0f, 0) + " cents and their start within " + juce::String (late * 1000.0, 0) + " ms");
        r.proc.setCurrentProgram (1); const auto plainRun = r.run (in); check (diffDb (in, plainRun) < -90.0, "with no edits it is your own voice, " + juce::String (diffDb (in, plainRun), 0) + " dB off");
        s.edit ([] (std::vector<notes::Note>& x) { x[1].pitch = 64.0f; x[2].pitch = 69.0f; x[3].pitch = 52.0f; }); const auto moved = r.run (in); const float a = heard (moved, 0.36, 0.59), b = heard (moved, 0.66, 0.89), c = heard (moved, 0.96, 1.19); check (std::abs (a - 64) < 0.1f && std::abs (b - 69) < 0.1f && std::abs (c - 52) < 0.1f, "moved notes land on their new pitch: " + juce::String (a, 2) + " " + juce::String (b, 2) + " " + juce::String (c, 2)); writeWav (moved, "NoteSurgeon moved");
        { Buf x (2, (int) (2.0 * SR)), y (2, (int) (2.0 * SR)); for (int q = 0; q < 2; ++q) { x.copyFrom (q, 0, in, q, (int) (1.9 * SR), x.getNumSamples()); y.copyFrom (q, 0, moved, q, (int) (1.9 * SR), x.getNumSamples()); } check (diffDb (x, y) < -90.0, "the rest is not touched"); }
        check (s.undo() && ! s.sheet()->notes[1].changed() && s.redo() && s.sheet()->notes[1].pitch > 63.9f && s.undo(), "undo and redo work");
        // Later and longer.
        s.edit ([&] (std::vector<notes::Note>& x) { NoteSurgeon::Picked p (x.size(), false); p[3] = true; NoteSurgeon::slide (x, p, 0.2, *first->take); }); { const auto o = r.run (in); check (rms (o, 1.27, 1.40) > -40.0 && rms (o, 1.3, 1.38) > rms (in, 1.3, 1.38) + 20.0 && std::abs (heard (o, 1.17, 1.38) - hzToNote (246.9)) < 0.15f, "a note can move in time"); } s.undo();
        s.edit ([&] (std::vector<notes::Note>& x) { NoteSurgeon::stretch (x, 3, false, 0.25, *first->take); }); { const auto o = r.run (in); check (rms (o, 1.25, 1.35) > -40.0 && std::abs (heard (o, 1.0, 1.4) - hzToNote (246.9)) < 0.15f, "a note can get longer and keep its pitch"); } s.undo();
        s.edit ([] (std::vector<notes::Note>& x) { x[2].size = 7.0f; }); { const auto o = r.run (in); check (std::abs (heard (o, 0.66, 0.89) - hzToNote (261.6)) < 0.15f && diffDb (in, o) > -25.0, "a tiny voice keeps its note"); } s.undo();
        s.edit ([] (std::vector<notes::Note>& x) { x[2].mute = true; }); check (rms (r.run (in), 0.68, 0.88) < -70.0, "mute is silent"); s.undo();
        r.set ("harmony", 4); r.set ("harmlevel", 100); r.set ("lead", 0); { const auto o8 = r.run (in); writeWav (o8, "NoteSurgeon octave"); const float up = heard (o8, 0.66, 0.89) - hzToNote (261.6); check (std::abs (up - 12.04f) < 0.15f, "the octave singer sings " + juce::String (up, 2) + " up"); } r.set ("harmony", 1); check (std::abs (heard (r.run (in), 0.66, 0.89) - 64.04f) < 0.15f, "the third above C in A minor is E"); r.proc.setCurrentProgram (1);
        r.set ("robot", 100); { const auto o = r.run (in); notes::Take t; t.rate = SR; for (int q = 0; q < 2; ++q) t.audio[q].assign (o.getReadPointer (q), o.getReadPointer (q) + o.getNumSamples()); notes::study (t); float lo = 200, hi = 0; for (int f = 134; f < 176; ++f) { lo = std::min (lo, t.pitch[(size_t) f]); hi = std::max (hi, t.pitch[(size_t) f]); } check (hi - lo < 0.06f, "Robot is a straight line, " + juce::String ((hi - lo) * 100.0f, 0) + " cents wide"); } r.proc.setCurrentProgram (1);
        check (s.cut (2, 0.78) && (int) s.sheet()->notes.size() == count + 1 && diffDb (in, r.run (in)) < -90.0 && s.join (2) && (int) s.sheet()->notes.size() == count, "cut and glue change nothing you can hear"); s.undo(); s.undo();
        { juce::Random g (3); auto v = NoteSurgeon::liveOf (valuesOf (r.proc).data()); bool in2 = true; for (int q = 0; q < 20; ++q) { s.newTune (NoteSurgeon::Picked ((size_t) count, true), v, g); for (auto& n : s.sheet()->notes) in2 = in2 && n.pitch > 40.0f && n.pitch < 75.0f && std::abs (n.pitch - notes::nearestInKey (n.pitch, 9, 1)) < 0.001f; } check (in2, "New tune stays in key and in reach"); auto m = s.midi (v, s.gridOf (valuesOf (r.proc))); int ons = 0; for (auto* q : *m.getTrack (0)) ons += q->message.isNoteOn() ? 1 : 0; check (ons == count, "the MIDI has every note"); }
        const auto tune = r.run (in); writeWav (tune, "NoteSurgeon new tune"); { auto o = s.render (valuesOf (r.proc)); const auto whole = o.getNumSamples(); o.setSize (2, whole - 1000, true); check (std::abs (whole / SR - 12.0) < 0.01 && diffDb (tune, o) < -60.0, "Drag vocal gives the same sound, " + juce::String (diffDb (tune, o), 0) + " dB off" + where (tune, o)); }
        { const auto others = NoteSurgeon::folder().findChildFiles (juce::File::findFiles, false, "*.wav"); juce::MemoryBlock mb; r.proc.getStateInformation (mb); Rig q (e, false); q.proc.setStateInformation (mb.getData(), (int) mb.getSize()); auto& z = dynamic_cast<NoteSurgeon&> (*q.proc.engine); z.waitUntilReady(); check (z.status == NoteSurgeon::Ready && diffDb (tune, q.run (in)) < -45.0, "your edits come back with the project, " + juce::String (diffDb (tune, q.run (in)), 0) + " dB off");
          // The recording got lost.
          for (auto& f : NoteSurgeon::folder().findChildFiles (juce::File::findFiles, false, "*.wav")) if (! others.contains (f)) f.deleteFile();      // only the one this test made
          Rig l (e, false); l.proc.setStateInformation (mb.getData(), (int) mb.getSize()); auto& y = dynamic_cast<NoteSurgeon&> (*l.proc.engine); y.waitUntilReady(); check (y.status == NoteSurgeon::Lost && diffDb (in, l.run (in)) < -100.0, "a missing recording lets your track through"); juce::MemoryBlock again; l.proc.getStateInformation (again); y.learnBuffer (in, SR); check ((int) y.sheet()->notes.size() == count && diffDb (tune, l.run (in)) < -50.0, "and listening again brings your edits back"); juce::ignoreUnused (again); }
        {   // A pretend mouse in the real window.
            Rig q (e); auto& z = dynamic_cast<NoteSurgeon&> (*q.proc.engine); auto win = z.createExtra (q.proc); auto& pad = dynamic_cast<NoteSurgeon::Panel&> (*win); pad.setSize (1036, 576); q.proc.setCurrentProgram (1);
            auto event = [&] (juce::Point<float> p, juce::Point<float> from, bool moved2, int mods, int clicks = 1) { return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), p, juce::ModifierKeys (mods | juce::ModifierKeys::leftButtonModifier), 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &pad, &pad, juce::Time(), from, juce::Time(), clicks, moved2); };
            auto drag = [&] (juce::Point<float> p, juce::Point<float> by, int mods = 0) { pad.mouseDown (event (p, p, false, mods)); for (int go = 1; go <= 8; ++go) pad.mouseDrag (event (p + by * ((float) go / 8.0f), p, true, mods)); pad.mouseUp (event (p + by, p, true, mods)); };
            auto n = [&] (int w) { return z.sheet()->notes[(size_t) w]; }; auto spot = [&] (int w, float x) { const auto bx = pad.noteBox (w); return juce::Point<float> (bx.getX() + bx.getWidth() * x, bx.getCentreY()); }; pad.noteBox (0); const float row = std::abs (pad.noteBox (2).getCentreY() - pad.noteBox (0).getCentreY()) / 3.0f;
            drag (spot (0, 0.5f), { 0, -row * 7 }); check (std::abs (n (0).pitch - 64.0f) < 0.01f && ! n (1).changed(), "drag up 7 rows moves A to E (" + juce::String (n (0).pitch, 2) + ")"); z.undo(); check (! n (0).changed(), "one undo takes the whole drag back");
            drag (spot (3, 0.5f), { 60, 0 }); check (n (3).o0 > n (3).s0 + 0.1 && ! n (2).changed() && std::abs ((n (3).o1 - n (3).o0) - (n (3).s1 - n (3).s0)) < 0.001, "drag sideways moves it later"); z.undo();
            pad.pickTool (NoteSurgeon::Panel::Length); drag (spot (3, 0.9f), { 40, 0 }); check (n (3).o1 > n (3).s1 + 0.1 && std::abs (n (3).o0 - n (3).s0) < 0.001, "Length pulls the end"); z.undo();
            pad.pickTool (NoteSurgeon::Panel::Bend); drag (spot (1, 0.9f), { 0, row * 5 }); drag (spot (2, 0.1f), { 0, row * 3 }); check (std::abs (n (1).bendOut + 5) < 0.01f && std::abs (n (2).bendIn + 3) < 0.01f, "Bend falls off the end and slides into the start");
            pad.pickTool (NoteSurgeon::Panel::Wobble); drag (spot (4, 0.5f), { 0, -150 }); check (std::abs (n (4).wobble - 2.5f) < 0.02f, "Wobble up is more vibrato"); pad.pickTool (NoteSurgeon::Panel::Drift); drag (spot (5, 0.5f), { 0, 200 }); check (n (5).drift < 0.01f, "Drift down is straight"); pad.pickTool (NoteSurgeon::Panel::Size); drag (spot (6, 0.5f), { 0, -60 }); check (std::abs (n (6).size - 5) < 0.02f, "Voice size up is tiny"); pad.pickTool (NoteSurgeon::Panel::Loud); drag (spot (7, 0.5f), { 0, 80 }); check (std::abs (n (7).gain + 10) < 0.02f, "Loudness down is quieter");
            pad.pickTool (NoteSurgeon::Panel::Cut); const auto had = z.sheet()->notes.size(); drag (spot (8, 0.5f), {}); check (z.sheet()->notes.size() == had + 1, "Cut makes two notes"); drag (spot (8, 0.999f), {}); check (z.sheet()->notes.size() == had, "and glues them again");
            pad.pickTool (NoteSurgeon::Panel::Move); { const auto a0 = pad.noteBox (9).getUnion (pad.noteBox (11)).expanded (3.0f); drag (a0.getTopLeft(), a0.getBottomRight() - a0.getTopLeft()); drag (spot (10, 0.5f), { 0, -row * 12 }); check (n (9).pitch > 60 && n (10).pitch > 60 && n (11).pitch > 60 && ! n (8).changed() && ! n (12).changed(), "a box picks a few notes and they move together"); }
            pad.mouseDoubleClick (event (spot (10, 0.5f), {}, false, 0, 2)); check (! n (10).changed() && n (9).changed(), "a double click puts a note back"); drag (spot (12, 0.5f), { 0, -row * 2.4f }, juce::ModifierKeys::altModifier); check (std::abs (n (12).pitch - std::round (n (12).pitch)) > 0.05f, "Alt moves freely"); z.edit ([] (std::vector<notes::Note>& x) { x[13].stutter = 4; x[14].mute = true; });
            const auto o = q.run (in); check (finite (o) && o.getMagnitude (0, o.getNumSamples()) < 1.5f, "all of that together still sounds safe"); writeWav (o, "NoteSurgeon edited");
            std::unique_ptr<juce::AudioProcessorEditor> ed (q.proc.createEditorAndMakeActive()); ed->setSize (1400, 740); const auto image = ed->createComponentSnapshot (ed->getLocalBounds()); auto f = outDir.getChildFile ("window Note Surgeon 3.png"); f.deleteFile(); juce::FileOutputStream st (f); juce::PNGImageFormat().writeImageToStream (image, st);
            Rig empty (e, false); std::unique_ptr<juce::AudioProcessorEditor> ed2 (empty.proc.createEditorAndMakeActive()); ed2->setSize (1400, 740); const auto image2 = ed2->createComponentSnapshot (ed2->getLocalBounds()); auto f2 = outDir.getChildFile ("window Note Surgeon 4.png"); f2.deleteFile(); juce::FileOutputStream st2 (f2); juce::PNGImageFormat().writeImageToStream (image2, st2);
        }
        {   // An "oo": the second overtone is much louder than the note itself. This fools simple tuners.
            Buf oo (2, (int) SR); for (int i = 0; i < oo.getNumSamples(); ++i) for (int ch = 0; ch < 2; ++ch) { const double w = 6.283185307 * 293.66 * i / SR; oo.setSample (ch, i, 0.2f * (float) (0.13 * std::sin (w) + std::sin (2 * w) + 0.07 * std::sin (4 * w) + 0.035 * std::sin (5 * w))); }
            const float at = heard (oo, 0.2, 0.8); check (std::abs (at - 62.0f) < 0.1f, "a dark oo is heard as D, not an octave up (" + juce::String (at, 2) + ")");
        }
        {   // Five minutes of singing.
            const auto one = voice (60.0); Buf five (2, one.getNumSamples() * 5); for (int q = 0; q < 5; ++q) for (int c2 = 0; c2 < 2; ++c2) five.copyFrom (c2, q * one.getNumSamples(), one, c2, 0, one.getNumSamples()); Rig q (e, false); auto& z = dynamic_cast<NoteSurgeon&> (*q.proc.engine); const auto t0 = juce::Time::getMillisecondCounterHiRes(); z.learnBuffer (five, SR); const double took = (juce::Time::getMillisecondCounterHiRes() - t0) / 1000.0; check (took < 40.0 && z.sheet()->notes.size() > 600, "5 minutes of vocal takes " + juce::String (took, 1) + " s to learn, " + juce::String ((int) z.sheet()->notes.size()) + " notes");
        }
        {   // One breath with no gaps: A3, C4, B3, A3, with vibrato and slides.
            Buf l (2, (int) (3.2 * SR)); l.clear(); double ph = 0.0; float now = 57.0f; const float tune2[4] = { 57, 60, 59, 57 }; for (int i = 0; i < (int) (2.4 * SR); ++i) { const double t = i / SR; now += (tune2[(int) (t / 0.6)] - now) * (1.0f - std::exp (-1.0f / (float) (0.015 * SR))); ph += noteToHz (now + 0.35f * (float) std::sin (t * 35.0)) / SR; double x = 0.0; for (int h = 1; h <= 14; ++h) x += std::sin (6.283185307 * h * ph) / h * (h == 3 || h == 4 ? 1.5 : 1.0); const float env = (float) std::min ({ 1.0, t * 40.0, (2.4 - t) * 40.0 }); for (int ch = 0; ch < 2; ++ch) l.setSample (ch, i, (float) x * 0.15f * env); }
            Rig q (e, false); auto& z = dynamic_cast<NoteSurgeon&> (*q.proc.engine); z.learnBuffer (l, SR); const auto t = z.sheet(); juce::String got; for (auto& n : t->notes) got << juce::String (n.s0, 2) << "s=" << juce::String (n.found, 2) << " "; bool good = t->notes.size() == 4; for (size_t y = 0; y < 4 && good; ++y) good = std::abs (t->notes[y].found - tune2[y]) < 0.12f && std::abs (t->notes[y].s0 - 0.6 * (double) y) < 0.05; check (good, "it splits one long breath with vibrato into its 4 notes: " + got);
            q.proc.setCurrentProgram (1); check (diffDb (l, q.run (l)) < -90.0, "and leaves it alone until you change it"); q.set ("robot", 100); z.edit ([] (std::vector<notes::Note>& x) { x[1].pitch = 69.0f; }); auto halfway = [&] (float ms) { q.set ("glide", ms); const auto o = q.run (l); writeWav (o, "NoteSurgeon slide " + juce::String ((int) ms)); notes::Take u; u.rate = SR; for (int ch = 0; ch < 2; ++ch) u.audio[ch].assign (o.getReadPointer (ch), o.getReadPointer (ch) + o.getNumSamples()); notes::study (u); int n = 0; for (float p : u.pitch) n += p > 58.0f && p < 68.0f && std::abs (p - 59.0f) > 0.3f ? 1 : 0; return n; }; const int fast = halfway (0), slow = halfway (400); check (slow > fast + 20, "Slide makes slow slides: " + juce::String (fast * 5) + " ms against " + juce::String (slow * 5) + " ms");
        }
        {   // Listening through the DAW, from the middle of a song.
            Rig q (e, false); auto& z = dynamic_cast<NoteSurgeon&> (*q.proc.engine); q.proc.setCurrentProgram (1); q.proc.prepareToPlay (SR, 512); z.startListening(); Buf in1 (2, (int) SR * 6), in2 (2, (int) SR * 6); for (int ch = 0; ch < 2; ++ch) { in1.copyFrom (ch, 0, in, ch, 0, in1.getNumSamples()); in2.copyFrom (ch, 0, in, ch, in1.getNumSamples(), in2.getNumSamples()); } const auto o = q.run (in1, 512, SR, {}, 8.0); z.service(); q.run (in2, 512, SR, {}, 20.0); check (diffDb (in1, o) < -100.0, "you hear your track while it listens"); q.head.playing = false; q.run (hush (0.05), 512, SR, {}, 32.0); z.service(); z.waitUntilReady(); const auto t = z.sheet(); check (t != nullptr && (int) t->notes.size() == count && std::abs (t->take->ranges.front().from - 4.0) < 0.001 && std::abs (t->notes[0].s0 - 4.05) < 0.03, "it puts the notes where they are in the song"); check (z.foundKey == 21, "it hears A minor (" + juce::String (z.foundKey.load()) + ")");
            q.head.playing = true; { const auto again2 = q.run (in, 512, SR, {}, 8.0); const double off = diffDb (in, again2); check (off < -80.0, "and plays them in the same place, " + juce::String (off, 0) + " dB off" + where (in, again2)); } z.edit ([] (std::vector<notes::Note>& x) { x[2].pitch = 69.0f; }); check (std::abs (heard (q.run (in, 300, SR, {}, 8.0), 0.66, 0.89) - 69.0f) < 0.1f, "an edit works there"); check (diffDb (in, q.run (in, 512, SR, {}, 60.0)) < -100.0, "outside the recording your track passes through");
            q.head.playing = false; q.run (hush (0.05)); z.hearFrom (4.6, 4.9); const auto pr = q.run (hush (1.0)); check (rms (pr, 0.08, 0.25) > -40.0 && rms (pr, 0.5, 0.9) < -90.0, "you can hear one note while the DAW is stopped");
        }
    }
    if (k == "SadPiano")
    {
        for (const char* q : { "old", "room", "noise", "pad", "echo", "hold" }) r.set (q, 0);
        for (int q = 0; q < 5; ++q) { r.set ("kind", (float) q); float worst = 0; for (int note : { 40, 52, 60, 72, 84 }) worst = std::max (worst, (float) std::abs (cents (play (note, 1.5, 1.8, 0.8f), noteToHz ((float) note), 0.1, 1.2))); check (worst < 6.0f, juce::String (e.info().params[1].choices[(size_t) q]) + " is in tune, " + juce::String (worst, 1) + " cents at most"); }
        r.set ("kind", 0); const auto o = play (60, 0.5, 2.0, 0.8f); check (rms (o, 1.2, 1.9) < -55.0, "notes stop when you let go"); r.set ("hold", 100); check (rms (play (60, 0.5, 2.0, 0.8f), 1.2, 1.9) > rms (o, 1.2, 1.9) + 20.0, "Ring lets them ring"); r.set ("hold", 0); check (rms (play (60, 1.0, 1.0, 1.0f), 0.1, 0.5) > rms (play (60, 1.0, 1.0, 0.3f), 0.1, 0.5) + 6.0, "harder keys are louder");
    }
}

