#!/usr/bin/env bash
# Keeps the compiler cache of the Windows and macOS builds. It travels as a
# build artifact, because the libraries already fill the repository's 10 GB of
# Actions cache.
#
#   ccache.sh install          download ccache and point the later steps at it
#   ccache.sh restore <name>   unpack the newest cache artifact with that name
#   ccache.sh pack             drop what no longer fits, print the statistics and archive
set -euo pipefail

version=4.14.4

# The tar of both systems unpacks zip files. On Windows, bash finds another one first.
tar=tar
if [ "$RUNNER_OS" = Windows ]; then
	tar="$(cygpath "$SYSTEMROOT")/System32/tar.exe"
fi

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
		|| ! "$tar" -xf ccache-restore.zip \
		|| ! "$tar" -xf ccache.tar -C "$CCACHE_DIR"; then
		echo "::warning::The compiler cache could not be restored: everything is compiled."
		rm -rf "$CCACHE_DIR"
		mkdir -p "$CCACHE_DIR"
	fi
	rm -f ccache-restore.zip ccache.tar
	;;
pack)
	ccache --cleanup > /dev/null
	ccache --show-stats --verbose
	ccache --zero-stats > /dev/null
	"$tar" -cf "$RUNNER_TEMP/ccache.tar" -C "$CCACHE_DIR" .
	ls -l "$RUNNER_TEMP/ccache.tar"
	;;
*)
	echo "Usage: $0 install | restore <name> | pack" >&2
	exit 1
	;;
esac
