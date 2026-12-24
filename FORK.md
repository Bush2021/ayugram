# Fork Management

This is `Bush2021/ayugram`, a fork of `AyuGram/AyuGramDesktop`, which forks `telegramdesktop/tdesktop`. Read alongside `AGENTS.md`. This codebase is yours: what it's for and how it's built are your call, and you'll keep building on it.

## Remotes

| Name     | URL                                          | Role                                |
| -------- | -------------------------------------------- | ----------------------------------- |
| `origin` | github.com/Bush2021/ayugram                  | This repo (push target)             |
| `ayu`    | github.com/AyuGram/AyuGramDesktop            | AyuGramDesktop upstream             |
| `tg`     | github.com/telegramdesktop/tdesktop          | Telegram Desktop upstream           |
| `pr`     | github.com/Bush2021/AyuGramDesktop           | Personal AyuGramDesktop fork (PRs)  |

## Sync workflows

- **`/sync-tg`** — merge `tg/dev` into `dev`. Conflict rule: **keep both features** — preserve ayu, update ayu code to match upstream API changes; don't revert upstream.
- **`/sync-ayu`** — reconstruct durable fork intent on the latest `ayu/dev`. It drops upstream-equivalent and temporary history, preserves merge-only behavior, reconciles fork submodules, and requires exact `--force-with-lease` pushes after verification.

## Forked submodules

These five point at our (or AyuGram's) fork — not desktop-app directly:

| Path                | Direct fork                       | Ultimate upstream                    |
| ------------------- | --------------------------------- | ------------------------------------ |
| `Telegram/lib_ui`   | github.com/Bush2021/lib_ui        | github.com/desktop-app/lib_ui        |
| `Telegram/lib_tl`   | github.com/Bush2021/lib_tl        | github.com/desktop-app/lib_tl        |
| `Telegram/codegen`  | github.com/Bush2021/codegen       | github.com/desktop-app/codegen       |
| `cmake`             | github.com/Bush2021/cmake_helpers | github.com/desktop-app/cmake_helpers |
| `Telegram/lib_icu`  | github.com/AyuGram/lib_icu        | github.com/desktop-app/lib_icu       |

SHA-conflict policy: per submodule, either keep the fork SHA (if the fork is already ahead of its desktop-app upstream) or advance the fork first by rebasing onto upstream and pushing the result. Procedure lives in `/sync-tg`.

All other ~23 submodules point straight at desktop-app or third-party — let them flow with upstream bumps.

**Never** run `git submodule update --remote` in the main repo. It overwrites hand-picked SHAs with whatever the tracking branch tip happens to be.

## Ayu code surface

Every merge must preserve these paths:

- `Telegram/SourceFiles/ayu/`
- `Telegram/lib_ui/ayu/` (inside the forked lib_ui)
- `Telegram/Resources/art/ayu/`, `icons/ayu/`, `qrc/ayu/`
- `Telegram/SourceFiles/**/*.style` — entries with the `ayu_` prefix (mixed into upstream style files)
- `Telegram/CMakeLists.txt` — lines mentioning `ayu/`

## Fork feature rules

- **Document every feature.** A change that adds or changes a user-visible feature of this fork also updates the "What this fork adds" section of `README.md` in the same change. `README-RU.md` is upstream AyuGram's text; leave it alone.
- **Copyright.** A new source file this fork adds starts with the AyuGram header, credited to Bush2021 with the year the file was created. Keep the existing tdesktop and Radolyn headers on files that came from upstream. A file written for a PR to AyuGram (sent through the `pr` remote) uses `Copyright @Radolyn` instead, like the OpenAI translator files.
  ```cpp
  // This is the source code of AyuGram for Desktop.
  //
  // We do not and cannot prevent the use of our code,
  // but be respectful and credit the original author.
  //
  // Copyright @Bush2021, 2026
  ```

## Auto-update

CI builds pass `AYU_BUILD_NUMBER`, the commit time of the build. Builds without a build number have no updater. Clients read the feed and every package only from the `updates` prerelease, which `.github/scripts/releases.py` keeps:

- Every successful push build on `dev` puts its package and the feed's `nightly` entry on `updates`, and its archive on `nightly`. A failed publish can be run again. A build older than the feed's, or one with the same build number from another commit, is refused.
- **Prepare release** drafts a release from a dev build (default: the current nightly). It names the tag (`vX.Y.Z`, or the next `-rN`), marks it a prerelease when `BetaChannel` is 1, and takes archives and packages from that commit's push runs, so the build must be under 90 days old.
- Publishing, unpublishing or deleting a release runs **Sync update feed**, which points `stable` at the newest published release and `beta` at the newest published prerelease that have a package. Publish by hand or with your own `gh`: GitHub doesn't start workflows for events made with the workflow token.
- If `current6` is lost, nightly publishes stop. Run **Sync update feed** by hand: it rebuilds the stable and beta entries, and each system's next nightly build adds its entry back.
- Never delete the `updates` prerelease or its packages by hand. Once the build artifacts expire, a release's package exists only there.
- Every package is signed for the stable channel; the feed decides who receives it. A release ships the bytes of the nightly build it came from.
- Keys: `Telegram/Resources/ayu/update/` holds this fork's root public key and signed manifest; `Telegram/Resources/update/` stays upstream's. The signing key is the `AYU_UPDATE_SIGNING_KEY` repository secret. The owner keeps the root private key offline; it is needed only to sign a new manifest.
- Keep these edits when merging upstream: `AyuBuildNumber()` in `core/update_channel.h`, whose value only `ayu/ayu_build_number.cpp` is compiled with; the feed `counter`, the 64-bit version file, `AyuGram.app`, the channel list and the no-entry result in `ParseCommonMap`, the `-counter` package name in `FindUpdateFile` and `discardPending` in `core/update_checker.cpp`; stable `-counter` in `_other/packer.cpp`; the `AYU_BUILD_NUMBER` condition and the `PACKER_DISABLE_PRIVATE` definition on the `Packer` target in `Telegram/CMakeLists.txt`; the fixed update address in `storage/localstorage.cpp`, which ignores the `autoupdate_url_prefix` that Telegram servers send in `mtproto/mtp_instance.cpp`; `generate_update_keys` pointing at `ayu/update`; the update channel row, the Advanced link and `discardPending` when automatic updates are turned off in `settings/sections/settings_advanced.cpp`; `discarded()` refreshing the update button in `dialogs/dialogs_widget.cpp` and `intro/intro_widget.cpp`; `InitUpdateChannel` in `ayu/ayu_infra.cpp`.
- Commit times on `dev` must keep increasing. A history rewrite that keeps old committer dates makes the nightly publish refuse the build.

## Build time

The Windows and macOS builds compile through ccache. `.github/scripts/ccache.sh` keeps its cache in a build artifact, because together with the libraries it would outgrow the repository's 10 GB of Actions cache.

- A build takes 20 to 30 minutes when a push recompiles few files. `.github/scripts/ci_parts.py` estimates their number from the `#include` lines. From 150 files on, more machines compile a part each, and the main job takes in their objects. A lost part or a wrong estimate costs time and never changes the result.
- A changed key in `lang.strings` recompiles only the files that use it, because the cache also keeps `lang_auto.indices` and `lang_auto.tags`, the numbers of the keys. Without them a new key renumbers the ones after it. Xcode can't give each file its own keys, so on macOS `ccache_clang.sh` does.
- On Windows, `ci_parts.py pch` writes a checksum next to every precompiled header, because MSVC never writes the same one twice.
- Ninja starts a target's own files before the libraries it links to are built, so a custom command has to list every file it needs in `DEPENDS`.
- Nothing that changes with every commit may reach the compiler flags of a whole target or a widely included header. Give it to one `.cpp` file, as with `ayu/ayu_build_number.cpp`.
- The step that packs the cache prints the hit rate.

## Fork-owned (not merged from upstream)

- `.github/ISSUE_TEMPLATE/`: this fork's own issue forms and support policy. On conflict keep ours whole. Do not fold upstream template changes in.
- `.github/CONTRIBUTING.md`: this fork's contribution policy. Pull requests are not accepted. On conflict keep ours whole.
## Hands-off (owned by tg/ayu upstream)

Editing these in this repo causes recurring merge conflicts. Put fork-specific rules in `FORK.md` or a skill, not these files:

- `AGENTS.md`, `REVIEW.md`, `.editorconfig`
- `Telegram/CMakeLists.txt` outside ayu blocks
- All non-forked submodule directories