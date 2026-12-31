#!/bin/bash
# Cuts the libraries of the macOS build down to what the Linux build reads: 8 GB of files become less than 1 GB.
set -euo pipefail

libraries="$1"
tools="$GITHUB_WORKSPACE/cross/tools"

for folder in "$libraries"/*; do
	case "${folder##*/}" in
	local | ffmpeg | openssl3 | rnnoise | tde2e | tg_owt) ;;
	*) rm -rf "$folder" ;;
	esac
done
find "$libraries" -name '*.dylib' -delete
# Qt's CMake files want its debug libraries to exist.
find "$libraries" -name '*.a' '(' -name '*_debug.a' -o -path '*/Debug*' -o -path '*x86_64*' ')' -exec truncate -s 0 {} +

# A few that nothing links are not made for lipo. They stay as they are.
thin() {
	if "$1/bin/llvm-lipo" "$2" -thin arm64 -output "$2.arm64" 2> /dev/null; then
		mv "$2.arm64" "$2"
	fi
	"$1/llvm/bin/llvm-objcopy" --strip-debug "$2" || echo "$2 stays as it is."
}
export -f thin
find "$libraries" -name '*.a' -size +0 -print0 | xargs -0 -P "$(nproc)" -n 1 bash -c 'thin "$0" "$1"' "$tools"
du -sm "$libraries"
