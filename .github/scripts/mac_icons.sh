#!/bin/bash
# Compiles the app icons into a folder. Only Xcode can do it: mac_icons.sh <folder>
set -euo pipefail

mkdir -p "$1"
out="$(cd "$1" && pwd)"
cd "$(dirname "$0")/../../Telegram/Telegram"
others=()
for icon in AppIcon-*.icon; do
	name="${icon%.icon}"
	[ "$name" = AppIcon-Default ] || others+=(--alternate-app-icon "$name")
done
xcrun actool AppIcon-*.icon --compile "$out" --output-format human-readable-text --notices --warnings \
	--output-partial-info-plist "$RUNNER_TEMP/icons.plist" --app-icon AppIcon-Default --include-all-app-icons "${others[@]}" \
	--enable-on-demand-resources NO --development-region en --target-device mac \
	--minimum-deployment-target 12.0 --platform macosx --bundle-identifier one.ayugram.AyuGramDesktop
[ -s "$out/Assets.car" ] && [ -s "$out/AppIcon-Default.icns" ]
ls -l "$out"
