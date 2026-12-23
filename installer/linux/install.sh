#!/bin/bash
# MSG @VERSION@ for Linux. Run it with:  bash MSG-Installer-Linux.run
# It copies @COUNT@ plugins into ~/.vst3. It does not need your password.
#   --agree      says yes to the licence, for people who install without a screen
#   --uninstall  takes the MSG plugins away again
#   --help       shows this
set -euo pipefail
start=@START@
sum=@SUM@
self="$(readlink -f "$0")"
target="$HOME/.vst3"
agree=no; job=install
for word in "$@"; do
  case "$word" in
    --agree) agree=yes ;;
    --uninstall) job=uninstall ;;
    --help|-h) sed -n '2,6s/^# \{0,1\}//p' "$self"; exit 0 ;;
    *) echo "I do not know $word. Try --help."; exit 2 ;;
  esac
done
if [ "$(id -u)" -eq 0 ] && [ -n "${SUDO_USER:-}" ]; then echo "Please run this without sudo. It only needs your own folder."; exit 1; fi
case "$(uname -m)" in x86_64|amd64) ;; *) echo "Sorry, MSG only works on 64 bit Intel and AMD computers with Linux."; exit 1 ;; esac
command -v xz > /dev/null || { echo "Please install the xz program first (the package is called xz-utils or xz)."; exit 1; }

echo "MSG @VERSION@"
echo "Checking the file..."
if [ "$(tail -n +"$start" "$self" | sha256sum | cut -d' ' -f1)" != "$sum" ]; then echo "This file is damaged. Please download it again. Nothing was changed."; exit 1; fi

mkdir -p "$target"
# Next to the plugins, so the last step is a quick move and never leaves half a plugin.
work="$(mktemp -d "$target/.msg-install.XXXXXX")"; trap 'rm -rf "$work"' EXIT

if [ "$job" = uninstall ]; then
  tail -n +"$start" "$self" | tar -xJ -C "$work" list.txt
  gone=0
  while IFS= read -r name; do if [ -e "$target/$name" ]; then rm -rf "${target:?}/$name"; gone=$((gone + 1)); fi; done < "$work/list.txt"
  echo "Took away $gone MSG plugins. Your songs and settings are still there."
  exit 0
fi

tail -n +"$start" "$self" | tar -xJ -C "$work" || { echo "I could not unpack the plugins. Is your disk full? Nothing was changed."; exit 1; }
if [ "$agree" != yes ]; then
  if [ ! -t 0 ]; then echo "Please run this in a terminal, or add --agree if you agree to the licence."; exit 1; fi
  echo "Next is the licence. Press space to read on, and q when you are done."
  read -r -p "Press Enter to read it. " _
  if command -v less > /dev/null; then less "$work/LICENSE.txt"; else more "$work/LICENSE.txt"; fi
  read -r -p "Do you agree to the licence? Type yes or no: " said
  case "$said" in yes|YES|Yes|y|Y) ;; *) echo "OK. Nothing was installed."; exit 1 ;; esac
fi

done=0
while IFS= read -r name; do
  if [ -e "$target/$name" ]; then mv "$target/$name" "$work/old"; fi
  mv "$work/VST3/$name" "$target/$name"
  rm -rf "$work/old"
  done=$((done + 1))
done < "$work/list.txt"
# MSG Master is the old name of Master Enhancer.
rm -rf "$target/MSG Master.vst3"
echo "Done. $done plugins are in $target"
echo "Now rescan your plugins in your DAW. You will find them under AutismIdol."
exit 0
