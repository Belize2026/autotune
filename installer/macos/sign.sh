#!/bin/bash
# Signs the Mac plugins and the installer, so a Mac opens them without a warning.
#   sign.sh start             puts your certificates in a temporary keychain
#   sign.sh plugins <list>    signs every plugin named in build/plugins.txt
#   sign.sh installer <pkg>   signs the installer, sends it to Apple to be checked, and attaches Apple's ticket
#   sign.sh stop              deletes the temporary keychain
# It needs these GitHub secrets: MAC_CERTIFICATES_P12, MAC_CERTIFICATES_PASSWORD, APPLE_ID, APPLE_TEAM_ID, APPLE_APP_PASSWORD.
set -euo pipefail
work="${RUNNER_TEMP:-/tmp}/msg-signing"
chain="$work/msg.keychain-db"

name_of() { security find-identity -v "$chain" | grep -o "\"$1: [^\"]*\"" | head -1 | tr -d '"'; }

case "${1:-}" in
  start)
    for need in MAC_CERTIFICATES_P12 MAC_CERTIFICATES_PASSWORD APPLE_ID APPLE_TEAM_ID APPLE_APP_PASSWORD; do
      if [ -z "${!need:-}" ]; then echo "The secret $need is missing."; exit 1; fi
    done
    umask 077; mkdir -p "$work"
    printf '%s' "$MAC_CERTIFICATES_P12" | base64 --decode > "$work/certificates.p12"
    lock="$(openssl rand -hex 24)"
    security create-keychain -p "$lock" "$chain"
    security set-keychain-settings -lut 21600 "$chain"
    security unlock-keychain -p "$lock" "$chain"
    security import "$work/certificates.p12" -k "$chain" -P "$MAC_CERTIFICATES_PASSWORD" -T /usr/bin/codesign -T /usr/bin/productsign
    rm -f "$work/certificates.p12"
    security set-key-partition-list -S apple-tool:,apple: -s -k "$lock" "$chain" > /dev/null
    # shellcheck disable=SC2046
    security list-keychains -d user -s "$chain" $(security list-keychains -d user | tr -d '"')
    for kind in "Developer ID Application" "Developer ID Installer"; do
      if [ -z "$(name_of "$kind")" ]; then echo "There is no \"$kind\" certificate in the file."; exit 1; fi
    done
    ;;
  plugins)
    who="$(name_of "Developer ID Application")"
    while IFS='|' read -r target product _; do
      for bundle in "build/${target}_artefacts/Release/AU/${product}.component" "build/${target}_artefacts/Release/VST3/${product}.vst3"; do
        # Apple's clock is sometimes busy, so try a few times.
        for try in 1 2 3 4; do
          if codesign --force --options runtime --timestamp --keychain "$chain" -s "$who" "$bundle"; then break; fi
          if [ "$try" = 4 ]; then exit 1; fi
          sleep $((try * 10))
        done
      done
    done < "$2"
    ;;
  installer)
    productsign --timestamp --keychain "$chain" --sign "$(name_of "Developer ID Installer")" "$2" "$work/signed.pkg"
    mv "$work/signed.pkg" "$2"
    xcrun notarytool submit "$2" --apple-id "$APPLE_ID" --team-id "$APPLE_TEAM_ID" --password "$APPLE_APP_PASSWORD" --wait --timeout 90m --output-format json | tee "$work/answer.json"
    if ! grep -Eq '"status" *: *"Accepted"' "$work/answer.json"; then
      id="$(grep -Eo '"id" *: *"[^"]*"' "$work/answer.json" | head -1 | cut -d'"' -f4)"
      xcrun notarytool log "$id" --apple-id "$APPLE_ID" --team-id "$APPLE_TEAM_ID" --password "$APPLE_APP_PASSWORD" || true
      echo "Apple did not accept the installer."; exit 1
    fi
    xcrun stapler staple "$2"
    spctl --assess -vv --type install "$2"
    ;;
  stop)
    security delete-keychain "$chain" 2>/dev/null || true
    rm -rf "$work"
    ;;
  *) echo "Use: sign.sh start | plugins <list> | installer <pkg> | stop"; exit 1 ;;
esac
