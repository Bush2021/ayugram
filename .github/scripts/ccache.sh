#!/usr/bin/env bash
# Keeps the compiler cache of the builds. It travels as a
# build artifact, because together with the libraries it would outgrow the
# repository's 10 GB of Actions cache.
#
#   ccache.sh install          download ccache and point the later steps at it
#   ccache.sh restore <name>   unpack the newest cache artifact with that name
#   ccache.sh parts <n> <job>  collect what the other machines of this run compiled
#   ccache.sh pack             drop what no longer fits, print the statistics and archive
set -euo pipefail

version=4.14.4

# The tar of both systems unpacks zip files. On Windows, bash finds another one first.
tar=tar
if [ "$RUNNER_OS" = Windows ]; then
	tar="$(cygpath "$SYSTEMROOT")/System32/tar.exe"
fi
unzip=("$tar" -xf)
if [ "$RUNNER_OS" = Linux ]; then
	unzip=(unzip -qo)
fi

# The numbers of the language keys, without which a new key renumbers the ones after it.
generated="$(cd "$(dirname "$0")/../.." && pwd)/out/Telegram/gen"

case "${1:-}" in
install)
	case "$RUNNER_OS" in
	Windows)
		archive="ccache-$version-windows-x86_64.zip"
		sum=e3084bd3660319dd27d561edb95e33a926b11ca1617985ea50ed8a2ec24fe80e
		;;
	macOS)
		archive="ccache-$version-darwin.tar.gz"
		sum=de1429cbcd37d761c5b01153aa99f6f7df7b9a6796d0bd6661bea72782954c72
		;;
	esac
	cd "$RUNNER_TEMP"
	curl -sSfL --retry 5 -o "$archive" \
		"https://github.com/ccache/ccache/releases/download/v$version/$archive"
	if command -v sha256sum > /dev/null; then
		echo "$sum  $archive" | sha256sum -c -
	else
		echo "$sum  $archive" | shasum -a 256 -c -
	fi
	rm -rf ccache-bin
	mkdir ccache-bin
	"$tar" -xf "$archive" -C ccache-bin
	bin="$(dirname "$(find "$PWD/ccache-bin" -type f \( -name ccache -o -name ccache.exe \) | head -1)")"
	if [ "$RUNNER_OS" = Windows ]; then
		bin="$(cygpath -w "$bin")"
	fi
	echo "$bin" >> "$GITHUB_PATH"
	"$bin/ccache" --version | head -1
	;;
restore)
	mkdir -p "$CCACHE_DIR"
	# Any branch will do, since the key of an entry covers everything it was compiled from.
	id="$(gh api "repos/$GITHUB_REPOSITORY/actions/artifacts?name=$2&per_page=50" \
		--jq "[.artifacts[] | select((.expired | not)
			and (.workflow_run.head_repository_id == .workflow_run.repository_id))]
			| max_by(.created_at) | .id // empty")"
	if [ -z "$id" ]; then
		echo "::notice::No compiler cache yet: everything is compiled."
		exit 0
	fi
	cd "$RUNNER_TEMP"
	if ! gh api "repos/$GITHUB_REPOSITORY/actions/artifacts/$id/zip" > ccache-restore.zip \
		|| ! "${unzip[@]}" ccache-restore.zip \
		|| ! "$tar" -xf ccache.tar -C "$CCACHE_DIR"; then
		echo "::warning::The compiler cache could not be restored: everything is compiled."
		rm -rf "$CCACHE_DIR"
		mkdir -p "$CCACHE_DIR"
	fi
	if [ -d "$CCACHE_DIR/lang" ]; then
		mkdir -p "$generated"
		cp "$CCACHE_DIR"/lang/* "$generated/"
	fi
	rm -f ccache-restore.zip ccache.tar
	;;
parts)
	# Each machine uploads ccache-part-<number>. One that failed or still waits in the queue is not waited for.
	parts="$RUNNER_TEMP/ccache-parts"
	mkdir -p "$parts"
	run="repos/$GITHUB_REPOSITORY/actions/runs/$GITHUB_RUN_ID"
	left="$(seq 1 $(($2 - 1)))"
	cd "$RUNNER_TEMP"
	while [ -n "$left" ]; do
		running="$(gh api "$run/jobs?per_page=100" \
			--jq "[.jobs[] | select((.name | startswith(\"$3\")) and .status == \"in_progress\")] | length" || echo 1)"
		found="$(gh api "$run/artifacts?per_page=100" --jq '.artifacts[] | "\(.name) \(.id)"' || true)"
		waiting=
		for part in $left; do
			id="$(awk -v name="ccache-part-$part" '$1 == name { print $2 }' <<< "$found" | tail -1)"
			if [ -n "$id" ] \
				&& gh api "repos/$GITHUB_REPOSITORY/actions/artifacts/$id/zip" > part.zip \
				&& "${unzip[@]}" part.zip && "$tar" -xf ccache-part.tar -C "$parts"; then
				echo "$(date +%T) Part $part is here."
			else
				waiting="$waiting $part"
			fi
		done
		left="${waiting# }"
		if [ -n "$left" ] && [ "$running" = 0 ]; then
			echo "::warning::Compiling parts $left here, because their machines gave nothing."
			break
		fi
		[ -z "$left" ] || sleep 10
	done
	rm -f part.zip ccache-part.tar
	;;
pack)
	# WHY: at its size limit ccache empties one directory after another, and what
	# this build used goes with it. By age, only what no recent build used goes.
	for age in 3d 1d 10800s; do
		[ "$(du -sm "$CCACHE_DIR" | cut -f1)" -gt 3000 ] || break
		ccache --evict-older-than "$age" > /dev/null
	done
	ccache --show-stats --verbose
	ccache --zero-stats > /dev/null
	rm -f "$CCACHE_DIR/ccache.conf"
	if [ -s "$generated/lang_auto.indices" ] && [ -s "$generated/lang_auto.tags" ]; then
		mkdir -p "$CCACHE_DIR/lang"
		cp "$generated/lang_auto.indices" "$generated/lang_auto.tags" "$CCACHE_DIR/lang/"
	fi
	"$tar" -cf "$RUNNER_TEMP/ccache.tar" -C "$CCACHE_DIR" .
	ls -l "$RUNNER_TEMP/ccache.tar"
	;;
*)
	echo "Usage: $0 install | restore <name> | parts <n> <job> | pack" >&2
	exit 1
	;;
esac
