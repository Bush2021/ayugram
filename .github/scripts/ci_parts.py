#!/usr/bin/env python3
"""Splits a build that must recompile a lot between several machines.

ci_parts.py plan <cache artifact> <parts>   decide whether this push needs them
ci_parts.py pch                             build the precompiled headers (Windows)
ci_parts.py build <part> <parts>            compile one part of the objects

Every part fills a ccache of its own. The main job compiles part 0, takes in
the others and then runs the whole build, so a wrong plan or a lost part costs
time and never changes the result.
"""

import hashlib
import json
import os
import re
import subprocess
import sys
from collections import defaultdict
from pathlib import Path

SOURCES = "Telegram/SourceFiles"
WORTH_SPLITTING = 150


def output(*command):
    return subprocess.run(command, check=True, stdout=subprocess.PIPE, text=True).stdout


def cached_commit(artifact):
    found = json.loads(output(
        "gh", "api",
        f"repos/{os.environ['GITHUB_REPOSITORY']}/actions/artifacts?name={artifact}&per_page=50"))
    runs = [
        (entry["created_at"], entry["workflow_run"]["head_sha"])
        for entry in found["artifacts"]
        if not entry["expired"]
        and entry["workflow_run"]["head_repository_id"] == entry["workflow_run"]["repository_id"]]
    return max(runs)[1] if runs else None


def language_keys(commit):
    """The changed keys of lang.strings, and whether a tag in it is new."""
    path = "Telegram/Resources/langs/lang.strings"
    declared = re.compile(r'^"([a-z0-9_]+)(?:#[a-z]+)?" = "(.*)";', re.M)
    versions = []
    for text in output("git", "show", f"{commit}:{path}"), Path(path).read_text():
        found = defaultdict(set)
        for key, value in declared.findall(text):
            found[key].update(re.findall(r"\{([a-z0-9_]+)\}", value))
        versions.append(found)
    before, now = versions
    keys = {key for key in before.keys() | now.keys() if before.get(key) != now.get(key)}
    return keys, bool(set().union(*now.values()) - set().union(*before.values()))


def affected(changed, commit):
    """The number of source files to recompile, by their #include lines."""
    include = re.compile(r'^\s*#\s*(?:include|import)\s*[<"]([^>"]+)[>"]', re.M)
    texts = {
        path.as_posix(): path.read_text(errors="ignore")
        for path in Path(SOURCES).rglob("*") if path.suffix in (".h", ".cpp", ".mm")}
    files = {path: include.findall(text) for path, text in texts.items()}
    language = {
        path: set(re.findall(r"\b(?:lng|ayu)_\w+", text)) for path, text in texts.items()}
    includers = defaultdict(set)
    for path, names in files.items():
        for name in names:
            if name.startswith("styles/style_"):
                includers[name].add(path)
            elif name == "lang_auto.h" or name.startswith("scheme"):
                includers[name.split(".")[0].split("-")[0]].add(path)
            else:
                for root in (os.path.dirname(path), SOURCES):
                    candidate = os.path.normpath(os.path.join(root, name)).replace("\\", "/")
                    if candidate in files:
                        includers[candidate].add(path)
                        break
    units = {path for path in files if not path.endswith(".h")}
    # The workflow holds the compiler flags and the settings of ccache. For macOS, .github/cross/ does too.
    workflow = re.sub("@.*", "", os.environ["GITHUB_WORKFLOW_REF"]).split("/", 2)[2]
    if workflow in changed or (
            workflow.endswith("/mac.yml") and any(path.startswith(".github/cross/") for path in changed)):
        return len(units)
    queue = []
    for path in changed:
        submodule = os.path.isdir(path) and not os.path.islink(path)
        if submodule and not path.startswith("Telegram/ThirdParty/"):
            return len(units)  # A submodule: its headers are everywhere.
        name = os.path.basename(path)
        if name.endswith(".style"):
            queue.append(f"styles/style_{name[:-6]}.h")
        elif name.endswith(".tl"):
            queue.append("scheme")
        elif name == "lang.strings":
            keys, new_tag = language_keys(commit)
            if new_tag:
                queue.append("lang_auto")
            queue.extend(path for path, used in language.items() if used & keys)
        else:
            queue.append(path)
    seen = set(queue)
    while queue:
        for path in includers[queue.pop()] - seen:
            seen.add(path)
            queue.append(path)
    return len(units if f"{SOURCES}/stdafx.h" in seen else units & seen)


def plan(artifact, parts):
    commit = cached_commit(artifact)
    if commit:
        subprocess.run(["git", "fetch", "-q", "--depth=1", "origin", commit], check=True)
        count = affected(output("git", "diff", "--name-only", commit, "HEAD").splitlines(), commit)
        print(f"About {count} source files to compile since {commit[:8]}.")
    else:
        count = sys.maxsize
        print("No compiler cache: everything is compiled.")
    used = parts if count >= WORTH_SPLITTING else 0
    with open(os.environ["GITHUB_OUTPUT"], "a") as result:
        print(f"count={used}", file=result)
        print(f"parts={json.dumps(list(range(1, used)))}", file=result)


def ninja(*arguments):
    return ("ninja", "-f", "build-Release.ninja", *arguments)


def objects():
    target = "all" if os.name == "nt" else "Telegram"
    paths = set(output(*ninja("-t", "inputs", target)).splitlines())
    paths = sorted(path for path in paths if path.endswith((".obj", ".o")))
    headers = [path for path in paths if "cmake_pch." in path]
    return headers, [path for path in paths if path not in set(headers)]


def only_objects():
    """The rules of a Ninja build, changed so that a part compiles its own objects and little else.

    CMake lets each object wait for the libraries and programs of its target. Only what they generate matters.
    """
    source = Path("CMakeFiles/impl-Release.ninja").read_text()
    collected = "|".join(re.findall(r"^# Object build statements for OBJECT_LIBRARY target (\S+)$", source, re.M))
    finished = re.compile(
        rf" (?:\S+\.a|Release/\w+|\S+_bundle\$:Release|(?:\S+/)?(?:{collected})\$:Release)(?= |$)")

    def shortened(line):
        if not line.startswith("build ") or "_LINKER__" in line:
            return line
        # What a command reads itself stays: the hash of the widget helper is compiled into the app.
        kept, order, waited = line.partition(" || ") if ": CUSTOM_COMMAND" in line else ("", "", line)
        return kept + order + finished.sub("", waited)

    Path("CMakeFiles/ci_part.ninja").write_text("\n".join(map(shortened, source.split("\n"))))
    return Path("build-Release.ninja").read_text().replace(
        "include CMakeFiles/impl-Release.ninja", "include CMakeFiles/ci_part.ninja")


def build(name, targets):
    rules = "include build-Release.ninja\n" if os.name == "nt" else only_objects()
    escaped = (re.sub(r"([$ :])", r"$\1", path) for path in targets)
    Path(f"{name}.ninja").write_text(
        f"{rules}\nbuild {name}: phony {' '.join(escaped)}\n")
    subprocess.run(["ninja", "-f", f"{name}.ninja", name], check=True)


def precompiled_headers():
    headers, _ = objects()
    build("ci_pch", headers)
    # WHY: MSVC never writes the same .pch twice, so ccache gets a checksum of
    # what went into it. Otherwise no machine could use another one's objects,
    # and every compilation would hash hundreds of megabytes.
    known = {}
    for path in headers:
        listed = output(*ninja("-t", "deps", path)).splitlines()[1:]
        inputs = sorted({line.strip() for line in listed if line.strip()})
        if not inputs:
            sys.exit(f"No dependencies recorded for {path}.")
        total = hashlib.sha256(output(*ninja("-t", "commands", "-s", path)).encode())
        for name in inputs:
            if name not in known:
                known[name] = hashlib.sha256(Path(name).read_bytes()).hexdigest()
            total.update(f"{name}\0{known[name]}\n".encode())
        (pch,) = Path(path).parent.glob("*.pch")
        Path(f"{pch}.sum").write_text(total.hexdigest())
        print(f"{pch}: {len(inputs)} files, {total.hexdigest()}")


def main():
    command, *arguments = sys.argv[1:]
    if command == "plan":
        plan(arguments[0], int(arguments[1]))
        return
    os.chdir("out")
    if command == "pch":
        precompiled_headers()
    elif command == "build":
        part, parts = map(int, arguments)
        build("ci_part", objects()[1][part::parts])
    else:
        sys.exit(__doc__)


if __name__ == "__main__":
    main()
