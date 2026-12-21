# MSG by autism idol

MSG makes vocals sound finished. It is three plugins:

- **MSG** goes on your vocal track. It has the autotune built in, plus an EQ, a full vocal chain, effects and glitch effects.
- **MSG Doubler** makes a double of your vocal. Use it on a copy of your vocal track, or record the double to a file and drag it onto its own track.
- **Master Enhancer** goes last on your master track. It can also go on a stem (vocals, drums, 808, music or adlibs). It has an Auto EQ, an EQ, stem tools and loudness. It used to be called MSG Master. Old projects that use MSG Master open with Master Enhancer.

All three work on Mac (AU and VST3) and Windows (VST3). They also build on Linux.

MSG replaces the old AUTISMIDOL AUTOTUNE plugin. The same autotune is inside MSG, so you only need one plugin. Installing MSG does not remove the old plugin, so old projects that use it still open.

## Download and install

Get the installer from the **[latest release](https://github.com/Belize2026/autotune/releases/latest)**. You do not need a GitHub account.

- **Mac**: `MSG-Installer-macOS.pkg`
- **Windows**: `MSG-Installer-Windows.exe`

Each installer puts in all three plugins.

### Mac (Logic Pro, Ableton, FL Studio and others)

1. Download the `.pkg` file.
2. **Right-click it and choose Open.** Double-clicking is blocked because the installer is not signed by Apple. If your Mac still says no, go to System Settings, then Privacy & Security, scroll down and click **Open Anyway**.
3. Follow the steps. It asks for your password. It installs:
   - `MSG.component`, `MSG Doubler.component` and `Master Enhancer.component` (AU, what Logic uses) into `/Library/Audio/Plug-Ins/Components`
   - `MSG.vst3`, `MSG Doubler.vst3` and `Master Enhancer.vst3` into `/Library/Audio/Plug-Ins/VST3`
4. Open your DAW. In Logic, find them under **Audio FX, Audio Units, AutismIdol**. If they do not show up, go to Logic Pro, Settings, Plug-in Manager, click **Reset & Rescan Selection**, then restart Logic.

### Windows

1. Download the `.exe` file.
2. If a blue SmartScreen box appears, click **More info**, then **Run anyway**. This happens because the installer is not signed.
3. Follow the steps. It puts `MSG.vst3`, `MSG Doubler.vst3` and `Master Enhancer.vst3` into `C:\Program Files\Common Files\VST3`. Every VST3 DAW looks in this folder.
4. Rescan plugins in your DAW, or restart it. You will find them under AutismIdol.

The installers also remove old copies of MSG Master, so you do not end up with both.

### Uninstalling

- **Mac**: delete the files from the two folders above.
- **Windows**: Settings, Apps, Installed apps, MSG, Uninstall.

## How to use MSG (vocal)

1. Put MSG on your vocal track.
2. Go to the **Autotune** tab. Pick the **Key** and **Scale** of your song.
3. Pick a preset from the list at the top.
4. Turn the big **MSG** knob to set how much of the preset you want. 0 is off, 100 is the full preset.
5. Change anything you like. Every control has a short description under it.

The window has five tabs:

- **Autotune**: on/off, key, scale, Cronk (how robotic it sounds), Formant (makes the voice sound cuter or deeper), Transpose (moves your voice up or down and keeps it in key), Retune speed (Instant is robotic, slower sounds natural) and 4 harmony voices.
- **EQ**: a 6 band EQ you can drag on the picture, with a live view of your voice. Also **Tone match**: pick a tone style and it gently shapes your voice toward it.
- **Vocal**: Gate, Clean, Body, Presence, Punch, Auto level, De-ess, Squash, Air, Buzz, Grit and Radio.
- **Effects**: Doubles, Width, Chorus, Phaser, Echo, Echo timing, Echo repeats, Ducking, Space, Size, FX tone and Output.
- **Glitch**: the Glitch switch, Type, Rate, Glitch mix, Auto glitch, Auto length, Glitch pitch, Glitch filter, Crush, Chop, Chop rate and Tape wobble.

The yellow box on the left shows the note you are being tuned to. The bar under it shows how hard the autotune is pulling. Green means you were nearly in tune. Red means it had to move you a lot.

### Glitch effects

There are three ways to glitch:

1. **Hold** the big HOLD button. It glitches while you hold it.
2. Click **Stay on** to keep it glitching.
3. **Automation (best for exact moments).** In your DAW, open an automation lane for MSG and pick the **Glitch** switch. Draw it on where you want a glitch and off where you want it to stop. It plays back the same way every time.

The glitch types are Stutter, Reverse, Tape stop, Scramble, Half speed and Roll up. Rate sets how long each repeated slice is, in time with your song. **Auto glitch** glitches by itself at random moments, always in time with the beat. **Chop** cuts the voice in and out in time with the beat. Every glitch knob can be automated too.

### Presets

Shine, Natural Tune, Crush, Dream, Phone, Robot Max, Pitched Up, Scenecore Sparkle, Glitch Pop, Ravecore Chop, Rage, Tape Dream, Kets4eki style, d3r style, upvampin style, barleyhuman style, Travis Scott style (lead), Travis Scott style (adlibs) and Clean Rap.

Presets never change your key, scale or EQ. You set those once for your song and mic.

The artist presets are guesses inspired by the sound of each artist's scene. They are not made or approved by the artists.

## How to use MSG Doubler

There are two ways to use it.

**Option 1: on a copy of your vocal**

1. Copy (duplicate) your vocal track.
2. Put MSG Doubler on the copy.
3. Leave **Listen** on **Double only**. Turn the copy down until it sits behind your main vocal.

**Option 2: record the double to a file**

1. Put MSG Doubler on your vocal track. Set **Listen** to **Mix with voice** so you still hear your vocal. The file only ever has the double in it.
2. Click **Record** in the yellow box. Then play your song from the start in your DAW.
3. Stop the song. The double is saved as a WAV file.
4. Drag the tile in the yellow box onto a new track, at the very start of the song (bar 1). It lines up with your vocal.
5. Click **Show file** to find it. The files are saved in your Music folder, in **MSG Doubles**.

Controls: Double level, Voices (1, 2 or 4 copies), Tightness, Pitch drift, Width, Pan, Octave (up or down), Octave level, Whisper, Tone, Low cut, Listen and **New take** (makes the double drift in a new way, like singing it again).

Presets: Tight double, Loose double, Wide stack, Whisper double, Octave up, Octave down, Hyperpop stack and Adlib double.

## How to use Master Enhancer

1. Put Master Enhancer last on your master track.
2. Pick your genre from the preset list. There are 12: Universal, Hyperpop, Scenecore, Ravecore, Digicore, Trap / Rap, Rage, Pop, R&B, EDM / House, Rock and Lo-fi.
3. Play your song. The **Auto EQ** listens for a few seconds and then gently cuts or boosts to match the genre. The graph shows three lines:
   - dashed teal: the target
   - pink: your song
   - black: the EQ being added
4. When the EQ sounds right for the whole song, press **Hold EQ** so it stops changing. Press **Learn again** if you change your mix a lot.
5. Turn up **Loudness** on the Finish tab while you watch the meter on the left.

The window has four tabs:

- **Auto EQ**: the graph, Track type, Genre, Auto EQ amount and Hold EQ.
- **EQ**: the same 6 band EQ as MSG, with tips for the kind of track it is on.
- **Stem tools**: Punch, Phone bass, Clarity, Vocal lift, Bass level, Air, Make room and Make room in.
- **Finish**: Low end, Glue, Hype, Width, Warmth, Loudness, Ceiling, Mono check and Output.

### Using it on stems

You can put a Master Enhancer on each part of your song as well as on the master:

1. Put one on a stem or bus, for example your vocal bus or your 808.
2. Pick a **Stem** preset (Stem: Vocals, Stem: Drums, Stem: 808 / Bass, Stem: Music, Stem: Adlibs or Stem: 808 under kick), or set **Track type** yourself on the Auto EQ tab.
3. Each track type has its own target sound, and the Auto EQ aims for that instead of the genre. For example, on vocals it never boosts low rumble.
4. Leave Loudness low on stems. Let the Master Enhancer on your master track do the loudness.

The **Stem tools** tab has tools made for stems:

- **Punch** makes hits snappier or softer. Great on drums and 808s.
- **Phone bass** adds harmonics so your 808 can be heard on phone and laptop speakers.
- **Clarity** turns down muddy low mids only when they build up.
- **Vocal lift** turns up the middle of the stereo picture, where the lead vocal sits. On a full mix this lifts the vocal without touching the sides.
- **Bass level** and **Air** turn the bottom and the top up or down.
- **Make room** turns this track down while another track plays. This is called sidechain ducking.

### Make room (sidechain)

1. Put Master Enhancer on your beat or music bus (or your 808).
2. In your DAW, send your vocal (or your kick) to Master Enhancer's **sidechain** input. Every DAW does this a little differently. In Logic, use the **Side Chain** menu at the top of the plugin window. In Ableton, open the plugin's sidechain section. In FL Studio, route the vocal mixer track to the beat mixer track as a sidechain.
3. Turn up **Make room**. Pick where with **Make room in**: Vocal range (makes space for a vocal), Low end (ducks the bass when the kick hits) or Whole track.
4. The yellow box on the Stem tools tab lights up when the sidechain is coming in, and shows how much room is being made.

Master Enhancer cannot split a finished song into separate stems. That needs AI stem separation, which is a different kind of tool. Instead, put Master Enhancer on each stem, and use Vocal lift, Bass level and Air on the full mix.

### Loudness meter

- **Now** is how loud the last 3 seconds were.
- **Whole song** is the average since you pressed play or Reset. Press Reset, then play the song from the start, to measure the whole thing.

Streaming sites turn every song down to about -14 LUFS, so louder is not always better.

The genre and stem targets are starting points based on how each style usually sounds. They are not measured from real songs, so always trust your ears.

## Good to know

- MSG delays the sound by about 33 ms so the autotune has time to listen. MSG Doubler delays it by about 52 ms. Your DAW fixes this for you automatically.
- Formant shift can add a tiny wobble in timing. That is normal.
- The installers are not signed, which is why your computer warns you. They are safe to open.

## Manual install (no installer)

Each release also has the plugins on their own as zip files. Unzip them and copy them in yourself.

On a Mac:

- `.component` files go in `~/Library/Audio/Plug-Ins/Components/`
- `.vst3` files go in `~/Library/Audio/Plug-Ins/VST3/`

Files you copy by hand get blocked by macOS the first time. Run this once in Terminal to unblock them:

```sh
cd "$HOME/Library/Audio/Plug-Ins"
xattr -dr com.apple.quarantine "Components/MSG.component" "Components/MSG Doubler.component" "Components/Master Enhancer.component"
xattr -dr com.apple.quarantine "VST3/MSG.vst3" "VST3/MSG Doubler.vst3" "VST3/Master Enhancer.vst3"
```

On Windows, copy the three `.vst3` folders into `C:\Program Files\Common Files\VST3`.

## Test builds (every push)

Every push builds everything on GitHub. Go to the repo, then **Actions**, then the latest **Build plugins** run, then **Artifacts**. You need to be signed in to GitHub, and these files are deleted after 90 days. Pushing a version tag such as `v1.0.0` makes a proper release with permanent download links.

## Building it yourself

You need CMake 3.22 or newer and a C++17 compiler. JUCE 8.0.10 downloads by itself.

```sh
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
```

The plugins are copied into your plugin folders when they finish building. Add `-DMSG_COPY_PLUGIN=OFF` to stop that.

On a Mac you can check the AU plugins with:

```sh
auval -v aufx Msgv Blze
auval -v aufx Msgd Blze
auval -v aufx Msgm Blze
```

On Linux you need these packages first: `libasound2-dev libx11-dev libxext-dev libxrandr-dev libxcursor-dev libxinerama-dev libfreetype6-dev libfontconfig1-dev`.

## Tests

There are two test programs.

- `HardTuneDspTests` checks the autotune engine on its own (pitch detection, snapping to the key, and pitch shifting).
- `MSGTests` runs every preset of all three plugins on a made-up voice and song. It checks for clipping, broken numbers, timing, autotune accuracy, key and scale, transpose, retune speed, the EQ, tone match, every glitch type, glitch automation, chop timing, the Doubler and its recording, the Auto EQ, every stem tool, sidechain ducking, the ceiling, the loudness meter and saving settings. It also writes WAV files to listen to and pictures of every window and tab.

```sh
cmake -B build -DCMAKE_BUILD_TYPE=Release -DMSG_BUILD_TESTS=ON
cmake --build build --parallel
ctest --test-dir build
./build/MSGTests_artefacts/Release/MSGTests renders
```

On Linux without a screen, run the last line with `xvfb-run -a` in front.

## Code layout

| Path | What it is |
| --- | --- |
| `source/dsp/` | The autotune engine: pitch detector, key and scale snapping, pitch shifter, formant shifter. Plain C++ with no JUCE, so it can be tested on its own. |
| `source/msg/MsgDSP.h` | Shared sound tools: compressor, doubles, echo, phaser, chorus, gate, transient shaper and the limiter. |
| `source/msg/AutoEQ.h` | The Auto EQ (used by Tone match and Master Enhancer) and the loudness meter. |
| `source/msg/EQ.h`, `EqPanel.h` | The 6 band EQ and its picture, shared by MSG and Master Enhancer. |
| `source/msg/Glitch.h` | The glitch engine, crush, chop and tape wobble. |
| `source/msg/Theme.h` | The look: colours, knobs, cards, the top bar and the tabs. |
| `source/vocal/` | The MSG vocal plugin: settings, presets, sound and window. |
| `source/doubler/` | MSG Doubler: settings, presets, sound, recording and window. |
| `source/master/` | Master Enhancer: genres, track types, stem tools, sound and window. |
| `tests/DspTests.cpp` | Autotune engine tests. |
| `tests/MsgTests.cpp` | Full tests for all three plugins. |
| `installer/` | The Mac and Windows installer files. |
