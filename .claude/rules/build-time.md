---
paths:
  - ".github/scripts/{ccache.sh,ci_parts.py,cached_cargo.*,linux_build.sh}"
  - ".github/workflows/{win,mac,linux}.yml"
  - "Telegram/CMakeLists.txt"
  - "Telegram/cmake/**"
  - "Telegram/SourceFiles/ayu/ayu_build_number.cpp"
  - "Telegram/SourceFiles/core/update_channel.h"
---

# Build time

All builds compile through ccache. `.github/scripts/ccache.sh` keeps its cache in a build artifact, because together with the libraries it would outgrow the repository's 10 GB of Actions cache.

- When a push recompiles few files, Windows takes about 7 minutes, Linux 10 to 14 and macOS about 5. `.github/scripts/ci_parts.py` estimates their number from the `#include` lines. From 150 files on, more machines compile a part each, and the main job takes in their objects. A lost part or a wrong estimate costs time and never changes the result.
- The estimate also knows what no `#include` line shows: the precompiled headers of the targets, the workflow, a submodule and the Qt version. It leaves out `prepare.py`, because rebuilt libraries keep most of their headers, and `Telegram/CMakeLists.txt`, because most changes there only add a file.
- Every machine works out the files to recompile again and shares them out by cost, 10 plus the number of `#include` lines. In CI that follows the measured times a little better than the size of the file. Runners of one kind still differ up to three times in speed, so the parts never end together.
- The number of machines stays the same for 150 files as for all. The machines get ready while the main job does the same, so fewer of them would only make the parts longer.
- CMake lets every object wait for the libraries and programs of its target. `ci_parts.py` drops them from what objects wait for, in the parts and, on Windows, in the whole build (`ci_parts.py prepare`). Otherwise each part compiles all libraries of the app again. What a target needs itself has to stay, or Ninja calls the build done without the app.
- When `prepare.py` or `qt_version.py` changes, one Windows and one macOS machine build the libraries first, and all other jobs wait for them. On Windows, the Plan job works out the cache key for every job and asks the list of caches for it, because the cache action on Linux can't find a Windows cache.
- A changed key in `lang.strings` recompiles only the files that use it, because the cache also keeps `lang_auto.indices` and `lang_auto.tags`, the numbers of the keys. Without them a new key renumbers the ones after it.
- MSVC never writes the same precompiled header twice. On Windows, `ci_parts.py compile` therefore runs the compiler for each of them and writes a checksum next to it, which ccache reads instead. An object compiled before its checksum exists makes ccache remember the `.pch` itself, and every later hit then hashes hundreds of megabytes. Only a cache with a new name gets rid of such entries.
- On Windows, `/Zc:inline` leaves unreferenced inline functions out of the objects. The linker drops them anyway, but with them it needs 26 GB on a 16 GB machine and takes six minutes instead of one.
- Linking the app takes 50 to 85 seconds on Windows, and more than half of it goes into merging identical functions. `lld-link` does the same in 40% of the time, with an app of the same size. Whether to switch is the owner's decision, because it changes the released app.
- In `win.yml`, whatever doesn't need the step before it runs in the background: the caches, the submodules and the uploads. Compressing the update can't be split, so everything after the build overlaps with it.
- Ninja starts a target's own files before the libraries it links to are built, so a custom command has to list every file it needs in `DEPENDS`.
- Nothing that changes with every commit may reach the compiler flags of a whole target or a widely included header. Give it to one `.cpp` file, as with `ayu/ayu_build_number.cpp`.
- The step that packs the cache prints the hit rate.
