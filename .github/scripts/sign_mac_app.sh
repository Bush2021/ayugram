#!/bin/bash
# Signs a built AyuGram.app with the fork's code signing certificate.
# macOS keeps privacy permissions such as screen recording only while an
# app's signing certificate stays the same, so never replace this one.
set -euo pipefail

app="$1"
: "${MACOS_SIGNING_P12:?}" "${MACOS_SIGNING_P12_PASSWORD:?}"
repo="$(cd "$(dirname "$0")/../.." && pwd)"
keychain="$RUNNER_TEMP/signing.keychain-db"
p12="$RUNNER_TEMP/signing.p12"
password="$(uuidgen)"
trap 'security delete-keychain "$keychain" 2>/dev/null || true; rm -f "$p12"' EXIT

security create-keychain -p "$password" "$keychain"
security set-keychain-settings -lut 3600 "$keychain"
security unlock-keychain -p "$password" "$keychain"
security list-keychains -d user -s "$keychain" $(security list-keychains -d user | xargs)
printf '%s' "$MACOS_SIGNING_P12" | base64 --decode > "$p12"
security import "$p12" -k "$keychain" -P "$MACOS_SIGNING_P12_PASSWORD" -T /usr/bin/codesign
security set-key-partition-list -S apple-tool:,apple:,codesign: -s -k "$password" "$keychain" > /dev/null
identity="$(security find-certificate -c Bush2021 -Z "$keychain" | awk '/^SHA-1 hash:/ { print $3 }')"

python3 "$repo/Telegram/build/sign_mac.py" \
  --identity "$identity" \
  --keychain "$keychain" \
  --entitlements "$repo/Telegram/Telegram/Telegram.entitlements" \
  "$app"
codesign -dvv "$app" 2>&1 | grep -E '^(Identifier|Authority)='
codesign -d -r- "$app"
