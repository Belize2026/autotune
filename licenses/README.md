# Other people's work inside MSG

Some of the plugins use free projects made by other people. Thank you to all of them.

| Project | What it does here | Licence |
| --- | --- | --- |
| [Spleeter](https://github.com/deezer/spleeter) by Deezer | In Sample Lab. The trained model that splits a song into four stems. It was made smaller and runs on our own code. | MIT, see `Spleeter-MIT.txt` |
| [Basic Pitch](https://github.com/spotify/basic-pitch) by Spotify | In Sample Lab. The trained model that turns a melody into notes. It was changed into our own file format and runs on our own code. | Apache 2.0, see `BasicPitch-Apache-2.0.txt` and `BasicPitch-NOTICE.txt` |
| [Eigen](https://gitlab.com/libeigen/eigen) 3.4.0 | Fast maths in Sample Lab, Key Buddy and Flip It. It is not changed. | MPL 2.0, see `Eigen-MPL-2.0.txt` |
| [CMUdict](https://github.com/cmusphinx/cmudict) by Carnegie Mellon University | In Lyric Pad and Robot Popstar. How words sound, used to count syllables, find rhymes and sing. It was made smaller. | BSD style, see `CMUdict-BSD.txt` |
| [SCOWL](http://wordlist.aspell.net) by Kevin Atkinson | In Lyric Pad. Which words are common, so it suggests normal words first. | Free to use, see `SCOWL.txt` |

## JUCE

All the plugins are built with [JUCE](https://github.com/juce-framework/JUCE) 8.0.18. MSG uses it under the [JUCE 8 licence](https://juce.com/legal/juce-8-licence/), not the AGPL.

JUCE has parts made by other people too, such as the VST 3 SDK by Steinberg. Their licences are in `JUCE-parts.txt`. `tools/make_juce_parts.py` makes that file. Run it again when the JUCE version changes.

VST is a trademark of Steinberg Media Technologies GmbH.

## Where these files go

Every plugin carries the MSG licence and `JUCE-parts.txt` inside it. Sample Lab, Key Buddy, Flip It, Lyric Pad and Robot Popstar carry this whole folder.
