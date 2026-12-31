#!/usr/bin/env python3
"""Splits a build that must recompile a lot between several machines.

ci_parts.py plan <cache artifact> <parts>     decide whether this push needs them
ci_parts.py prepare                           make the whole build wait less (Windows)
ci_parts.py build <part> <parts> [<commit>]   compile one part of the objects

The commit is the one that the compiler cache comes from. Every machine works
out from it which files recompile, and shares those out in the same way.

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
    return subprocess.run(command, check=True, stdout=subprocess.PIPE, encoding="utf-8").stdout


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
    for text in output("git", "show", f"{commit}:{path}"), Path(path).read_text("utf-8"):
        found = defaultdict(set)
        for key, value in declared.findall(text):
            found[key].update(re.findall(r"\{([a-z0-9_]+)\}", value))
        versions.append(found)
    before, now = versions
    keys = {key for key in before.keys() | now.keys() if before.get(key) != now.get(key)}
    return keys, bool(set().union(*now.values()) - set().union(*before.values()))


def affected(commit):
    """The source files to recompile since a commit, by their #include lines, and what each file costs to compile."""
    subprocess.run(["git", "fetch", "-q", "--no-recurse-submodules", "--depth=1", "origin", commit], check=True)
    changed = output("git", "diff", "--name-only", commit, "HEAD").splitlines()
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
    # CMake adds the precompiled header of a target. Its file under Telegram/cmake lists the sources.
    for path in Path("Telegram/cmake").glob("*.cmake"):
        named = {f"{SOURCES}/{name}" for name in re.findall(r"\w[\w/]*\.(?:cpp|mm|h)\b", path.read_text())}
        for header in named:
            if header.endswith("_pch.h"):
                includers[header].update(name for name in named & files.keys() if not name.endswith(".h"))
    units = {path for path in files if not path.endswith(".h")}
    # Measured in CI: the time grows with the #include lines, and a file with few of them still takes a while.
    costs = {path: 10 + len(files[path]) for path in units}
    # The workflow holds the compiler flags and the settings of ccache. For macOS, .github/cross/ does too.
    workflow = re.sub("@.*", "", os.environ["GITHUB_WORKFLOW_REF"]).split("/", 2)[2]
    if workflow in changed or "Telegram/build/qt_version.py" in changed or (
            workflow.endswith("/mac.yml") and any(path.startswith(".github/cross/") for path in changed)):
        return units, costs
    queue = []
    for path in changed:
        submodule = os.path.isdir(path) and not os.path.islink(path)
        if submodule and not path.startswith("Telegram/ThirdParty/"):
            return units, costs  # A submodule: its headers are everywhere.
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
    return units if f"{SOURCES}/stdafx.h" in seen else units & seen, costs


def plan(artifact, parts):
    commit = cached_commit(artifact)
    if commit:
        count = len(affected(commit)[0])
        print(f"About {count} source files to compile since {commit[:8]}.")
    else:
        count = sys.maxsize
        print("No compiler cache: everything is compiled.")
    used = parts if count >= WORTH_SPLITTING else 0
    with open(os.environ["GITHUB_OUTPUT"], "a") as result:
        print(f"count={used}", file=result)
        print(f"parts={json.dumps(list(range(1, used)))}", file=result)
        print(f"commit={commit or ''}", file=result)


def ninja(*arguments):
    return ("ninja", "-f", "build-Release.ninja", *arguments)


def objects():
    target = "all" if os.name == "nt" else "Telegram"
    paths = output(*ninja("-t", "inputs", target)).splitlines()
    return sorted({path for path in paths if path.endswith((".obj", ".o")) and "cmake_pch." not in path})


def share(paths, part, parts, recompiled, costs):
    """The objects of one part: about as much to compile as every other part has, and as many from the cache."""
    groups = [], []
    for path in sorted(paths):
        source = re.search(r"/(SourceFiles/.+)\.(?:o|obj)$", path.replace("\\", "/"))
        source = source and f"Telegram/{source[1]}"
        groups[source not in recompiled].append((costs.get(source, 10), path))
    mine = []
    for group in groups:
        load = [0] * parts
        for cost, path in sorted(group, key=lambda entry: -entry[0]):
            least = load.index(min(load))
            load[least] += cost
            if least == part:
                mine.append(path)
    return mine


def waiting_less(source):
    """The rules of a Ninja build, changed so that no object waits for libraries and programs it doesn't need.

    CMake lets each object wait for the libraries and programs of its target. Only what they generate matters.
    """
    collected = "|".join(re.findall(r"^# Object build statements for OBJECT_LIBRARY target (\S+)$", source, re.M))
    finished = re.compile(
        rf" (?:\S+\.(?:a|lib)|Release[/\\]\w+(?:\.exe)?|\S+_bundle\$:Release"
        rf"|(?:\S+[/\\])?(?:{collected})\$:Release)(?= |$)")

    def shortened(line):
        if not line.startswith("build ") or "_LINKER__" in line:
            return line
        # What a command reads itself stays: the hash of the widget helper is compiled into the app.
        kept, order, waited = line.partition(" || ") if ": CUSTOM_COMMAND" in line else ("", "", line)
        return kept + order + finished.sub("", waited)

    return "\n".join(map(shortened, source.split("\n")))


def only_objects():
    source = Path("CMakeFiles/impl-Release.ninja").read_text()
    Path("CMakeFiles/ci_part.ninja").write_text(waiting_less(source))
    return Path("build-Release.ninja").read_text().replace(
        "include CMakeFiles/impl-Release.ninja", "include CMakeFiles/ci_part.ninja")


def build(name, targets):
    escaped = (re.sub(r"([$ :])", r"$\1", path) for path in targets)
    Path(f"{name}.ninja").write_text(
        f"{only_objects()}\nbuild {name}: phony {' '.join(escaped)}\n")
    subprocess.run(["ninja", "-f", f"{name}.ninja", name], check=True)


def prepare():
    """Changes the Ninja build: objects wait less, and this script compiles the precompiled headers."""
    path = Path("CMakeFiles/impl-Release.ninja")
    launcher = f"{sys.executable} {Path(__file__).resolve()} compile".replace("$", "$$")
    changed, count = re.subn(
        r"^build \S+cmake_pch\.cxx\.obj:.*\n(?:  .*\n)*?  LAUNCHER = ", lambda found: f"{found[0]}{launcher} ",
        waiting_less(path.read_text()), flags=re.M)
    path.write_text(changed)
    print(f"{count} precompiled headers get a checksum.")


def compile_header(command):
    """Compiles a precompiled header and writes a checksum of what went into it next to it.

    WHY: MSVC never writes the same .pch twice, so ccache reads this instead. Otherwise no machine could use
    another one's objects, and every compilation would hash hundreds of megabytes.
    """
    result = subprocess.run(command, stdout=subprocess.PIPE)
    sys.stdout.buffer.write(result.stdout)
    if result.returncode:
        sys.exit(result.returncode)
    included = re.findall(rb"^Note: including file: *(.+?)\r?$", result.stdout, re.M)
    if not included:
        sys.exit("The compiler named no included files.")
    total = hashlib.sha256("\0".join(command).encode())
    for name in sorted({os.path.normpath(os.fsdecode(name)) for name in included}):
        total.update(f"\0{name}\0{hashlib.sha256(Path(name).read_bytes()).hexdigest()}".encode())
    (pch,) = (argument[3:] for argument in command if argument.startswith("/Fp"))
    Path(f"{pch}.sum").write_text(total.hexdigest())


def main():
    command, *arguments = sys.argv[1:]
    if command == "plan":
        plan(arguments[0], int(arguments[1]))
        return
    if command == "compile":
        compile_header(arguments)
        return
    known = set(), {}
    if len(arguments) > 2:
        try:
            known = affected(arguments[2])
        except subprocess.CalledProcessError as error:
            print(f"::warning::This machine shares out the objects by number only: {error}")
    os.chdir("out")
    if command == "prepare":
        prepare()
    elif command == "build":
        part, parts = map(int, arguments[:2])
        build("ci_part", share(objects(), part, parts, *known))
    else:
        sys.exit(__doc__)


if __name__ == "__main__":
    main()
