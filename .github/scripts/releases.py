#!/usr/bin/env python3
"""Publishes builds and keeps the auto-update feed.

The feed and every update package live on the `updates` prerelease.
Clients read FEED there and pick the newest entry among the channels they
follow: stable; beta and stable; or nightly, beta and stable. Every package
is signed for the stable channel, so the feed alone decides who gets it.

nightly  publishes one platform's dev build: its package and nightly entry
         on `updates`, its archive on the `nightly` prerelease.
prepare  turns a dev build into a draft release.
sync     points the stable and beta entries at the newest published release
         and prerelease that have a package, so the feed follows GitHub.
"""

import argparse
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import zipfile
from dataclasses import dataclass
from datetime import datetime

REPO = os.environ.get("GITHUB_REPOSITORY", "")
UPDATES = "updates"
NIGHTLY = "nightly"
# Platform::AutoUpdateVersion() is 6 on every Windows and macOS we ship.
FEED = "current6"
TAG = re.compile(r"^v(\d+\.\d+\.\d+)(?:-r([1-9]\d*))?$")
UPDATES_NOTES = (
    "AyuGram downloads these files itself when it updates. To install "
    "AyuGram, download a release or the Nightly build.")


@dataclass(frozen=True)
class Platform:
    package: str
    title: str
    archive: str
    workflow: str
    build_artifact: str
    update_artifact: str


PLATFORMS = {
    "win64": Platform(
        "td-update-win-x64", "Windows x64", "windows_x64",
        "win.yml", "AyuGram x64 Ninja Multi-Config", "update-win64"),
    "armac": Platform(
        "td-update-mac-arm", "macOS, Apple silicon", "macOS_arm64",
        "mac.yml", "AyuGram", "update-armac"),
}


def gh(*args):
    return subprocess.run(
        ["gh", *args], check=True, text=True, capture_output=True).stdout


def api(path):
    return json.loads(gh("api", path))


def api_pages(path, key=None):
    out = gh("api", "--paginate", "--slurp", path)
    pages = json.loads(out)
    return [item for page in pages for item in (page[key] if key else page)]


def fail(message):
    print(f"::error::{message}", file=sys.stderr)
    sys.exit(1)


def warn(message):
    print(f"::warning::{message}", file=sys.stderr)


def summary(lines):
    path = os.environ.get("GITHUB_STEP_SUMMARY")
    if path:
        with open(path, "a", encoding="utf-8") as f:
            f.write("\n".join(lines) + "\n")
    print("\n".join(lines))


def package_name(platform, base, counter):
    return f"{PLATFORMS[platform].package}-{base}-{counter}"


def archive_name(platform, label):
    return f"AyuGram_{label}_{PLATFORMS[platform].archive}.zip"


def download_url(tag, name):
    return f"https://github.com/{REPO}/releases/download/{tag}/{name}"


def release(tag):
    try:
        return api(f"repos/{REPO}/releases/tags/{tag}")
    except subprocess.CalledProcessError:
        return None


def ensure_release(tag, sha, title, notes):
    found = release(tag)
    if found:
        return found, False
    gh("release", "create", tag, "--repo", REPO, "--prerelease",
       "--target", sha, "--title", title, "--notes", notes)
    return release(tag), True


def assets(tag):
    found = release(tag)
    return {a["name"]: a for a in found["assets"]} if found else {}


def uploaded(found, name):
    return found.get(name, {}).get("state") == "uploaded"


def upload(tag, path, name, label=""):
    # gh names an asset after its file and takes a label after #.
    with tempfile.TemporaryDirectory() as folder:
        target = os.path.join(folder, name)
        shutil.copyfile(path, target)
        gh("release", "upload", tag, target + (f"#{label}" if label else ""),
           "--repo", REPO, "--clobber")


def replace(tag, path, name):
    # gh --clobber deletes the old asset before uploading, so a failed
    # upload would leave nothing. The new file goes up beside it and is
    # renamed over it instead.
    staged = name + ".next"
    upload(tag, path, staged)
    found = assets(tag)
    if name in found:
        gh("api", "--method", "DELETE",
           f"repos/{REPO}/releases/assets/{found[name]['id']}")
    gh("api", "--method", "PATCH",
       f"repos/{REPO}/releases/assets/{found[staged]['id']}",
       "-f", f"name={name}")


def ensure_uploaded(tag, found, path, sha):
    # A package name stands for one build, and the feed may already point
    # at the copy that is there. Its label names the commit it came from.
    name = os.path.basename(path)
    if not uploaded(found, name):
        upload(tag, path, name, sha)
    elif found[name].get("label") != sha:
        fail(f"{name} was uploaded from {found[name].get('label')}, and "
             "clients cannot tell the two builds apart. Push a new commit.")


def read_feed(found, created):
    """Returns None when the feed of a release that has packages is gone."""
    staged = FEED + ".next"
    if not uploaded(found, FEED) and uploaded(found, staged):
        # A replace stopped after deleting the feed. Clients need the name.
        warn(f"Renaming the leftover {staged} to {FEED}.")
        gh("api", "--method", "PATCH",
           f"repos/{REPO}/releases/assets/{found[staged]['id']}",
           "-f", f"name={FEED}")
        found[FEED] = found.pop(staged)
    if uploaded(found, FEED):
        with tempfile.TemporaryDirectory() as folder:
            gh("release", "download", UPDATES, "--repo", REPO,
               "--pattern", FEED, "--dir", folder)
            with open(os.path.join(folder, FEED), encoding="utf-8") as f:
                return json.load(f)
    if created or not any(n.startswith("td-update-") for n in found):
        return {}
    return None


def write_feed(feed):
    with tempfile.TemporaryDirectory() as folder:
        path = os.path.join(folder, FEED)
        with open(path, "w", encoding="utf-8") as f:
            json.dump(feed, f, separators=(",", ":"), sort_keys=True)
        replace(UPDATES, path, FEED)


def linked(feed):
    return {
        entry["link"].lstrip("/")
        for channels in feed.values()
        for entry in channels.values()
    }


def prune(feed, previous, prefix="td-update-"):
    # Packages the previous feed named stay one round for clients that are
    # still downloading them. A nightly publish prunes only its own
    # platform, so the other platform's round is not cut short.
    keep = linked(feed) | previous
    for asset in assets(UPDATES):
        if asset.startswith(prefix) and asset not in keep:
            gh("release", "delete-asset", UPDATES, asset,
               "--repo", REPO, "--yes")


def version(entry):
    return (int(entry["released"]), int(entry.get("counter", 0)))


def entry(base, counter, name, sha):
    return {
        "released": base,
        "counter": counter,
        "link": "/" + name,
        "commit": sha,
    }


def commit_info(ref):
    data = api(f"repos/{REPO}/commits/{ref}")
    date = data["commit"]["committer"]["date"].replace("Z", "+00:00")
    return data["sha"], int(datetime.fromisoformat(date).timestamp())


def read_version(sha):
    text = gh("api", "-H", "Accept: application/vnd.github.raw",
              f"repos/{REPO}/contents/Telegram/build/version?ref={sha}")
    fields = dict(
        line.split(None, 1) for line in text.splitlines() if line.strip())
    return {key: value.strip() for key, value in fields.items()}


def build_run(platform, sha):
    workflow = PLATFORMS[platform].workflow
    runs = api(
        f"repos/{REPO}/actions/workflows/{workflow}/runs"
        f"?head_sha={sha}&event=push&status=success&per_page=20"
    )["workflow_runs"]
    runs = [run for run in runs if run["head_branch"] == "dev"]
    return max(runs, key=lambda run: run["created_at"]) if runs else None


def download_artifact(run, name, path):
    artifacts = api(
        f"repos/{REPO}/actions/runs/{run['id']}/artifacts?per_page=100"
    )["artifacts"]
    found = [a for a in artifacts if a["name"] == name and not a["expired"]]
    if len(found) != 1:
        return False
    with open(path, "wb") as f:
        subprocess.run(
            ["gh", "api",
             f"repos/{REPO}/actions/artifacts/{found[0]['id']}/zip"],
            check=True, stdout=f)
    digest = found[0].get("digest")
    if digest:
        with open(path, "rb") as f:
            actual = "sha256:" + hashlib.file_digest(f, "sha256").hexdigest()
        if actual != digest:
            fail(f"Digest mismatch for {name} of run {run['id']}.")
    return True


def extract_package(run, platform, name, folder):
    archive = os.path.join(folder, f"{platform}-update.zip")
    if not download_artifact(run, PLATFORMS[platform].update_artifact, archive):
        return None
    with zipfile.ZipFile(archive) as z:
        if name not in z.namelist():
            return None
        z.extract(name, folder)
    return os.path.join(folder, name)


def releases():
    return api_pages(f"repos/{REPO}/releases?per_page=100")


def release_commit(release):
    target = release["target_commitish"]
    if re.fullmatch(r"[0-9a-f]{40}", target) or release["draft"]:
        return target
    return commit_info(release["tag_name"])[0]


def nightly_notes(feed):
    lines = [
        "Development builds from the dev branch. Download the archive for "
        "your system and extract all of it. To keep getting these builds, "
        "choose Nightly as the update channel in AyuGram settings.",
        "",
        "| System | Download | Commit |",
        "| --- | --- | --- |",
    ]
    for platform, info in PLATFORMS.items():
        current = feed.get(platform, {}).get("nightly")
        if current:
            name = archive_name(platform, NIGHTLY)
            lines.append(
                f"| {info.title} | [{name}]({download_url(NIGHTLY, name)}) "
                f"| {current['commit']} |")
    return "\n".join(lines)


def nightly(args):
    name = package_name(args.platform, args.base, args.counter)
    if os.path.basename(args.package) != name:
        fail(f"Expected package {name}, got {args.package}.")
    archive = archive_name(args.platform, NIGHTLY)
    if os.path.basename(args.archive) != archive:
        fail(f"Expected archive {archive}, got {args.archive}.")
    updates, created = ensure_release(
        UPDATES, args.sha, "Update files", UPDATES_NOTES)
    ensure_release(NIGHTLY, args.sha, "Nightly", "")

    found = {a["name"]: a for a in updates["assets"]}
    feed = read_feed(found, created)
    if feed is None:
        fail(f"{FEED} is missing from the {UPDATES} release. Run the Sync "
             "update feed workflow to rebuild it, then run this job again.")
    build = entry(args.base, args.counter, name, args.sha)
    current = feed.get(args.platform, {}).get("nightly")
    if current and version(current) > version(build):
        fail(f"Build {args.base}-{args.counter} is older than the published "
             f"{current['released']}-{current.get('counter', 0)}. Was "
             "history rewritten with old commit dates?")
    elif (current
          and version(current) == version(build)
          and current["commit"] != args.sha):
        fail(f"Build {args.base}-{args.counter} is already published from "
             f"{current['commit']}, and clients cannot tell the two apart. "
             "Push a new commit.")

    # The feed moves last, so a failed step can be run again.
    previous = linked(feed)
    ensure_uploaded(UPDATES, found, args.package, args.sha)
    replace(NIGHTLY, args.archive, os.path.basename(args.archive))
    if current != build:
        feed.setdefault(args.platform, {})["nightly"] = build
        write_feed(feed)
        prune(feed, previous, PLATFORMS[args.platform].package + "-")

    archives = {archive_name(platform, NIGHTLY) for platform in PLATFORMS}
    for asset in set(assets(NIGHTLY)) - archives:
        gh("release", "delete-asset", NIGHTLY, asset, "--repo", REPO, "--yes")
    gh("api", "--method", "PATCH", f"repos/{REPO}/git/refs/tags/{NIGHTLY}",
       "-f", f"sha={args.sha}", "-F", "force=true")
    gh("release", "edit", NIGHTLY, "--repo", REPO,
       "--notes", nightly_notes(feed))


def choose_tag(existing, label, sha):
    same = [r for r in existing if (m := TAG.match(r["tag_name"]))
            and m.group(1) == label]
    for release in same:
        if not release["draft"] and release_commit(release) == sha:
            fail(f"This build is already released as {release['tag_name']}.")
    drafts = [r for r in same if r["draft"]]
    if drafts:
        return drafts[0]["tag_name"]
    if not same:
        return f"v{label}"
    rebuild = max(int(TAG.match(r["tag_name"]).group(2) or 0) for r in same)
    return f"v{label}-r{rebuild + 1}"


def prepare(args):
    if args.commit:
        ref = args.commit
    else:
        feed = read_feed(assets(UPDATES), False)
        if not feed:
            fail("There is no nightly build to release yet. Pass a commit.")
        commits = {
            feed.get(platform, {}).get("nightly", {}).get("commit")
            for platform in PLATFORMS
        }
        if len(commits) != 1 or None in commits:
            fail("The nightly builds of each system are from different "
                 "commits. Wait for both to publish, or pass a commit.")
        ref = commits.pop()
    sha, counter = commit_info(ref)
    fields = read_version(sha)
    base = int(fields["AppVersion"])
    label = fields["AppVersionStr"]
    beta = fields.get("BetaChannel", "0") == "1"

    with tempfile.TemporaryDirectory() as folder:
        files = []
        runs = {}
        for platform, info in PLATFORMS.items():
            run = build_run(platform, sha)
            if not run:
                fail(f"No successful {info.workflow} push build of {sha}.")
            runs[platform] = run
            if not extract_package(
                    run, platform, package_name(platform, base, counter),
                    folder):
                fail(f"Run {run['id']} has no update package for "
                     f"{platform}. Its artifacts may have expired.")
            files.append((platform, run))

        tag = choose_tag(releases(), label, sha)
        archives = []
        for platform, run in files:
            path = os.path.join(folder, archive_name(platform, tag))
            if not download_artifact(
                    run, PLATFORMS[platform].build_artifact, path):
                fail(f"Run {run['id']} has no "
                     f"'{PLATFORMS[platform].build_artifact}' artifact.")
            archives.append(path)

        draft = any(r["tag_name"] == tag for r in releases())
        if draft:
            gh("release", "edit", tag, "--repo", REPO, "--target", sha,
               f"--prerelease={'true' if beta else 'false'}")
            gh("release", "upload", tag, *archives, "--repo", REPO,
               "--clobber")
        else:
            gh("release", "create", tag, "--repo", REPO, "--draft",
               "--target", sha, "--title", tag, "--generate-notes",
               *(["--prerelease"] if beta else []), *archives)

    url = f"https://github.com/{REPO}/releases"
    summary([
        f"## Draft {tag}",
        "",
        f"- Channel: {'Beta (prerelease)' if beta else 'Stable'}",
        f"- Commit: `{sha}`",
        f"- Build number: {counter}",
        *(f"- {PLATFORMS[p].title} build: "
          f"[{run['id']}]({run['html_url']})" for p, run in runs.items()),
        "",
        f"Review the notes of the draft on [Releases]({url}) and publish it. "
        "Publishing points the update feed at this build.",
    ])


def sync(args):
    updates, created = ensure_release(
        UPDATES, args.sha, "Update files", UPDATES_NOTES)
    found = {a["name"]: a for a in updates["assets"]}
    feed = read_feed(found, created)
    rebuilt = feed is None
    if rebuilt:
        warn(f"{FEED} was missing, so the stable and beta entries are "
             "rebuilt from releases. Nightly entries return with the next "
             "dev build.")
        feed = {}
    before = json.dumps(feed, sort_keys=True)
    previous = linked(feed)
    published = sorted(
        (r for r in releases() if not r["draft"] and TAG.match(r["tag_name"])),
        key=lambda r: r["published_at"],
        reverse=True)
    builds = {}

    def build(release):
        tag = release["tag_name"]
        if tag not in builds:
            sha, counter = commit_info(release_commit(release))
            base = int(read_version(sha)["AppVersion"])
            builds[tag] = (sha, base, counter)
        return builds[tag]

    lines = ["## Update feed", "", "| System | Channel | Release |",
             "| --- | --- | --- |"]
    with tempfile.TemporaryDirectory() as folder:
        for platform in PLATFORMS:
            for channel, prerelease in (("stable", False), ("beta", True)):
                chosen = None
                candidates = [
                    r for r in published if r["prerelease"] == prerelease]
                for index, release in enumerate(candidates):
                    sha, base, counter = build(release)
                    name = package_name(platform, base, counter)
                    if (uploaded(found, name)
                            and found[name].get("label") != sha):
                        warn(f"{name} was uploaded from another commit, so "
                             f"the {channel} entry skips "
                             f"{release['tag_name']}.")
                        continue
                    if not uploaded(found, name):
                        run = build_run(platform, sha)
                        path = run and extract_package(
                            run, platform, name, folder)
                        if not path:
                            if index == 0:
                                warn(f"{release['tag_name']} has no "
                                     f"{platform} update package, so the "
                                     f"{channel} entry skips it.")
                            continue
                        upload(UPDATES, path, name, sha)
                        found[name] = {"state": "uploaded", "label": sha}
                    chosen = (release["tag_name"],
                              entry(base, counter, name, sha))
                    break
                channels = feed.setdefault(platform, {})
                if chosen:
                    channels[channel] = chosen[1]
                else:
                    channels.pop(channel, None)
                lines.append(
                    f"| {PLATFORMS[platform].title} | {channel} "
                    f"| {chosen[0] if chosen else 'none'} |")
    if rebuilt or json.dumps(feed, sort_keys=True) != before:
        write_feed(feed)
        # A rebuilt feed does not know what the lost one named.
        if not rebuilt:
            prune(feed, previous)
    summary(lines)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="command", required=True)

    add = commands.add_parser("nightly", help="publish a dev build")
    add.add_argument("--platform", choices=PLATFORMS, required=True)
    add.add_argument("--base", type=int, required=True)
    add.add_argument("--counter", type=int, required=True)
    add.add_argument("--sha", required=True)
    add.add_argument("--package", required=True)
    add.add_argument("--archive", required=True)
    add.set_defaults(run=nightly)

    draft = commands.add_parser("prepare", help="draft a release")
    draft.add_argument("--commit", default="")
    draft.set_defaults(run=prepare)

    follow = commands.add_parser("sync", help="follow published releases")
    follow.add_argument("--sha", required=True)
    follow.set_defaults(run=sync)

    args = parser.parse_args()
    args.run(args)


if __name__ == "__main__":
    main()
