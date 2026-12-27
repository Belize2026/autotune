// FxTests <folder> jukebox [Plugin]: every preset of every instrument plays a small tune, and each instrument plays once with a beat.
struct Part { const char* role; int up = 0; double bpm = 150; std::vector<std::pair<const char*, float>> set {}; };

static void jukebox (const juce::String& which)
{
    using Set = std::vector<std::pair<const char*, float>>; constexpr double kLong = 16.0;
    struct N { int note; double at, len; };
    static const std::vector<N> hook { { 76, 0, 0.6 }, { 76, 0.75, 0.6 }, { 74, 1.5, 0.45 }, { 72, 2, 0.45 }, { 74, 2.5, 0.45 }, { 76, 3, 0.8 }, { 77, 4, 0.6 }, { 76, 4.75, 0.6 }, { 74, 5.5, 0.45 }, { 72, 6, 0.45 }, { 69, 6.5, 1.3 },
                                       { 79, 8, 0.6 }, { 79, 8.75, 0.6 }, { 76, 9.5, 0.45 }, { 74, 10, 0.45 }, { 76, 10.5, 0.45 }, { 79, 11, 0.8 }, { 81, 12, 0.6 }, { 79, 12.75, 0.6 }, { 76, 13.5, 0.45 }, { 74, 14, 1.8 } };
    static const std::vector<N> soft { { 69, 0, 1.4 }, { 72, 1.5, 0.45 }, { 76, 2, 1.9 }, { 77, 4, 1.4 }, { 76, 5.5, 0.45 }, { 72, 6, 1.9 }, { 79, 8, 1.4 }, { 76, 9.5, 0.45 }, { 72, 10, 1.9 }, { 74, 12, 0.9 }, { 71, 13, 0.9 }, { 74, 14, 1.9 } };
    static const int roots[] = { 57, 53, 60, 55 }; const int parallel[] = { 57, 60, 62, 55 };      // Am F C G, and rave chords that all have the same shape
    auto third = [] (int r) { return r == 57 ? 3 : 4; };

    auto write = [&] (Tune& t, const juce::String& role, int up)
    {
        auto lineOf = [&] (const std::vector<N>& l, int more, double gate, float vel) { for (auto& n : l) t.add (n.note + up + more, n.at, n.len * gate, vel); };
        auto low = [&] (std::initializer_list<double> hits, double len, bool jump) { for (int b = 0; b < 4; ++b) { int k = 0; for (double h : hits) { t.add (roots[b] + up + (jump && k % 3 == 2 ? 12 : 0), b * 4 + h, len, 0.95f); ++k; } } };
        auto chord = [&] (double step, double len, float vel) { for (double b = 0; b < kLong - 0.01; b += step) { const int r = roots[(int) (b / 4) % 4]; for (int q : { 0, third (r), 7 }) t.add (r + up + q, b, len, vel); } };
        if (role == "hook") lineOf (hook, 0, 1.0, 0.9f);
        else if (role == "bounce") lineOf (hook, 0, 0.45, 0.9f);
        else if (role == "soft") lineOf (soft, 0, 1.0, 0.75f);
        else if (role == "both") { lineOf (hook, 0, 1.0, 0.95f); chord (4, 3.8, 0.55f); }
        else if (role == "song") { for (int b = 0; b < 4; ++b) { t.add (roots[b] + up - 12, b * 4, 3.9, 0.6f); int k = 0; for (int q : { 0, 7, 12, third (roots[b]) + 12 }) t.add (roots[b] + up + q, b * 4 + k++, 1.6, 0.42f); } lineOf (soft, 12, 1.0, 0.7f); }
        else if (role == "pad") chord (4, 3.9, 0.8f);
        else if (role == "stabs") for (int b = 0; b < 4; ++b) for (double h : { 0.0, 0.75, 1.5, 2.5, 3.25 }) for (int q : { 0, third (roots[b]), 7, 12 }) t.add (roots[b] + up + q, b * 4 + h, 0.4, 0.9f);
        else if (role == "strings") chord (0.5, 0.25, 0.8f);
        else if (role == "arp") for (int b = 0; b < 4; ++b) for (int k = 0; k < 16; ++k) { const int s[] = { 0, 7, 12, 12 + third (roots[b]), 19, 12, 7, 12 }; t.add (roots[b] + up + s[k % 8], b * 4 + k * 0.25, 0.22, k % 4 == 0 ? 0.95f : 0.7f); }
        else if (role == "pick") for (int b = 0; b < 4; ++b) for (int k = 0; k < 8; ++k) { const int s[] = { 0, 7, 12, 12 + third (roots[b]), 19, 12 + third (roots[b]), 12, 7 }; t.add (roots[b] + up + s[k], b * 4 + k * 0.5, 0.9, k == 0 ? 0.85f : 0.65f); }
        else if (role == "bass") low ({ 0, 0.75, 1.5, 2.5, 3.25 }, 0.5, true);
        else if (role == "long bass") low ({ 0, 1.5, 2.5 }, 0.95, false);
        else if (role == "offbeat") low ({ 0.5, 1.5, 2.5, 3.5 }, 0.4, false);
        else if (role == "808") for (auto& n : std::initializer_list<N> { { 57, 0, 1.4 }, { 57, 1.5, 0.45 }, { 69, 2.5, 1.4 }, { 53, 4, 1.4 }, { 53, 5.5, 0.45 }, { 65, 6.5, 1.4 }, { 60, 8, 1.4 }, { 60, 9.5, 0.45 }, { 72, 10.5, 0.7 }, { 67, 11.25, 0.7 }, { 55, 12, 2.4 }, { 67, 14.25, 1.7 } }) t.add (n.note + up, n.at, n.len, 0.95f);
        else if (role == "rave") for (int b = 0; b < 4; ++b) for (double h : { 0.0, 0.75, 1.5, 2.25, 3.0, 3.5 }) t.add (parallel[b] + up, b * 4 + h, 0.4, 0.95f);
        else if (role == "rave long") for (int b = 0; b < 4; ++b) t.add (parallel[b] + up, b * 4, 3.8, 0.9f);
        else if (role == "riff") for (int b = 0; b < 4; ++b) for (double h : { 0.0, 1.5, 3.0, 3.5 }) t.add (roots[b] + up, b * 4 + h, h < 2.0 ? 1.4 : 0.45, 1.0f);
        else if (role == "eighths") for (int b = 0; b < 4; ++b) for (int k = 0; k < 8; ++k) t.add (roots[b] + up, b * 4 + k * 0.5, 0.45, k % 4 == 0 ? 1.0f : 0.8f);
        else if (role == "chug") for (int b = 0; b < 4; ++b) for (int k = 0; k < 16; ++k) { const char* s = b % 2 == 0 ? "Xxx.xxX.xx.xX.X." : "Xxx.xxX.X...X.xx"; if (s[k] != '.') t.add ((b == 3 ? 55 : b == 1 ? 58 : 57) + up, b * 4 + k * 0.25, s[k] == 'X' ? 0.45 : 0.2, s[k] == 'X' ? 1.0f : 0.35f); }
        else if (role == "fingers") for (int b = 0; b < 4; ++b) { const int white[] = { 60, 69, 64, 71 }; t.add (white[b] + up, b * 4, 3.9, 0.85f); }
        else if (role == "happy fingers") for (int b = 0; b < 4; ++b) { const int white[] = { 60, 67, 69, 65 }; t.add (white[b] + up, b * 4, 3.9, 0.85f); }
        else if (role == "chops") { const int order[] = { 0, 0, 2, 3, 8, 8, 10, 5, 0, 1, 2, 2, 12, 13, 14, 15 }; for (int i = 0; i < 32; ++i) t.add (36 + order[i % 16], i * 0.5, 0.47, 0.9f); }
        else if (role == "pads") for (int b = 0; b < 16; b += 4) { for (double q : { 0.0, 0.75, 2.5 }) t.add (36, b + q, 0.5); for (double q : { 1.0, 3.0 }) t.add (37, b + q, 0.5); for (int q = 0; q < 8; ++q) t.add (38, b + q * 0.5, 0.25, 0.6f); t.add (b & 4 ? 50 : 48, b + 3.5, 0.4); t.add (b & 4 ? 51 : 49, b + 1.5, 0.4); }
        else if (role == "shots") { const int s[] = { 60, 60, 64, 67, 72, 67, 64, 60 }; for (int k = 0; k < 8; ++k) t.add (s[k] + up, k * 2, 1.0, 0.9f); }
        else if (role == "clicks") for (int b = 0; b < 4; ++b) for (int k = 0; k < 16; ++k) { const char* s = "a..bc.a.d.ba.ce."; if (s[k] != '.') t.add (60 + (s[k] - 'a') * 2 + up, b * 4 + k * 0.25, 0.2, k % 4 == 0 ? 0.95f : 0.7f); }
        else if (role == "drums") for (auto& n : std::initializer_list<N> { { 33, 0, 1 }, { 33, 1.5, 0.4 }, { 33, 2, 1 }, { 36, 3, 1 }, { 33, 4, 1 }, { 33, 5.5, 0.4 }, { 33, 6, 0.5 }, { 33, 6.5, 0.5 }, { 36, 7, 1 }, { 33, 8, 1 }, { 33, 9.5, 0.4 }, { 33, 10, 1 }, { 36, 11, 1 }, { 33, 12, 0.5 }, { 33, 12.5, 0.5 }, { 33, 13, 0.5 }, { 33, 13.5, 0.5 }, { 29, 14, 2 } }) t.add (n.note + up, n.at, n.len, 0.95f);
        else if (role == "fanfare") for (int q : { 0, 12 }) for (auto& n : std::initializer_list<N> { { 57, 0, 0.6 }, { 57, 0.75, 0.2 }, { 60, 1, 0.45 }, { 64, 1.5, 2.2 }, { 65, 4, 0.6 }, { 64, 4.75, 0.2 }, { 65, 5, 0.45 }, { 69, 5.5, 2.2 }, { 67, 8, 0.6 }, { 67, 8.75, 0.2 }, { 64, 9, 0.45 }, { 72, 9.5, 2.2 }, { 71, 12, 0.9 }, { 74, 13, 0.9 }, { 71, 14, 1.9 } }) t.add (n.note + up + q, n.at, n.len, 0.9f);
        else if (role == "harp") for (int b = 0; b < 4; ++b) { int k = 0; for (int q : { 0, 7, 12, 12 + third (roots[b]), 19, 24, 24 + third (roots[b]), 31 }) t.add (roots[b] + up + q, b * 4 + 0.25 * k++, 3.5, 0.75f); }
        else if (role == "horns") for (int b = 0; b < 4; ++b) for (int q : { 0, 7, 12 }) for (double h : { 0.0, 1.5, 2.0 }) t.add ((b == 0 ? 57 : b == 1 ? 58 : b == 2 ? 55 : 56) + up + q, b * 4 + h, h > 1.9 ? 1.9 : h < 0.1 ? 1.2 : 0.4, 1.0f);
        else if (role == "one key") t.add (60 + up, 0, 1.0, 1.0f);
        else if (role != "itself") std::cout << "!! no tune called " << role << std::endl;
    };

    const Set clean { { "vol5", 0 } };
    const std::vector<std::pair<const char*, std::vector<Part>>> book {
        { "IdolSynth", { { "both" }, { "hook" }, { "hook", -12 }, { "arp" }, { "stabs" }, { "pad" }, { "long bass", -12 }, { "bass", -12 }, { "hook", -12 }, { "pad", 12, 100 }, { "pad", 0, 110 }, { "hook", -12 }, { "pad" }, { "hook", -24 } } },
        { "DrumLab", { { "itself" }, { "itself", 0, 140 }, { "itself", 0, 160 }, { "itself", 0, 130 }, { "itself", 0, 145 }, { "itself", 0, 170 }, { "itself", 0, 150 }, { "itself", 0, 175 }, { "itself", 0, 140 }, { "itself", 0, 150 } } },
        { "DropMaker", { { "one key" }, { "one key" }, { "one key" }, { "one key" }, { "one key" }, { "one key" }, { "shots" }, { "one key" }, { "one key" }, { "itself" } } },
        { "HookMachine", { { "itself" }, { "itself", 0, 128 }, { "itself", 0, 150 }, { "itself", 0, 170 }, { "itself", 0, 140 }, { "itself", 0, 150 }, { "itself", 0, 165 }, { "itself", 0, 90 } } },
        { "SampleLab", { { "chops" }, { "itself" }, { "chops" }, { "chops" }, { "hook", -12 }, { "itself", 0, 160 }, { "itself", 0, 90 }, { "itself" } } },
        { "SceneGuitar", { { "riff", -12, 170 }, { "chug", -24, 130 }, { "pick", -12, 110 }, { "hook", -12 }, { "bass", -24 }, { "eighths", -12, 180 }, { "riff", -12, 140 } } },
        { "RaveBox", { { "rave", 0, 150 }, { "offbeat", 0, 155 }, { "rave", 0, 145 }, { "bass", 0, 135 }, { "rave", 0, 165 }, { "hook", -12, 155 }, { "eighths", 0, 150 }, { "rave long", 0, 140 } } },
        { "Idol808", { { "808", -24, 140 }, { "808", -24, 160 }, { "808", -24, 130 }, { "808", -24, 140 }, { "808", -24, 160 }, { "808", -24, 150 }, { "808", -24, 120 } } },
        { "AcidIdol", { { "itself", 0, 135 }, { "itself", 0, 150 }, { "itself", 0, 130 }, { "itself", 0, 165 }, { "itself", 0, 120 }, { "itself", 0, 140 } } },
        { "ToyBox", { { "soft", 0, 110 }, { "hook" }, { "bounce", -12, 120 }, { "pick", 0, 110 }, { "soft", 0, 90 }, { "soft", -12, 110 }, { "bass", 0, 130 }, { "pad", 12, 90 } } },
        { "RubberToys", { { "bounce", -12 }, { "bounce", -12 }, { "bounce", -24 }, { "hook", -12 }, { "bounce", -12, 170 }, { "shots", 0 }, { "bass", -24 }, { "bounce", -12, 120 } } },
        { "FakeSinger", { { "bounce", -12 }, { "hook", -12 }, { "soft", -12, 90 }, { "hook", -12, 145 }, { "hook", -12 }, { "soft", 0, 80 }, { "bounce", -12, 130 }, { "hook", -12, 120 } } },
        { "BreakMachine", { { "itself", 0, 160 }, { "itself", 0, 180 }, { "itself", 0, 165 }, { "itself", 0, 150 }, { "itself", 0, 100 }, { "itself", 0, 140 }, { "itself", 0, 150 } } },
        { "ChordBuddy", { { "fingers" }, { "happy fingers", 0, 130 }, { "fingers", 0, 90 }, { "fingers", 0, 150 }, { "fingers", 0, 90 }, { "fingers", 0, 110 } } },
        { "GameSounds", { { "shots" }, { "shots" }, { "shots" }, { "shots" }, { "shots" }, { "shots" }, { "shots" }, { "shots" } } },
        { "PadLab", { { "pads" }, { "pads", 0, 95 }, { "pads", 0, 160 }, { "pads", 0, 140 }, { "pads", 0, 150 }, { "pads", 0, 90 } } },
        { "SpeedShop", { { "" }, { "" }, { "" }, { "" }, { "" }, { "" } } },
        { "SadPiano", { { "song", 0, 85 }, { "song", 0, 100 }, { "song", 0, 75 }, { "stabs", 0, 145 }, { "song", 0, 90 }, { "song", 0, 95 } } },
        { "RobotPopstar", { { "sing", -12, 130 }, { "sing", 0, 130 }, { "sing", -12, 110 }, { "sing", -12, 100 }, { "sing chords", 0, 110 }, { "sing", 0, 110 }, { "sing", -12, 140 } } },
        { "Stardust", { { "pad", 0, 90 }, { "pad", 12, 80 }, { "pad", 0, 90 }, { "pad", 12, 90 }, { "pad", 0, 110 }, { "pad", 12, 90 } } },
        { "AnythingKeys", { { "bounce", -12 }, { "soft", -12, 110 }, { "arp" }, { "pad", 0, 90 }, { "hook", -12 }, { "soft", -12, 85 } } },
        { "FlipIt", { { "itself", 0, 150 }, { "itself", 0, 90 }, { "itself", 0, 170 }, { "itself", 0, 140 }, { "itself", 0, 150 }, { "itself", 0, 135 } } },
        { "ArpAttack", { { "itself", 0, 140 }, { "itself", 0, 150 }, { "itself", 0, 120 }, { "itself", 0, 150 }, { "itself", 0, 150 }, { "itself", 0, 110 }, { "itself", 0, 150 } } },
        { "MonsterGrowl", { { "long bass", -24, 150 }, { "long bass", -24, 140 }, { "long bass", -24, 150 }, { "long bass", -24, 120 }, { "bass", -24, 160 }, { "bass", -24, 150 }, { "long bass", -24, 140 } } },
        { "KickFactory", { { "itself", 0, 150, { { "play", 1 } } }, { "itself", 0, 145, { { "play", 1 } } }, { "itself", 0, 155, { { "play", 1 } } }, { "itself", 0, 180, { { "play", 1 } } }, { "itself", 0, 155, { { "play", 1 } } }, { "itself", 0, 140 }, { "itself", 0, 140, { { "play", 5 } } }, { "itself", 0, 150 } } },
        { "HatTrick", { { "itself", 0, 140 }, { "itself", 0, 150 }, { "itself", 0, 150 }, { "itself", 0, 130 }, { "itself", 0, 120 }, { "itself", 0, 160 } } },
        { "DramaQueen", { { "pad", 0, 80 }, { "pad", 0, 95 }, { "strings", 0, 140 }, { "pick", 0, 130 }, { "fanfare", 0, 120 }, { "pad", 0, 75 }, { "drums", 0, 120 }, { "harp", 0, 90 }, { "horns", -12, 110 } } },
        { "SlapHappy", { { "bass", -12, 125 }, { "bass", -12, 120 }, { "eighths", -12, 170 }, { "eighths", -12, 180 }, { "long bass", -12, 110 }, { "pick", -12, 100 }, { "bass", -12, 140 } } },
        { "StimToy", { { "clicks", 0, 120 }, { "clicks", 0, 170 }, { "clicks", 0, 90 }, { "clicks", 0, 90 }, { "clicks", 0, 130 }, { "steps", 0, 150 } } },
        { "SpecialInterest", { { "itself", 0, 150 }, { "itself", 0, 155 }, { "itself", 0, 140 }, { "itself", 0, 90 }, { "itself", 0, 150 }, { "itself", 0, 150 } } },
        { "LineThemUp", { { "itself", 0, 130 }, { "itself", 0, 140 }, { "itself", 0, 130 }, { "itself", 0, 140 }, { "itself", 0, 120 }, { "itself", 0, 90 } } },
        { "Synesthesia", { { "pad", 0, 100, { { "chord", 0 } } }, { "pad", 0, 90, { { "chord", 0 } } }, { "arp", 0, 140, { { "chord", 0 } } }, { "rave long", 0, 120, { { "key", 9 }, { "scale", 1 } } }, { "stabs", 0, 140, { { "chord", 0 } } }, { "pad", 0, 80, { { "chord", 0 } } } } } };

    auto level = [] (Buf b, double want) { const double now = std::max (rms (b), rms (b, 0, 1.0e9, 1)); b.applyGain ((float) std::pow (10.0, (want - now) / 20.0)); return b; };
    auto save = [&] (Buf b, const juce::String& name) { const float m = b.getMagnitude (0, b.getNumSamples()); if (m <= 0.0f) { std::cout << "!! silent: " << name << std::endl; return; } b = level (std::move (b), -17.0); const float p = b.getMagnitude (0, b.getNumSamples()); if (p > 0.93f) b.applyGain (0.93f / p); const int n = b.getNumSamples(), f = (int) (0.9 * SR); for (int c = 0; c < 2; ++c) { b.applyGainRamp (c, 0, 96, 0.0f, 1.0f); b.applyGainRamp (c, n - f, f, 1.0f, 0.0f); } writeWav (b, name); };
    auto play = [&] (const char* key, int preset, const Part& p)
    {
        const double beat = 60.0 / p.bpm * SR; const juce::String role (p.role); Tune t (beat); Buf o;
        for (auto& e : allPlugins()) if (juce::String (e.key) == key)
        {
            Rig r (e); r.proc.setCurrentProgram (preset); for (auto& [id, v] : p.set) r.set (id, v); r.head.bpm = p.bpm; double start = 0.0;
            if (role.startsWith ("sing"))
            {
                auto& s = dynamic_cast<RobotPopstar&> (*r.proc.engine); s.setText ("I am a glitch in your favourite song\nturn up the static and sing along"); r.set ("letters", 80);
                static const int tune[] = { 69, 72, 72, 76, 74, 72, 74, 72, 74, 76 }; const auto script = s.script(); const int each = (int) *r.proc.apvts.getRawParameterValue ("each");
                if (role == "sing chords") write (t, "pad", 0);
                else if (each == 2) t.add (69 + p.up, 0, 7.5, 0.9f).add (72 + p.up, 6, 7.5, 0.9f);
                else if (each == 1) for (int k = 0; k < 15; ++k) t.add (tune[k % 8] + p.up, k < 8 ? k * 0.75 : 8 + (k - 8) * 0.75, k == 7 ? 1.8 : k == 14 ? 2.5 : 0.7, 0.9f);
                else { double at = 0.0; int line = 0, k = 0; for (auto& y : script->syllables) { const double len = y.lastOfLine ? line * 8 + 7.3 - at : k % 4 == 3 ? 1.0 : 0.5; t.add (tune[k % 10] + (line == 1 && k > 3 ? 2 : 0) + p.up, at, len - 0.04, 0.9f); at += len; ++k; if (y.lastOfLine) { if (++line > 1) break; at = line * 8; k = 0; } } }
            }
            else if (role == "steps") { auto& s = dynamic_cast<StimToy&> (*r.proc.engine); const char* rows[8] = { "....x.......x...", "x..x..x...x...x.", "................", ".......x........", "..x...x...x...x.", "..............x.", "............x...", "x.......x.x....." }; for (int k = 0; k < 16; ++k) { int v = 0; for (int q = 0; q < 8; ++q) if (rows[q][k] == 'x') v |= 1 << q; s.steps[(size_t) k] = v; } }
            else write (t, role, p.up);
            if (juce::String (key) == "DropMaker" && role == "itself") start = 24.0;      // the auto one plays into every 8 bars
            const int n = (int) (kLong * beat), tail = (int) (1.2 * SR), lat = lateness (r, SR); Buf in (2, n + tail + lat); in.clear(); const auto all = r.run (in, 480, SR, t.m, start); const int shift = r.proc.getLatencySamples(); o = Buf (2, n + tail); for (int c = 0; c < 2; ++c) o.copyFrom (c, 0, all, c, shift, n + tail);
        }
        return o;
    };
    auto add = [] (Buf& to, const Buf& b, double atSample, float g = 1.0f) { const int at = (int) atSample, n = std::min (b.getNumSamples(), to.getNumSamples() - at); for (int c = 0; c < 2; ++c) if (n > 0) to.addFrom (c, at, b, c, 0, n, g); };

    for (auto& [key, parts] : book)
    {
        const juce::String k (key); if (which.isNotEmpty() && which != k) continue;
        for (auto& e : allPlugins()) if (k == e.key && e.info().presets.size() != parts.size()) std::cout << "!! " << k << " has " << e.info().presets.size() << " presets, the book has " << parts.size() << std::endl;
        if (k == "SpeedShop")
        {
            const double beat = 60.0 / 140.0 * SR; Buf song (2, (int) (32 * beat)); song.clear(); add (song, level (play ("HookMachine", 1, { "itself", 0, 140 }), -17), 0); add (song, level (play ("HookMachine", 1, { "itself", 0, 140 }), -17), 16 * beat); add (song, level (play ("DrumLab", 0, { "itself", 0, 140, clean }), -16), 0); add (song, level (play ("DrumLab", 0, { "itself", 0, 140, clean }), -16), 16 * beat);
            const auto from = outDir.getChildFile ("shop in.wav"), out = outDir.getChildFile ("shop out.wav"); writeWavFile (level (song, -17), SR, from); { Buf one (2, (int) (16 * beat)); for (int c = 0; c < 2; ++c) one.copyFrom (c, 0, song, c, 0, one.getNumSamples()); save (one, "jb SpeedShop before"); }
            SpeedShop o; o.sr = SR; if (o.open (from)) for (int p = 0; p < (int) parts.size(); ++p) for (auto& e : allPlugins()) if (juce::String (e.key) == "SpeedShop") { Rig r (e, false); r.proc.setCurrentProgram (p); std::atomic<float> done { 0 }; std::atomic<bool> stop { false }; SpeedShop::render (o.getSong(), valuesOf (r.proc), out, done, stop); Buf b; readSound (out, b, SR, 8.5); save (b, "jb SpeedShop " + juce::String (p + 1)); }
            from.deleteFile(); out.deleteFile(); continue;
        }
        for (int p = 0; p < (int) parts.size(); ++p) save (play (key, p, parts[(size_t) p]), "jb " + k + " " + juce::String (p + 1));

        // Once more, inside a song. Drum toys get a tune, everything else gets drums, and a bass if the chords are ours.
        const juce::StringArray drums { "DrumLab", "BreakMachine", "KickFactory", "HatTrick", "PadLab", "StimToy" }, bassy { "Idol808", "MonsterGrowl", "SlapHappy", "AcidIdol" }, whole { "HookMachine", "SampleLab", "FlipIt", "SpecialInterest", "LineThemUp", "RaveBox", "SceneGuitar", "RubberToys", "GameSounds" };
        Part mine = parts[0]; mine.bpm = k == "SadPiano" || k == "Stardust" || k == "DramaQueen" || k == "Synesthesia" ? 120 : k == "SlapHappy" ? 125 : k == "AcidIdol" ? 140 : 150; const double beat = 60.0 / mine.bpm * SR; int pick = 0;
        if (k == "SadPiano") pick = 1;
        if (k == "LineThemUp") mine.set = { { "key", 9 }, { "scale", 1 } };
        if (k == "DrumLab") mine.set = clean;
        if (k == "HookMachine" || k == "SpecialInterest") mine.set = { { "key", 9 } };
        if (k == "DropMaker")
        {
            Buf b (2, (int) (32 * beat)); b.clear(); const auto pad = play ("IdolSynth", 12, { "pad" }), beatA = play ("DrumLab", 0, { "itself", 0, 150, clean }), lead = play ("IdolSynth", 0, { "both" }), bass = play ("Idol808", 1, { "808", -24 });
            add (b, level (pad, -23), 0); for (int q : { 0, 3 }) { Part one { "one key", 0, 150, { { "bars", 4 } } }; add (b, level (play (key, q, one), q == 0 ? -20 : -21), 0); } add (b, level (play (key, 1, { "one key" }), -21), 16 * beat); add (b, level (beatA, -15), 16 * beat); add (b, level (lead, -18), 16 * beat); add (b, level (bass, -17), 16 * beat); save (b, "jb DropMaker beat"); continue;
        }
        Buf b (2, (int) (kLong * beat + 1.2 * SR)); b.clear(); add (b, level (play (key, pick, mine), k == "HatTrick" ? -25 : k == "StimToy" ? -24 : drums.contains (k) || bassy.contains (k) ? -16 : -17), 0);
        if (drums.contains (k)) { add (b, level (play ("IdolSynth", 0, { "both", 0, mine.bpm }), -19), 0); add (b, level (play ("Idol808", 1, { "808", -24, mine.bpm }), -19), 0); if (k == "HatTrick" || k == "StimToy") add (b, level (play ("KickFactory", 0, { "itself", 0, mine.bpm, { { "play", 1 } } }), -18), 0); if (k == "KickFactory") add (b, level (play ("HatTrick", 1, { "itself", 0, mine.bpm }), -26), 0); }
        else
        {
            add (b, level (play ("DrumLab", 0, { "itself", 0, mine.bpm, clean }), -17), 0);
            if (bassy.contains (k)) add (b, level (play (k == "AcidIdol" ? "HatTrick" : "IdolSynth", k == "AcidIdol" ? 2 : 0, k == "AcidIdol" ? Part { "itself", 0, mine.bpm } : Part { "both", 0, mine.bpm }), k == "AcidIdol" ? -25 : -21), 0);
            else if (! whole.contains (k)) add (b, level (play ("Idol808", 1, { "808", -24, mine.bpm }), -19), 0);
        }
        save (b, "jb " + k + " beat");
    }
}
