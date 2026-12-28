#!/bin/bash
# Puts together what the macOS build needs on a Linux machine, out of tools.sh, apple.py and the macOS libraries.
set -euo pipefail

here="$(cd "$(dirname "$0")" && pwd)"
repo="$(cd "$here/../.." && pwd)"
cross="$GITHUB_WORKSPACE/cross"
tools="$cross/tools"
sdk="$cross/apple/MacOSX.sdk"
llvm="$tools/llvm/bin"
libraries="$GITHUB_WORKSPACE/Libraries"
qt="$(sed -n "s/.*\['QT'\] = '\(.*\)'/\1/p" "$repo/Telegram/build/qt_version.py")"

for folder in bin libexec; do
	for program in "$libraries/local/Qt-$qt/$folder"/*; do
		native="$tools/qt/$folder/${program##*/}"
		[ -f "$native" ] && [ -x "$native" ] || continue
		option=
		# The app's Qt is built without zstd.
		[ "${program##*/}" != rcc ] || option=--no-zstd
		rm "$program"
		printf '#!/bin/sh\nexec "%s" %s "$@"\n' "$native" "$option" > "$program"
		chmod +x "$program"
	done
done

# cached_cargo.py takes Rust from the libraries, where it is the one for macOS.
rm -rf "$GITHUB_WORKSPACE/ThirdParty/rust"
mkdir -p "$GITHUB_WORKSPACE/ThirdParty/rust"
ln -s "$HOME/.cargo" "$GITHUB_WORKSPACE/ThirdParty/rust/cargo"
ln -s "$HOME/.rustup" "$GITHUB_WORKSPACE/ThirdParty/rust/rustup"

# Clang looks for its macOS runtime among its own files.
resources="$("$llvm/clang" -print-resource-dir)"
mkdir -p "$resources/lib/darwin"
cp "$cross/apple/libclang_rt.osx.a" "$resources/lib/darwin/"

# Swift finds Apple's compatibility libraries, its own Clang headers and the module shims in one folder.
# With this SDK it looks for each shim module only in a folder of the same name.
swift="$cross/swift"
mkdir -p "$swift"
ln -s "$cross/apple/swift/macosx" "$swift/macosx"
ln -s "$resources" "$swift/clang"
for name in shims $(sed -nE 's/^module ([A-Za-z_]+).*/\1/p' "$sdk/usr/lib/swift/shims/module.modulemap"); do
	ln -s "$sdk/usr/lib/swift/shims" "$swift/$name"
done

shims="$cross/shims"
cp -R "$here/shims" "$shims"
ln -s "$llvm/llvm-objcopy" "$shims/strip"
ln -s "$llvm/llvm-objcopy" "$shims/install_name_tool"
ln -s "$tools/bin/llvm-libtool-darwin" "$shims/libtool"

# The libraries remember where the macOS machine had them.
sudo mkdir -p /Users
[ -e /Users/runner ] || sudo ln -s "$HOME" /Users/runner

{
	echo "SDKROOT=$sdk"
	echo "MACOSX_DEPLOYMENT_TARGET=12.0"
	echo "CROSS_SDK=$sdk"
	echo "CROSS_LLVM=$llvm"
	echo "CROSS_TOOLS=$tools"
	echo "CROSS_SHIMS=$shims"
	echo "CROSS_SWIFT=$swift"
	echo "CROSS_LIBRARIES=$libraries"
	echo "CROSS_HOST_TOOLS=$cross/host"
	echo "CFLAGS_aarch64_apple_darwin=-target arm64-apple-macos12.0 -isysroot $sdk"
	echo "CC_aarch64_apple_darwin=$llvm/clang"
	echo "CXX_aarch64_apple_darwin=$llvm/clang++"
	echo "AR_aarch64_apple_darwin=$llvm/llvm-ar"
	echo "LANG=C.UTF-8"
} >> "$GITHUB_ENV"
{
	echo "$tools/bin"
	echo "$shims"
} >> "$GITHUB_PATH"
