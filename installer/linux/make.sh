#!/bin/bash
# Makes one file that installs every MSG plugin on Linux.
# Use: installer/linux/make.sh <folder with the .vst3 plugins> <version> <output file>
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
plugins="$(cd "$1" && pwd)"; version="$2"; out="$3"
work="$(mktemp -d)"; trap 'rm -rf "$work"' EXIT

(cd "$plugins" && ls -d ./*.vst3 | sed 's|^\./||') > "$work/list.txt"
mkdir "$work/pack"
cp "$here/../../LICENSE.txt" "$work/list.txt" "$work/pack/"
# Links keep the disk use low here. tar -h follows them.
ln -s "$plugins" "$work/pack/VST3"
tar -C "$work/pack" -ch LICENSE.txt list.txt VST3 | xz -T0 -6 > "$work/pack.tar.xz"

sum="$(sha256sum "$work/pack.tar.xz" | cut -d' ' -f1)"
sed -e "s/@VERSION@/$version/" -e "s/@SUM@/$sum/" -e "s/@COUNT@/$(wc -l < "$work/list.txt")/" "$here/install.sh" > "$work/head.sh"
# The plugins start right after the script.
sed -i "s/@START@/$(( $(wc -l < "$work/head.sh") + 1 ))/" "$work/head.sh"
cat "$work/head.sh" "$work/pack.tar.xz" > "$out"
chmod +x "$out"
ls -l "$out"
