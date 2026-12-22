#!/usr/bin/env python3
"""Collects the licences of the parts inside JUCE that end up in every plugin.

Run it again when the JUCE version changes:
    python3 tools/make_juce_parts.py <JUCE folder> > licenses/JUCE-parts.txt
"""
import pathlib
import sys

root = pathlib.Path(sys.argv[1]) / "modules"
graphics, formats = root / "juce_graphics", root / "juce_audio_formats/codecs"


def read(path):
    return path.read_text(encoding="utf-8", errors="replace").strip()


def jpeg():
    # Only the legal part of the long read me.
    text = read(graphics / "image_formats/jpglib/README")
    start = text.index("LEGAL ISSUES\n====")
    return text[start:text.index("REFERENCES\n====", start)].strip()


parts = [
    ("VST 3 SDK by Steinberg", read(root / "juce_audio_processors_headless/format_types/VST3_SDK/LICENSE.txt")),
    ("HarfBuzz (draws text)", read(graphics / "fonts/harfbuzz/COPYING")),
    ("libpng (opens pictures)", read(graphics / "image_formats/pnglib/LICENSE")),
    ("IJG JPEG (opens pictures)", "This software is based in part on the work of the Independent JPEG Group.\n\n" + jpeg()),
    ("zlib (unpacks files)", read(root / "juce_core/zip/zlib/LICENSE")),
    ("FLAC (opens sound files)", read(formats / "flac/Flac Licence.txt")),
    ("Ogg Vorbis (opens sound files)", read(formats / "oggvorbis/Ogg Vorbis Licence.txt")),
    ("SheenBidi (draws text) and AudioUnitSDK by Apple (AU plugins on Mac)",
     "SheenBidi: Copyright (C) 2014-2025 Muhammad Tayyab Akram\n"
     "AudioUnitSDK: Copyright (C) 2000-2021 Apple Inc. All rights reserved.\n\n"
     "Both use the Apache License 2.0. They are not changed by the MSG project.\n\n" + read(graphics / "unicode/sheenbidi/LICENSE")),
]
version = next(l.split()[2] for l in (root.parent / "CMakeLists.txt").read_text().splitlines() if l.startswith("project(JUCE VERSION"))
print(f"Every MSG plugin is built with JUCE {version}. These are the licences of the parts inside JUCE.")
for title, text in parts:
    print("\n\n" + "=" * 80 + f"\n{title}\n" + "=" * 80 + "\n\n" + text)
