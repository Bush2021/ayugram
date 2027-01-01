#!/bin/bash
# Runs the tests of the Linux Debug build, then starts the app without a screen and takes pictures of it.
# Needs Xvfb, xdotool and ImageMagick. Never signs in to an account.
set -uo pipefail

cd "$(dirname "$0")/../.."
OUT="$PWD/out"
SHOTS="${1:-$PWD/out/check}"
rm -rf "$SHOTS"
mkdir -p "$SHOTS"

WORK="$(mktemp -d)"
FAILED=()

export DISPLAY=":${CHECK_DISPLAY:-93}"
Xvfb "$DISPLAY" -screen 0 1280x900x24 -nolisten tcp > "$SHOTS/xvfb.log" 2>&1 &
XVFB=$!
trap 'kill $XVFB 2> /dev/null; rm -rf "$WORK"' EXIT
for _ in $(seq 50); do xdotool getdisplaygeometry > /dev/null 2>&1 && break; sleep 0.2; done

binary() {
	find "$OUT" -type f -name "$1" -path '*Debug*' -perm -u+x | head -1
}

shot() {
	import -window root "$SHOTS/$1.png"
}

result() {
	echo "$1 $2"
	if [ "$1" = FAIL ]; then
		grep -a -A5 '^FAIL' "$SHOTS/$2.log" || tail -30 "$SHOTS/$2.log"
		FAILED+=("$2")
	fi
}

run_test() {
	local name="$1" file code
	file="$(binary "$name")"
	if [ -z "$file" ]; then
		echo "not built" > "$SHOTS/$name.log"
		result FAIL "$name"
		return
	fi
	(cd "$WORK" && timeout 300 "$file") > "$SHOTS/$name.log" 2>&1
	code=$?
	echo "exit code $code" >> "$SHOTS/$name.log"
	[ $code = 0 ] && result PASS "$name" || result FAIL "$name"
}

# test_text stays open after its last check, so its picture shows the text it drew.
run_text_test() {
	local name=test_text file pid
	file="$(binary "$name")"
	# It measures text, so it gets the app's own fonts and not those of the machine.
	cat > "$WORK/fonts.conf" <<-CONF
		<?xml version="1.0"?>
		<!DOCTYPE fontconfig SYSTEM "urn:fontconfig:fonts.dtd">
		<fontconfig><dir>$PWD/Telegram/lib_ui/fonts</dir><cachedir>$WORK/fonts</cachedir></fontconfig>
	CONF
	(cd "$WORK" && FONTCONFIG_FILE="$WORK/fonts.conf" exec "$file") > "$SHOTS/$name.log" 2>&1 &
	pid=$!
	for _ in $(seq 120); do
		sleep 1
		grep -q '^test_text: [0-9]* failures' "$SHOTS/$name.log" && break
		kill -0 $pid 2> /dev/null || break
	done
	sleep 1
	shot "$name"
	kill $pid 2> /dev/null
	wait $pid 2> /dev/null

	# A known failure that is gone fails too, so the list can't go stale.
	sed -n 's/^FAILED: //p' "$SHOTS/$name.log" | sort > "$WORK/failed"
	sed -n "s/^$name: //p" .github/scripts/linux_known_failures.txt | sort > "$WORK/known"
	if ! grep -q '^test_text: [0-9]* failures' "$SHOTS/$name.log"; then
		echo "did not finish" >> "$SHOTS/$name.log"
		result FAIL "$name"
	elif ! diff "$WORK/known" "$WORK/failed" > "$WORK/diff"; then
		{ echo "Known failures (<) and failures now (>):"; cat "$WORK/diff"; } >> "$SHOTS/$name.log"
		result FAIL "$name"
	else
		while read -r line; do
			echo "::warning::$name still fails a known check: $line"
		done < "$WORK/known"
		if [ -s "$WORK/known" ]; then result KNOWN-FAILURES "$name"; else result PASS "$name"; fi
	fi
}

run_app() {
	local file pid changed state=FAIL
	file="$(binary AyuGram)"
	mkdir "$WORK/app"
	"$file" -debug -noupdate -workdir "$WORK/app" > "$SHOTS/app.log" 2>&1 &
	pid=$!
	for _ in $(seq 90); do
		sleep 1
		kill -0 $pid 2> /dev/null || break
		xdotool search --onlyvisible --name '.*' > /dev/null 2>&1 && break
	done
	sleep 8
	shot app-start
	# The window opens in the middle of the screen, with Settings in its top right corner.
	xdotool mousemove 981 177 click 1
	sleep 3
	shot app-settings
	changed="$(compare -metric AE "$SHOTS/app-start.png" "$SHOTS/app-settings.png" null: 2>&1 | grep -o '^[0-9]*')"
	echo "Settings changed $changed pixels" >> "$SHOTS/app.log"
	if kill -0 $pid 2> /dev/null; then
		"$file" -workdir "$WORK/app" -quit >> "$SHOTS/app.log" 2>&1
		for _ in $(seq 30); do kill -0 $pid 2> /dev/null || break; sleep 1; done
		if kill -0 $pid 2> /dev/null; then
			echo "did not quit" >> "$SHOTS/app.log"
			kill -9 $pid
		else
			wait $pid && [ "${changed:-0}" -gt 100000 ] && state=PASS
		fi
	else
		wait $pid
		echo "exit code $?" >> "$SHOTS/app.log"
	fi
	cp "$WORK/app/log.txt" "$SHOTS/app-log.txt" 2> /dev/null
	result $state app
}

for name in \
	test_stories_content \
	test_bot_menu_hold \
	test_ayu_markdown_copy \
	test_ayu_openai_protocol \
	test_ayu_secret_chats_import \
	test_calls_broadcast \
	test_export_formats \
	test_iv_editor_table_grid \
	test_mtproto_aes \
	test_speech_model_rules \
	test_update_unpack \
	test_update_verify \
	test_wallet_card_tint \
	test_wallet_phrase_shares
do
	run_test "$name"
done
run_text_test
run_app

if [ ${#FAILED[@]} -gt 0 ]; then
	echo "Failed: ${FAILED[*]}"
	exit 1
fi
echo "Nothing new failed."
