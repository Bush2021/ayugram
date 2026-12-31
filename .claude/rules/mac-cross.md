---
paths:
  - ".github/cross/**"
  - ".github/scripts/mac_icons.sh"
  - ".github/workflows/mac.yml"
---

# The macOS build on Linux

`mac.yml` builds, signs and packs the macOS app on `ubuntu-24.04-arm`, because GitHub has few macOS machines. An x64 machine takes several times as long. Three small jobs still need macOS, and each is skipped when a cache holds its result:

- **Libraries** builds them with Xcode when `prepare.py` or the Qt version changes. `mac_packaged.yml` still builds the app itself with Xcode.
- **Icons** runs `mac_icons.sh` when they change, because only Xcode compiles them.
- **Start on macOS** checks the signature and starts the app when `.github/cross/`, `mac.yml`, `prepare.py` or the Qt version changed. Until it passes, no nightly is published.

What to know before a change:

- `apple.py` downloads the SDK from Apple in every run. Never put it, or Apple's runtime libraries, into a cache or an artifact: the repository is public.
- Apple removes old SDKs from its catalog. When the download fails, pin a newer one in `apple.py`.
- Clang comes from swift.org and stays on the major version of the Clang in Xcode. Its own LLD refuses to link for macOS, so LLD comes from LLVM.
- With `--icf=safe_thunks` the app ends right after it starts. `--icf=safe` together with `-dead_strip` works. A wrong linker option still links and passes the signature check, so only a start shows it. One that comes from the `cmake` submodule or `Telegram/CMakeLists.txt` doesn't run **Start on macOS** by itself: put a change in `.github/cross/` into the same push.
- `rcodesign` signs nested programs again when it signs the app. The widget helper's identifier, entitlements and flags therefore belong in the one call in `finish.sh`, each with the helper's path before the value.
- `libraries.sh` cuts the macOS libraries down from 8 GB to under 1 GB. When the build reads something new from them, add its folder there.
- In a part, `ci_parts.py` drops the libraries and programs that CMake lets every object wait for. Otherwise each machine compiles all shared libraries again.
- Running all jobs of a finished run again starts without its compiler cache, because GitHub hides the artifacts of the earlier attempt.
