#!/usr/bin/env python3
"""Fetches the macOS SDK and the runtime libraries of Apple's compilers.

They come from Apple's update server on every run, because Apple allows
nobody else to hand them out. So they stay out of caches and artifacts.
"""

import hashlib
import lzma
import os
import struct
import sys
import urllib.request
import xml.etree.ElementTree as ElementTree
import zlib
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

# The Command Line Tools for Xcode 27.3, with the SDK of macOS 27.3.
SOURCE = "https://swcdn.apple.com/content/downloads/08/36/142-28105-A_F0FG4R1Z8A/izhlhjech0hbdntjjczgxtbxekul3hbw4l/"
TOOLS = "Library/Developer/CommandLineTools/"
PACKAGES = {
    "CLTools_macOSNMOS_SDK.pkg": "c83c0a30f02c70b1b36bc0b82aa8216ae8e0fb51fd768ce09072d7a1d4b356ec",
    "CLTools_Executables.pkg": "79e98a9a124171de68b51f0bad7ae9fef2dd285a556d9ca54a6177db7bb9608e",
}


def wanted(name):
    """Where a file of the packages goes, or None."""
    name = name.removeprefix("./")
    if not name.startswith(TOOLS):
        return None
    name = name[len(TOOLS):]
    if name.startswith("SDKs/MacOSX"):
        _, _, inside = name[len("SDKs/"):].partition("/")
        return f"MacOSX.sdk/{inside}" if inside and not inside.startswith("usr/share/") else None
    if name.startswith("usr/lib/swift/macosx/"):
        return name[len("usr/lib/"):]
    if name.endswith("/lib/darwin/libclang_rt.osx.a"):
        return "libclang_rt.osx.a"
    return None


def payload(package):
    """The compressed pieces of the archive in a package."""
    magic, header, _, packed, _, _ = struct.unpack_from(">4sHHQQI", package)
    if magic != b"xar!":
        sys.exit("not a package")
    contents = ElementTree.fromstring(zlib.decompress(package[header:header + packed]))
    (data,) = [file.find("data") for file in contents.iter("file") if file.findtext("name") == "Payload"]
    position = header + packed + int(data.findtext("offset"))
    end = position + int(data.findtext("length"))
    if package[position:position + 4] != b"pbzx":
        sys.exit("unknown payload")
    position += 12
    while position < end:
        _, size = struct.unpack_from(">QQ", package, position)
        position += 16
        yield package[position:position + size]
        position += size


def unpack(piece):
    return lzma.decompress(piece) if piece[:6] == b"\xfd7zXZ\0" else bytes(piece)


def extract(package, target, threads):
    archive = b"".join(threads.map(unpack, payload(package)))
    position = 0
    while True:
        if archive[position:position + 6] != b"070707":
            sys.exit("broken archive")
        mode = int(archive[position + 18:position + 24], 8)
        length = int(archive[position + 59:position + 65], 8)
        size = int(archive[position + 65:position + 76], 8)
        start = position + 76 + length
        name = archive[position + 76:start - 1].decode()
        position = start + size
        if name == "TRAILER!!!":
            return
        place = wanted(name)
        if place is None or mode & 0o170000 == 0o040000:
            continue
        path = target / place
        path.parent.mkdir(parents=True, exist_ok=True)
        if mode & 0o170000 == 0o120000:
            path.symlink_to(archive[start:position].decode())
        else:
            path.write_bytes(archive[start:position])


def main():
    target = Path(sys.argv[1])

    def fetch(name):
        with urllib.request.urlopen(SOURCE + name) as answer:
            package = answer.read()
        if hashlib.sha256(package).hexdigest() != PACKAGES[name]:
            sys.exit(f"{name} is not the expected file")
        return package

    with ThreadPoolExecutor() as downloads, ThreadPoolExecutor(os.cpu_count()) as threads:
        for package in downloads.map(fetch, PACKAGES):
            extract(memoryview(package), target, threads)


main()
