// FxTests <folder> showcase6: Ezempic, the strings and the other modulators, one clip each.
static void showcase6()
{
    const double bpm = 160.0, beat = 60.0 / bpm * SR; using Set = std::vector<std::pair<const char*, float>>; const int len = (int) (16 * beat); const auto every = allPlugins();
    auto entryOf = [&] (const char* key) { for (auto& q : every) if (juce::String (q.key) == key) return q; std::cout << "!! no plugin " << key << std::endl; return every.front(); };
    auto level = [] (Buf b, double want) { const double now = std::max (rms (b), rms (b, 0, 1.0e9, 1)); b.applyGain ((float) std::pow (10.0, (want - now) / 20.0)); return b; };
    auto save = [&] (Buf b, const juce::String& name, double want = -17.0) { b = level (std::move (b), want); const float m = b.getMagnitude (0, b.getNumSamples()); if (m > 0.95f) b.applyGain (0.95f / m); const int n = b.getNumSamples(); for (int c = 0; c < 2; ++c) { b.applyGainRamp (c, 0, 200, 0.0f, 1.0f); b.applyGainRamp (c, n - 2000, 2000, 1.0f, 0.0f); } writeWav (b, "six " + name); };
    auto both = [] (Buf a, const Buf& b) { for (int c = 0; c < 2; ++c) a.addFrom (c, 0, b, c, 0, std::min (a.getNumSamples(), b.getNumSamples())); return a; };
    auto fx = [&] (const char* key, int preset, const Buf& in, Set s = {}) { return playPlugin ({ key, preset, s }, 16, bpm, &in); };
    const int roots[] = { 57, 53, 60, 55 }; Tune pad (beat); for (int q = 0; q < 4; ++q) for (int k : { 0, roots[q] == 57 ? 3 : 4, 7 }) pad.add (roots[q] + k, q * 4, 3.95, 0.8f);
    const auto saws = level (playPlugin ({ "IdolSynth", 0, {} }, 16, bpm, nullptr, 0, pad.m), -16), piano = level (playPlugin ({ "SadPiano", 0, {} }, 16, bpm, nullptr, 0, pad.m), -16), drums = level (playPlugin ({ "BreakMachine", 5, {} }, 16, bpm), -16);
    // A robot sings. Then it is made wide and thick on purpose, for Ezempic.
    Buf vocal (2, len); { Rig r (entryOf ("RobotPopstar")); for (auto* q : { "echo", "room", "friends" }) r.set (q, 0); r.set ("letters", 80); dynamic_cast<RobotPopstar&> (*r.proc.engine).setText ("the lights are loud and the room is bright"); r.head.bpm = bpm; Tune t (beat); int k = 0; const double at[] = { 0, 1, 2.5, 3.5, 5.5, 6.5, 7.5, 8.5, 10 }; for (int q : { 57, 60, 60, 64, 62, 60, 60, 62, 64 }) { t.add (q, at[k], k == 8 ? 4.0 : at[k + 1] - at[k] - 0.05); ++k; } vocal = level (r.run (Buf (2, len), 480, SR, t.m, 0), -17); }
    Buf wide (vocal); { Filter f; f.set (SR, 240, 0.7f); for (int i = 0; i < len; ++i) { const float x = 0.5f * (vocal.getSample (0, i) + vocal.getSample (1, i)), y = x + 1.9f * f.bandpass (x), late = i > 860 ? 0.5f * (vocal.getSample (0, i - 860) + vocal.getSample (1, i - 860)) : 0.0f; wide.setSample (0, i, 0.6f * (y + 0.6f * late)); wide.setSample (1, i, 0.6f * (y - 0.6f * late)); } } wide = level (wide, -17);
    save (vocal, "dry-vocal"); save (wide, "dry-wide"); save (saws, "dry-saws"); save (piano, "dry-piano"); save (drums, "dry-drums");
    { Rig r (entryOf ("Ezempic")); auto& z = dynamic_cast<Ezempic&> (*r.proc.engine); r.head.bpm = bpm; r.set ("dose", 75); save (r.run (wide, 480), "Ezempic"); std::cout << "weight " << z.before.load() << " to " << z.after.load() << std::endl; }
    save (fx ("Ezempic", 2, wide), "Ezempic hyperpop"); save (fx ("Ezempic", 7, wide), "for msg");
    // Strings. One plugin pulls, the other one is moved.
    struct Knot { const char* id; int string; float reach; };
    auto moved = [&] (const char* key, int preset, const Buf& in, Set s, std::vector<Knot> knots) { Rig r (entryOf (key)); r.proc.setCurrentProgram (preset); for (auto& [id, v] : s) r.set (id, v); for (auto& q : knots) { if (! r.proc.canTie (r.proc.slotOf (q.id))) std::cout << "!! " << key << " has no knob " << q.id << std::endl; r.proc.tie (r.proc.slotOf (q.id), q.string, q.reach); } r.head.bpm = bpm; return r.run (in, 480); };
    const Set filter { { "amount", 0 }, { "cutoff", 220 }, { "bite", 55 }, { "dirt", 15 } }; save (moved ("Wobble", 0, saws, filter, {}), "string off");
    { Rig p (entryOf ("PuppetStrings")); p.proc.setCurrentProgram (3); p.head.bpm = bpm; p.run (drums, 480); save (moved ("Wobble", 0, saws, filter, { { "cutoff", 0, 0.75f } }), "PuppetStrings"); }
    { Rig p (entryOf ("Copycat")); p.proc.setCurrentProgram (2); p.set ("here", 0); p.head.bpm = bpm; p.run (drums, 480); const auto d = level (drums, -19); save (both (d, level (saws, -18)), "copycat off"); save (both (d, moved ("Wobble", 0, level (saws, -14), { { "amount", 0 }, { "cutoff", 300 }, { "bite", 40 }, { "dirt", 0 } }, { { "cutoff", 1, 0.7f } })), "Copycat"); }
    { Rig p (entryOf ("ChaosGoblin")); p.set ("speed", 5); p.head.bpm = bpm; p.run (drums, 480); save (moved ("PixelCrush", 0, drums, { { "amount", 0 } }, { { "amount", 2, 1.0f } }), "ChaosGoblin"); }
    { Rig p (entryOf ("OneFinger")); p.set ("climb", 3); p.head.bpm = bpm; p.run (drums, 480); save (moved ("DreamVerb", 0, moved ("Wobble", 0, saws, filter, { { "cutoff", 3, 0.8f } }), { { "amount", 10 } }, { { "amount", 3, 0.6f }, { "output", 4, -0.12f } }), "OneFinger"); }
    save (fx ("GroupHug", 2, piano), "GroupHug"); save (fx ("Jitters", 1, vocal), "Jitters"); save (fx ("WashingMachine", 2, saws), "WashingMachine"); save (fx ("StaticShock", 1, vocal, { { "amount", 60 } }), "StaticShock"); save (fx ("LavaLamp", 0, saws, { { "amount", 85 }, { "heat", 70 } }), "LavaLamp");
}
