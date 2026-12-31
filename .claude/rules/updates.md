---
paths:
  - ".github/scripts/releases.py"
  - ".github/workflows/{win,mac,mac_packaged,prepare-release,update-feed}.yml"
  - "Telegram/Resources/ayu/update/**"
  - "Telegram/SourceFiles/core/update_{channel,checker}.*"
  - "Telegram/SourceFiles/_other/packer.cpp"
  - "Telegram/SourceFiles/ayu/ayu_infra.*"
  - "Telegram/SourceFiles/settings/sections/settings_advanced.cpp"
  - "Telegram/SourceFiles/storage/localstorage.cpp"
---

# Auto-update

CI builds pass `AYU_BUILD_NUMBER`, the commit time of the build. Builds without a build number have no updater. Clients read the feed and every package only from the `updates` prerelease, which `.github/scripts/releases.py` keeps:

- Every successful push build on `dev` puts its package and the feed's `nightly` entry on `updates`, and its archive on `nightly`. A failed publish can be run again. A build older than the feed's, or one with the same build number from another commit, is refused.
- **Prepare release** drafts a release from a dev build (default: the current nightly). It names the tag (`vX.Y.Z`, or the next `-rN`), marks it a prerelease when `BetaChannel` is 1, and takes archives and packages from that commit's push runs, so the build must be under 90 days old.
- Publishing, unpublishing or deleting a release runs **Sync update feed**, which points `stable` at the newest published release and `beta` at the newest published prerelease that have a package. Publish by hand or with your own `gh`: GitHub doesn't start workflows for events made with the workflow token.
- If `current6` is lost, nightly publishes stop. Run **Sync update feed** by hand: it rebuilds the stable and beta entries, and each system's next nightly build adds its entry back.
- Never delete the `updates` prerelease or its packages by hand. Once the build artifacts expire, a release's package exists only there.
- Every package is signed for the stable channel; the feed decides who receives it. A release ships the bytes of the nightly build it came from.
- Keys: `Telegram/Resources/ayu/update/` holds this fork's root public key and signed manifest; `Telegram/Resources/update/` stays upstream's. The signing key is the `AYU_UPDATE_SIGNING_KEY` repository secret. The owner keeps the root private key offline; it is needed only to sign a new manifest.
- Keep these edits when merging upstream: `AyuBuildNumber()` in `core/update_channel.h`, whose value only `ayu/ayu_build_number.cpp` is compiled with; the feed `counter`, the 64-bit version file, `AyuGram.app`, the channel list and the no-entry result in `ParseCommonMap`, the `-counter` package name in `FindUpdateFile` and `discardPending` in `core/update_checker.cpp`; stable `-counter` in `_other/packer.cpp`; the `AYU_BUILD_NUMBER` condition and the `PACKER_DISABLE_PRIVATE` definition on the `Packer` target in `Telegram/CMakeLists.txt`; the fixed update address in `storage/localstorage.cpp`, which ignores the `autoupdate_url_prefix` that Telegram servers send in `mtproto/mtp_instance.cpp`; `generate_update_keys` pointing at `ayu/update`; the update channel row, the Advanced link and `discardPending` when automatic updates are turned off in `settings/sections/settings_advanced.cpp`; `discarded()` refreshing the update button in `intro/intro_widget.cpp`; `InitUpdateChannel` in `ayu/ayu_infra.cpp`.
- With an MTProto proxy, the app doesn't check for updates, because the check would connect to GitHub around the proxy. AyuGram limits `HttpGoesAroundProxy()` in `core/update_checker.cpp` to canary builds, which turns that off here. Keep Telegram Desktop's version of the function in a sync.
- Commit times on `dev` must keep increasing. A history rewrite that keeps old committer dates makes the nightly publish refuse the build.
