# MSG by autism idol

MSG makes vocals sound finished. It is two plugins:

- **MSG** goes on your vocal track. It has the autotune built in, plus everything else a hyperpop vocal needs: cleanup, punch, de-essing, buzz, grit, squash, air, doubles, echo and reverb.
- **MSG Master** goes last on your master track. It has an Auto EQ that shapes your song to suit its genre, plus low end, glue, hype, width, warmth and loudness.

Both work on Mac (AU and VST3) and Windows (VST3). They also build on Linux.

MSG replaces the old AUTISMIDOL AUTOTUNE plugin. The same autotune is inside MSG, so you only need one plugin. The old plugin's downloads are still on the Releases page, and installing MSG does not remove it, so old projects that use it still open.

## Download and install

Get the installer from the **[latest release](https://github.com/Belize2026/autotune/releases/latest)**. You do not need a GitHub account.

- **Mac**: `MSG-Installer-macOS.pkg`
- **Windows**: `MSG-Installer-Windows.exe`

Each installer puts in both plugins.

### Mac (Logic Pro, Ableton, FL Studio and others)

1. Download the `.pkg` file.
2. **Right-click it and choose Open.** Double-clicking is blocked because the installer is not signed by Apple. If your Mac still says no, go to System Settings, then Privacy & Security, scroll down and click **Open Anyway**.
3. Follow the steps. It asks for your password. It installs:
   - `MSG.component` and `MSG Master.component` (AU, what Logic uses) into `/Library/Audio/Plug-Ins/Components`
   - `MSG.vst3` and `MSG Master.vst3` into `/Library/Audio/Plug-Ins/VST3`
4. Open your DAW. In Logic, find them under **Audio FX, Audio Units, AutismIdol**. If they do not show up, go to Logic Pro, Settings, Plug-in Manager, click **Reset & Rescan Selection**, then restart Logic.

### Windows

1. Download the `.exe` file.
2. If a blue SmartScreen box appears, click **More info**, then **Run anyway**. This happens because the installer is not signed.
3. Follow the steps. It puts `MSG.vst3` and `MSG Master.vst3` into `C:\Program Files\Common Files\VST3`. Every VST3 DAW looks in this folder.
4. Rescan plugins in your DAW, or restart it. You will find them under AutismIdol.

### Uninstalling

- **Mac**: delete the MSG files from the two folders above.
- **Windows**: Settings, Apps, Installed apps, MSG, Uninstall.

## How to use MSG (vocal)

1. Put MSG on your vocal track.
2. Go to the **Autotune** tab. Pick the **Key** and **Scale** of your song.
3. Pick a preset from the list at the top.
4. Turn the big **MSG** knob to set how much of the preset you want. 0 is off, 100 is the full preset.
5. Change anything you like. Every control has a short description under it.

The window has three tabs:

- **Autotune**: on/off, key, scale, Cronk (how robotic it sounds), Formant (makes the voice sound smaller or deeper) and 4 harmony voices.
- **Vocal**: Clean, Punch, De-ess, Buzz, Grit, Radio, Squash and Air.
- **Effects**: Doubles, Echo (in time with your song), Echo timing, Space, Size and Output.

The yellow box on the left shows the note you are being tuned to. The bar under it shows how hard the autotune is pulling. Green means you were nearly in tune. Red means it had to move you a lot.

### Presets

Shine, Crush, Dream, Phone, Robot Max, Kets4eki style, d3r style, upvampin style, barleyhuman style, Travis Scott style (lead), Travis Scott style (adlibs) and Clean Rap.

Presets never change your key or scale. You set those once for your song.

The artist presets are inspired by the sound of each artist's scene. They are not made or approved by the artists.

## How to use MSG Master

1. Put MSG Master last on your master track.
2. Pick your genre from the preset list. There are 12: Universal, Hyperpop, Scenecore, Ravecore, Digicore, Trap / Rap, Rage, Pop, R&B, EDM / House, Rock and Lo-fi.
3. Play your song. The **Auto EQ** listens for a few seconds and then gently cuts or boosts to match the genre. The graph shows three lines:
   - dashed teal: the genre target
   - pink: your song
   - black: the EQ MSG is adding
4. When the EQ sounds right for the whole song, press **Hold EQ** so it stops changing. Press **Learn again** if you change your mix a lot.
5. Turn up **Loudness** while you watch the meter on the left.

The genre targets are starting points based on how each genre usually sounds. They are not measured from real songs, so always trust your ears.

### Loudness meter

- **Now** is how loud the last 3 seconds were.
- **Whole song** is the average since you pressed play or Reset. Press Reset, then play the song from the start, to measure the whole thing.

Streaming sites turn every song down to about -14 LUFS, so louder is not always better.

## Good to know

- MSG delays the sound by about 27 ms so the autotune has time to listen. Your DAW fixes this for you automatically.
- Formant shift can add a tiny wobble in timing. That is normal.
- The installers are not signed, which is why your computer warns you. They are safe to open.

## Manual install (no installer)

Each release also has the plugins on their own as zip files. Unzip them and copy them in yourself.

On a Mac:

- `.component` files go in `~/Library/Audio/Plug-Ins/Components/`
- `.vst3` files go in `~/Library/Audio/Plug-Ins/VST3/`

Files you copy by hand get blocked by macOS the first time. Run this once in Terminal to unblock them:

```sh
xattr -dr com.apple.quarantine "$HOME/Library/Audio/Plug-Ins/Components/MSG.component" "$HOME/Library/Audio/Plug-Ins/Components/MSG Master.component"
xattr -dr com.apple.quarantine "$HOME/Library/Audio/Plug-Ins/VST3/MSG.vst3" "$HOME/Library/Audio/Plug-Ins/VST3/MSG Master.vst3"
```

On Windows, copy both `.vst3` folders into `C:\Program Files\Common Files\VST3`.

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
auval -v aufx Msgm Blze
```

On Linux you need these packages first: `libasound2-dev libx11-dev libxext-dev libxrandr-dev libxcursor-dev libxinerama-dev libfreetype6-dev libfontconfig1-dev`.

## Tests

There are two test programs.

- `HardTuneDspTests` checks the autotune engine on its own (pitch detection, snapping to the key, and pitch shifting).
- `MSGTests` runs every preset of both plugins on a made-up voice and song. It checks for clipping, broken numbers, timing, autotune accuracy, key and scale, Auto EQ, the ceiling, the loudness meter and saving settings. It also writes WAV files to listen to and pictures of both windows.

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
| `source/msg/MsgDSP.h` | Shared sound tools: compressor, doubles, echo and the limiter. |
| `source/msg/Theme.h` | The look: colours, knobs, cards, the top bar and the tabs. |
| `source/vocal/` | The MSG vocal plugin: settings, presets, sound and window. |
| `source/master/` | The MSG Master plugin: genres, Auto EQ, loudness meter, sound and window. |
| `tests/DspTests.cpp` | Autotune engine tests. |
| `tests/MsgTests.cpp` | Full tests for both plugins. |
| `installer/` | The Mac and Windows installer files. |
