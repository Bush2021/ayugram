#!/bin/bash
# Adds what only Xcode would to a built AyuGram.app and signs it: finish.sh <app> <folder with the compiled icons>
# The certificate has to stay the same, see .github/scripts/sign_mac_app.sh.
set -euo pipefail

app="$1"
icons="$2"
: "${MACOS_SIGNING_P12:?}" "${MACOS_SIGNING_P12_PASSWORD:?}"
plists="$(cd "$(dirname "$0")/../../Telegram/Telegram" && pwd)"
rcodesign="$CROSS_TOOLS/bin/rcodesign"
helper=Contents/Helpers/TelegramWidgetHelper
updater=Contents/Frameworks/Updater
root=319452cb1669c91830f54798e05a752dba134bfe

cp "$icons"/{Assets.car,AppIcon-Default.icns} "$app/Contents/Resources/"
# Xcode's icon compiler writes the names of the icons without a suffix.
sed -i 's/>AppIcon-Default\.icns</>AppIcon-Default</' "$app/Contents/Info.plist"
printf 'APPL????' > "$app/Contents/PkgInfo"

secrets="$(mktemp -d)"
trap 'rm -rf "$secrets"' EXIT
printf '%s' "$MACOS_SIGNING_P12" | base64 --decode > "$secrets/signing.p12"
printf '%s' "$MACOS_SIGNING_P12_PASSWORD" > "$secrets/password"

# rcodesign signs the nested programs again together with the app, so their settings go here too.
"$rcodesign" sign --p12-file "$secrets/signing.p12" --p12-password-file "$secrets/password" --timestamp-url none \
	--entitlements-xml-file "$plists/Telegram.entitlements" \
	--entitlements-xml-file "$updater:$plists/Telegram.entitlements" \
	--entitlements-xml-file "$helper:$plists/TelegramWidgetHelperDirect.entitlements" \
	--binary-identifier "$helper:com.tdesktop.Telegram.WidgetHelper" \
	--code-signature-flags "$helper:runtime" \
	"$app"

check() {
	"$rcodesign" print-signature-info "$app/$1" |
		grep -F "designated(3): 0: (identifier \"$2\") and (certificate root = H\"$root\")" ||
		{ echo "$1 is not signed as before"; exit 1; }
}
check Contents/MacOS/AyuGram one.ayugram.AyuGramDesktop
check "$helper" com.tdesktop.Telegram.WidgetHelper
check "$updater" Updater
