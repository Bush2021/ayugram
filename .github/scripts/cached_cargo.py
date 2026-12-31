#!/usr/bin/env python3
"""Stands in for cargo in the Windows and macOS builds.

The widget helper's Rust library takes minutes to build and changes only with
its submodules, so it is kept next to the compiler cache.
"""

import hashlib
import os
import shutil
import subprocess
import sys
from pathlib import Path

WINDOWS = sys.platform == "win32"
workspace = Path(os.environ["TBUILD" if WINDOWS else "GITHUB_WORKSPACE"])
rust = workspace / "ThirdParty/rust"
os.environ["RUSTUP_HOME"] = str(rust / "rustup")
os.environ["CARGO_HOME"] = str(rust / "cargo")


def output(*command):
    return subprocess.run(command, check=True, stdout=subprocess.PIPE).stdout


def value(arguments, name):
    return arguments[arguments.index(name) + 1] if name in arguments[:-1] else None


def cache_key(arguments):
    total = hashlib.sha256("\0".join(arguments).encode())
    for name in ("MACOSX_DEPLOYMENT_TARGET", "RUSTFLAGS", "CARGO_ENCODED_RUSTFLAGS", "VCToolsVersion"):
        total.update(f"\0{name}={os.environ.get(name, '')}".encode())
    total.update(output(str(rust / "cargo/bin/rustc"), "--version", "--verbose"))
    if not WINDOWS:
        total.update(output("xcodebuild", "-version"))
    root = workspace / os.environ["REPO_NAME"]
    total.update(output("git", "-C", str(root), "ls-tree", "HEAD", "Telegram/ThirdParty/"))
    return total.hexdigest()[:32]


def main():
    arguments = sys.argv[1:]
    cargo = [str(rust / "cargo/bin/cargo"), *arguments]
    directory, target = value(arguments, "--target-dir"), value(arguments, "--target")
    if arguments[:1] != ["rustc"] or not directory or not target:
        sys.exit(subprocess.run(cargo).returncode)

    built = Path(directory, target, "release")
    names = (("twidget_helper_ffi.lib", "twidget_helper_ffi.d") if WINDOWS
        else ("libtwidget_helper_ffi.a", "libtwidget_helper_ffi.d"))
    cache = Path(os.environ["CCACHE_DIR"], "rust")
    saved = cache / cache_key(arguments)
    if all((saved / name).is_file() for name in names):
        print(f"Using the saved Rust library {saved.name}.")
        built.mkdir(parents=True, exist_ok=True)
        for name in names:
            shutil.copyfile(saved / name, built / name)
        return

    result = subprocess.run(cargo).returncode
    if result:
        sys.exit(result)
    shutil.rmtree(cache, ignore_errors=True)
    saved.mkdir(parents=True)
    for name in names:
        shutil.copyfile(built / name, saved / name)


if __name__ == "__main__":
    main()
