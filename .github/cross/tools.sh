#!/bin/bash
# Downloads the tools of the macOS build on Linux. The workflow caches them under the hash of this file.
set -euo pipefail

tools="$GITHUB_WORKSPACE/cross/tools"
repo="$(cd "$(dirname "$0")/../.." && pwd)"
qt="$(sed -n "s/.*\['QT'\] = '\(.*\)'/\1/p" "$repo/Telegram/build/qt_version.py")"
rm -rf "$tools"
mkdir -p "$tools"/{llvm,bin,qt}
cd "$(mktemp -d)"

fetch() {
	curl -sSfL --retry 5 -o "$1" "$3"
	echo "$2  $1" | sha256sum -c -
}

# Clang stays on the major version of the Clang in Xcode.
fetch swift.tar.gz 7c3c966b31d94e26f526cf47d930b2915f7c1019e1090a84051b02eae689c211 \
	https://download.swift.org/swift-6.4.4-release/ubuntu2404-aarch64/swift-6.4.4-RELEASE/swift-6.4.4-RELEASE-ubuntu24.04-aarch64.tar.gz
tar -xzf swift.tar.gz -C "$tools/llvm" --strip-components=2 --wildcards \
	'*/usr/bin/clang' '*/usr/bin/clang++' '*/usr/bin/clang-21' \
	'*/usr/bin/swiftc' '*/usr/bin/swift-driver' '*/usr/bin/swift-frontend' \
	'*/usr/bin/llvm-ar' '*/usr/bin/llvm-ranlib' '*/usr/bin/llvm-nm' '*/usr/bin/llvm-objcopy' '*/usr/bin/llvm-objdump' \
	'*/usr/lib/clang/*/include' '*/usr/lib/swift/host/*.so' '*/usr/lib/swift/linux/*.so'

# Swift's own LLD refuses to link for macOS.
fetch llvm.tar.zst 788ba56506544d98bb5a29e59ac1c80055d879faeb5b1c6c74c199a39ad68f38 \
	https://github.com/llvm/llvm-project/releases/download/llvmorg-23.1.8/LLVM-23.1.8-Linux-ARM64.tar.zst
tar --use-compress-program='zstd -d --long=31' -xf llvm.tar.zst -C "$tools/bin" --strip-components=2 --wildcards \
	'*/bin/lld' '*/bin/ld64.lld' '*/bin/llvm-libtool-darwin' '*/bin/llvm-lipo'

fetch rcodesign.tar.gz 4af92c87ddf52f5f2d1258a3b4e56c7dcb8f1b2468df744976c5f139e031961f \
	https://github.com/indygreg/apple-platform-rs/releases/download/apple-codesign/0.29.0/apple-codesign-0.29.0-aarch64-unknown-linux-musl.tar.gz
tar -xzf rcodesign.tar.gz -C "$tools/bin" --strip-components=1 --wildcards '*/rcodesign'

fetch ccache.tar.xz c39dee23d2c9f65d1cfff62d44d93511d7f618978b4b436da806b137fe9799b4 \
	https://github.com/ccache/ccache/releases/download/v4.14.4/ccache-4.14.4-linux-aarch64-glibc.tar.xz
tar -xf ccache.tar.xz -C "$tools/bin" --strip-components=1 --wildcards '*/ccache'

# Qt's own programs in the libraries are for macOS, so those of the same version for Linux stand in.
python3 -m venv aqt
aqt/bin/pip -q install aqtinstall==3.3.0
aqt/bin/aqt install-qt linux_arm64 desktop "$qt" linux_gcc_arm64 -O "$PWD/qt" -m qtshadertools \
	--archives qtbase icu qtsvg qtshadertools > aqt.log 2>&1 || { tail -30 aqt.log; exit 1; }
mv "$(dirname "$(dirname "$(find qt -name moc -type f)")")"/* "$tools/qt/"
# They load OpenGL, which the machine doesn't have.
sudo apt-get update -qq
sudo apt-get install -y -qq --no-install-recommends libegl1 libgl1 libopengl0 > /dev/null
cp -L /usr/lib/aarch64-linux-gnu/lib{EGL.so.1,GL.so.1,GLX.so.0,OpenGL.so.0,GLdispatch.so.0} "$tools/qt/lib/"

du -sh "$tools"/*
