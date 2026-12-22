# MSG by autism idol

MSG makes your music sound finished. It is four plugins:

- **MSG** goes on your vocal track. It has the autotune built in, plus an EQ, a full vocal chain, effects and glitch effects.
- **MSG Doubler** makes a double of your vocal. Use it on a copy of your vocal track, or record the double to a file and drag it onto its own track.
- **Master Enhancer** goes last on your master track. It can also go on a stem (vocals, drums, 808, music or adlibs). It has an Auto EQ, an EQ, stem tools and loudness. It used to be called MSG Master. Old projects that use MSG Master open with Master Enhancer.
- **Bass Enhancer** goes on your 808 or bass. It makes it deeper, louder and crunchier, helps phones play it, and makes space for the kick.

All four work on Mac (AU and VST3) and Windows (VST3). They also build on Linux.

MSG replaces the old AUTISMIDOL AUTOTUNE plugin. The same autotune is inside MSG, so you only need one plugin. Installing MSG does not remove the old plugin, so old projects that use it still open.

## Download and install

Get the installer from the **[latest release](https://github.com/Belize2026/autotune/releases/latest)**. You do not need a GitHub account.

- **Mac**: `MSG-Installer-macOS.pkg`
- **Windows**: `MSG-Installer-Windows.exe`

Each installer puts in all four plugins.

### Mac (Logic Pro, Ableton, FL Studio and others)

1. Download the `.pkg` file.
2. **Right-click it and choose Open.** Double-clicking is blocked because the installer is not signed by Apple. If your Mac still says no, go to System Settings, then Privacy & Security, scroll down and click **Open Anyway**.
3. Follow the steps. It asks for your password. It installs:
   - `MSG.component`, `MSG Doubler.component`, `Master Enhancer.component` and `Bass Enhancer.component` (AU, what Logic uses) into `/Library/Audio/Plug-Ins/Components`
   - `MSG.vst3`, `MSG Doubler.vst3`, `Master Enhancer.vst3` and `Bass Enhancer.vst3` into `/Library/Audio/Plug-Ins/VST3`
4. Open your DAW. In Logic, find them under **Audio FX, Audio Units, AutismIdol**. If they do not show up, go to Logic Pro, Settings, Plug-in Manager, click **Reset & Rescan Selection**, then restart Logic.

### Windows

1. Download the `.exe` file.
2. If a blue SmartScreen box appears, click **More info**, then **Run anyway**. This happens because the installer is not signed.
3. Follow the steps. It puts `MSG.vst3`, `MSG Doubler.vst3`, `Master Enhancer.vst3` and `Bass Enhancer.vst3` into `C:\Program Files\Common Files\VST3`. Every VST3 DAW looks in this folder.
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

The window has six tabs:

- **Autotune**: on/off, key, scale, Cronk (how robotic it sounds), Formant (makes the voice sound cuter or deeper), Transpose (moves your voice up or down and keeps it in key), Retune speed (Instant is robotic, slower sounds natural) and 4 harmony voices.
- **EQ**: a 6 band EQ you can drag on the picture, with a live view of your voice. Also **Tone match**: pick a tone style and it gently shapes your voice toward it.
- **Vocal**: Gate, Clean, Body, Presence, Punch, Auto level, De-ess, Squash, Air, Buzz, Grit and Radio.
- **Effects**: Doubles, Width, Chorus, Phaser, Echo, Echo timing, Echo repeats, Ducking, Space, Size, FX tone and Output.
- **More FX**: extra sound design effects. They all start at 0, so they do nothing until you turn them up.
- **Glitch**: the Glitch switch, Type, Rate, Glitch mix, Auto glitch, Auto length, Glitch pitch, Glitch filter, Crush, Chop, Chop rate and Tape wobble.

The yellow box on the left shows the note you are being tuned to. The bar under it shows how hard the autotune is pulling. Green means you were nearly in tune. Red means it had to move you a lot.

### More FX

| Effect | What it does |
| --- | --- |
| Vocoder | Turns your voice into a singing synth. It plays the note the autotune picked, so it stays in key. |
| Vocoder chord | Which notes the vocoder plays: Single, Power, Major, Minor or Octaves. |
| Sub voice | A deep, smooth tone one octave under your note. |
| Vibrato | Makes the pitch wobble, like a singer holding a note. |
| Shimmer | Adds an octave up copy into the reverb. Sounds like angels behind you. |
| Flanger | A slow, metallic jet plane whoosh. |
| Ring mod | A metallic robot voice, tuned to your note. |
| Megaphone | Thin, loud and distorted, like shouting through a megaphone. |
| Whisper | Breathy air that follows your words. |
| Tremolo | Pulses the volume in time with your song. |
| Filter sweep | A filter that opens and closes in time with your song, like a wah. |
| Motion rate | How fast Tremolo and Filter sweep move. |

The Vocoder, Sub voice and Ring mod follow the note the autotune picks, so they work best with the autotune on.

### Glitch effects

There are three ways to glitch:

1. **Hold** the big HOLD button. It glitches while you hold it.
2. Click **Stay on** to keep it glitching.
3. **Automation (best for exact moments).** In your DAW, open an automation lane for MSG and pick the **Glitch** switch. Draw it on where you want a glitch and off where you want it to stop. It plays back the same way every time.

The glitch types are Stutter, Reverse, Tape stop, Scramble, Half speed and Roll up. Rate sets how long each repeated slice is, in time with your song. **Auto glitch** glitches by itself at random moments, always in time with the beat. **Chop** cuts the voice in and out in time with the beat. Every glitch knob can be automated too.

### Presets

Shine, Natural Tune, Crush, Dream, Phone, Robot Max, Pitched Up, Scenecore Sparkle, Glitch Pop, Ravecore Chop, Rage, Tape Dream, Vocoder Bot, Shimmer Angel, Megaphone Rage, Sub Monster, Whisper Wah, Kets4eki style, d3r style, upvampin style, barely human style, Travis Scott style (lead), Travis Scott style (adlibs) and Clean Rap.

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

### Quick setup (the easy way)

When you add a new Master Enhancer, it asks you two questions:

1. **What genre is your song?** Pick one of the 12: Universal, Hyperpop, Scenecore, Ravecore, Digicore, Trap / Rap, Rage, Pop, R&B, EDM / House, Rock or Lo-fi.
2. **What am I on?** Pick Master track (full mix), Vocals, Drums, 808 / Bass, Music / Synths or Adlibs.

Then click **Do the magic**. It sets everything up for that genre and that kind of track. You can click **Quick setup** at the top right any time to answer again.

The best way to use it: put one Master Enhancer on each stem and one last on your master track, and do the quick setup on each one. They link up by themselves (see **Link** below).

### Doing it by hand

1. Put Master Enhancer last on your master track.
2. Pick your genre from the preset list.
3. Play your song. The **Auto EQ** listens for a few seconds and then gently cuts or boosts to match the genre. The graph shows three lines:
   - dashed teal: the target
   - pink: your song
   - black: the EQ being added
4. When the EQ sounds right for the whole song, press **Hold EQ** so it stops changing. Press **Learn again** if you change your mix a lot.
5. Turn up **Loudness** on the Finish tab while you watch the meter on the left.

The window has five tabs:

- **Auto EQ**: the graph, Track type, Genre, Auto EQ amount and Hold EQ.
- **EQ**: the same 6 band EQ as MSG, with tips for the kind of track it is on.
- **Stem tools**: Punch, Phone bass, Clarity, Vocal lift, Bass level, Air, Make room and Make room in.
- **Finish**: Low end, Glue, Hype, Width, Warmth, Loudness, Ceiling, Mono check and Output.
- **Link**: every linked copy in your song, how loud each one is, and **Balance my stems**.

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

### Link

Every Master Enhancer in your song talks to the others. You do not need to set anything up. They are all on **Group 1** to start with.

- **Genre follow.** The stems copy the genre from the copy on your master track. Change the genre on the master and every stem follows. Turn **Follow master** off on a stem if you want it to keep its own genre.
- **Make room with no routing.** On Music / Synths and Adlibs, Make room listens to the linked Vocals. On an 808, it listens to the linked Drums and ducks when the kick hits. You do not need to set up a sidechain in your DAW. The quick setup turns Make room on for the music and the 808.
- **Balance my stems.** On the master track copy, open the **Link** tab. Play your whole song once, then click **Balance my stems**. It sets the **Input level** of each stem against your vocals: drums and 808 about 3 dB under the vocals, music about 5 dB under, adlibs about 7 dB under. You can change any of them after.

The Link tab shows every linked copy, what it is on, its genre and how loud it is.

Good to know about Link:

- It only works when all the copies run inside the same DAW, in the same plugin format (all VST3, or all AU). It does not link between two different programs or computers.
- Some DAWs can run each plugin in its own separate process (for example Bitwig's "Individually" plugin hosting). Link does not work in that mode. Use the setting that runs plugins together.
- If you have two songs open at the same time, put the second song's copies on **Group 2** so they do not mix up.
- A real sidechain always wins. If you plug a sidechain in, Make room uses that instead of the link.

### Make room (sidechain)

You can also use a normal sidechain instead of Link:

1. Put Master Enhancer on your beat or music bus (or your 808).
2. In your DAW, send your vocal (or your kick) to Master Enhancer's **sidechain** input. Every DAW does this a little differently. In Logic, use the **Side Chain** menu at the top of the plugin window. In Ableton, open the plugin's sidechain section. In FL Studio, route the vocal mixer track to the beat mixer track as a sidechain.
3. Turn up **Make room**. Pick where with **Make room in**: Vocal range (makes space for a vocal), Low end (ducks the bass when the kick hits) or Whole track.
4. The yellow box on the Stem tools tab lights up when the sidechain (or a linked track) is coming in, and shows how much room is being made.

Master Enhancer cannot split a finished song into separate stems. That needs AI stem separation, which is a different kind of tool. Instead, put Master Enhancer on each stem, and use Vocal lift, Bass level and Air on the full mix.

### Loudness meter

- **Now** is how loud the last 3 seconds were.
- **Whole song** is the average since you pressed play or Reset. Press Reset, then play the song from the start, to measure the whole thing.

Streaming sites turn every song down to about -14 LUFS, so louder is not always better.

The genre and stem targets are starting points based on how each style usually sounds. They are not measured from real songs, so always trust your ears.

## How to use Bass Enhancer

1. Put Bass Enhancer on your 808 or bass track.
2. Pick a preset from the list at the top.
3. Turn the big **MSG** knob to set how much you want.

The left side helps you check two things:

- **Your bass is playing** shows the note. It also tells you if your 808 is out of tune, and by how much. Check that the note is in your song's key.
- **Can a phone play it?** shows how much of your bass a small speaker can play. If the bar is short, turn up **Phone bass**.

The window has three tabs:

- **Bass**: Weight, Sub octave, Phone bass, Growl, Clip, Punch, Length, Even out, Clean, Tight low end, Top width and Tone.
- **EQ**: the same 6 band EQ as the other plugins, with tips for bass.
- **Kick and pump**: Kick duck, Duck where, Duck speed, Phone check, Pump, Pump rate, Pump length and Output.

There are two ways to make space for the kick:

- **Pump** dips the bass on every beat by itself. It needs no setup.
- **Kick duck** listens to your real kick. Send your kick to Bass Enhancer's **sidechain** input in your DAW first.

**Phone check** lets you hear roughly what a phone plays. Turn it off before you export.

You can put a Master Enhancer set to **808 / Bass** after Bass Enhancer. That one links to your drums by itself. Bass Enhancer does not use Link. If you use both, turn **Phone bass** down in one of them, or you will get it twice.

Presets: Bass goodiser, Hyperpop 808, Scenecore Synth, Ravecore Pump, Digicore Crunch, Trap 808, Rage 808, Clean Sub, Phone Ready, Short and Punchy, Under the Kick and Lo-fi Bass.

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
xattr -dr com.apple.quarantine "Components/MSG.component" "Components/MSG Doubler.component" "Components/Master Enhancer.component" "Components/Bass Enhancer.component"
xattr -dr com.apple.quarantine "VST3/MSG.vst3" "VST3/MSG Doubler.vst3" "VST3/Master Enhancer.vst3" "VST3/Bass Enhancer.vst3"
```

On Windows, copy the four `.vst3` folders into `C:\Program Files\Common Files\VST3`.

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
- `MSGTests` runs every preset of all four plugins on a made-up voice, song and 808. It checks for clipping, broken numbers, timing, autotune accuracy, key and scale, transpose, retune speed, the EQ, tone match, every glitch type, glitch automation, chop timing, every More FX effect, the Doubler and its recording, the Auto EQ, the quick setup, every stem tool, sidechain ducking, Link (genre follow, linked Make room and Balance my stems), the ceiling, the loudness meter, every Bass Enhancer control, its note display, kick duck and pump, and saving settings. It also writes WAV files to listen to and pictures of every window and tab.

```sh
cmake -B build -DCMAKE_BUILD_TYPE=Release -DMSG_BUILD_TESTS=ON
cmake --build build --parallel
ctest --test-dir build
./build/MSGTests_artefacts/Release/MSGTests renders
```

To test one plugin only, add its name at the end: `vocal`, `doubler`, `master` or `bass`.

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
| `source/msg/VoxFx.h` | The More FX effects: vocoder, sub voice, ring mod, megaphone, whisper, flanger and the filter sweep. |
| `source/master/` | Master Enhancer: genres, track types, stem tools, quick setup, sound and window. |
| `source/bass/` | Bass Enhancer: settings, presets, bass tools, sound and window. |
| `source/master/Link.h` | How the Master Enhancers talk to each other. |
| `tests/DspTests.cpp` | Autotune engine tests. |
| `tests/MsgTests.cpp` | Full tests for all four plugins. |
| `installer/` | The Mac and Windows installer files. |
