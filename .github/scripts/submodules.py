#!/usr/bin/env python3
"""Checks out all submodules of a fresh clone at once: submodules.py <clone>

git clones them together, but then fetches their pinned commits one by one.
"""

import subprocess
import sys
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path


def git(directory, *arguments):
    for attempt in range(5):
        result = subprocess.run(["git", "-C", str(directory), *arguments], stdout=subprocess.PIPE, text=True)
        if result.returncode == 0:
            return result.stdout
        time.sleep(2 ** attempt)
    raise RuntimeError(f"git {' '.join(arguments)} failed in {directory}")


def listed(clone):
    """The path, address and commit of every submodule in a clone."""
    if not (clone / ".gitmodules").exists():
        return
    modules = {}
    for line in git(clone, "config", "-f", ".gitmodules", "--list").splitlines():
        name, _, value = line.partition("=")
        name, _, key = name.removeprefix("submodule.").rpartition(".")
        modules.setdefault(name, {})[key] = value
    for module in modules.values():
        entry = git(clone, "ls-tree", "HEAD", module["path"]).split()
        if module.get("update") != "none" and entry[1:2] == ["commit"]:
            yield clone / module["path"], module["url"], entry[2]


def check_out(module):
    path, url, commit = module
    git(path.parent, "init", "-q", str(path.resolve()))
    git(path, "fetch", "-q", "--depth", "1", url, commit)
    git(path, "-c", "advice.detachedHead=false", "checkout", "-q", commit)
    return list(listed(path))


def main():
    waiting = list(listed(Path(sys.argv[1])))
    with ThreadPoolExecutor(16) as threads:
        while waiting:
            waiting = [module for found in threads.map(check_out, waiting) for module in found]


main()
