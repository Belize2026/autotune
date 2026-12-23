#!/bin/bash
# Tries the Linux installer in an empty home folder.
# Use: installer/linux/test.sh <the .run file> <folder with the .vst3 plugins>
set -euo pipefail
run="$(readlink -f "$1")"; plugins="$(cd "$2" && pwd)"
home="$(mktemp -d)"; trap 'rm -rf "$home"' EXIT
export HOME="$home"
say() { echo "ok: $1"; }
count() { find "$home/.vst3" -mindepth 1 -maxdepth 1 | wc -l; }
want="$(ls -d "$plugins"/*.vst3 | wc -l)"

if bash "$run" < /dev/null; then exit 1; fi
[ "$(count)" -eq 0 ]; say "nothing is installed until somebody agrees"

mkdir -p "$home/.vst3/Not Ours.vst3" "$home/.vst3/MSG.vst3" "$home/.vst3/MSG Master.vst3"
touch "$home/.vst3/MSG.vst3/old file"
bash "$run" --agree
diff -rq "$plugins" "$home/.vst3" | grep -v "Only in $home/.vst3: Not Ours.vst3" && exit 1
[ "$(count)" -eq $((want + 1)) ]; say "all $want plugins are there and the same, old ones are replaced, other people's are left alone"
bash "$run" --agree > /dev/null; [ "$(count)" -eq $((want + 1)) ]; say "a second time works too"

bash "$run" --uninstall
[ "$(count)" -eq 1 ] && [ -d "$home/.vst3/Not Ours.vst3" ]; say "uninstall takes away ours only"

# One wrong byte, like a download that went bad.
cp "$run" "$home/bad.run"; at=$(( $(stat -c %s "$run") / 2 ))
printf 'X' | dd of="$home/bad.run" bs=1 seek="$at" conv=notrunc status=none
if cmp -s "$run" "$home/bad.run"; then printf 'Y' | dd of="$home/bad.run" bs=1 seek="$at" conv=notrunc status=none; fi
if bash "$home/bad.run" --agree; then exit 1; fi
[ "$(count)" -eq 1 ]; say "a damaged file is refused and changes nothing"
