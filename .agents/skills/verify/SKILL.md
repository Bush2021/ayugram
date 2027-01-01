---
name: verify
description: Build the Linux Debug app, run the tests, start the app without a screen and look at pictures of it, in a cloud session or in CI. Use after changing code here and before saying that a change works, and when asked to run, start or screenshot the app.
---

# Verify a change

Compiling is not proof. Run the changed part, look at the picture, and say what you could not reach.

## Where

- **In this session** by default. With CI's compiler cache the first build takes about 5 minutes instead of 85, plus about 3 to fetch the cache, the image and the submodules at the same time. A small change after it takes under a minute.
- **In CI** when Docker, the machine or the network can't do it, or when the change recompiles many files, such as a widely included header. A run takes 10 to 14 minutes when few files recompile, and up to 85 when all do. It goes on while the session sleeps.
- **A Telegram merge** needs no run of its own. `sync-tg` pushes it to `dev`, and the builds that push starts check it.

## In this session

It needs Docker, 4 cores, 15 GB of memory and 30 GB of free disk. Steps 1 to 3 and the tools of step 5 don't depend on each other, so run them at the same time.

1. Start Docker if it isn't running: `nohup dockerd > /tmp/dockerd.log 2>&1 &`. The image's layers come from `pkg-containers.githubusercontent.com`, which the network settings must allow.
2. Get the submodules: `git submodule update --init --recursive --depth=1 --jobs 4`.
3. Before the first build only, fetch CI's compiler cache, about 2 GB:

   ```
   RUNNER_OS=Linux RUNNER_TEMP=/tmp GITHUB_REPOSITORY=Bush2021/ayugram CCACHE_DIR="$HOME/.cache/ayugram-ccache" \
     .github/scripts/ccache.sh restore ccache-linux
   ```

   It comes from `productionresultssa<number>.blob.core.windows.net`. If the network refuses a number that isn't allowed yet, ask for that host.
4. Build: `KEEP_GOING=1 .github/scripts/linux_build.sh > /tmp/build.log 2>&1` in the background. Wait for it within the turn, because an idle session stops it. Don't edit the script while it runs.
5. Install the tools once: `apt-get install -y xvfb xdotool imagemagick`.
6. Check: `.github/scripts/linux_check.sh /tmp/check`. It runs 15 tests, starts the app, opens Settings and quits it. Then open `app-start.png`, `app-settings.png` and `test_text.png` there.

A new test goes into the list in `linux_check.sh`, and into `linux_build.sh` if the default target leaves it out. A listed test that wasn't built fails.

## In CI

1. Commit, and push the commit to a temporary branch: `git push origin HEAD:refs/heads/verify/<topic>`. Only the `Linux` workflow runs there, and it publishes nothing.
2. Start it: `gh api -X POST repos/Bush2021/ayugram/actions/workflows/linux.yml/dispatches -f ref=verify/<topic>`. Its run is the newest one in `gh api "repos/Bush2021/ayugram/actions/workflows/linux.yml/runs?branch=verify/<topic>"`.
3. In a cloud session, schedule a check for when it should be done and end the turn.
4. If it failed, read the log: `gh api repos/Bush2021/ayugram/actions/jobs/<job>/logs`. Fix, push to the same branch and start it again. The next run reuses what the failed one compiled.
5. Get the pictures and test logs, and open the pictures:

   ```
   id="$(gh api repos/Bush2021/ayugram/actions/runs/<run>/artifacts --jq '.artifacts[] | select(.name == "linux-check") | .id')"
   mkdir -p /tmp/check
   gh api "repos/Bush2021/ayugram/actions/artifacts/$id/zip" > /tmp/check.zip && unzip -qo /tmp/check.zip -d /tmp/check
   ```
6. Push `dev` only when the tests passed and the pictures are right, then delete the branch: `git push origin --delete verify/<topic>`. A cloud session is refused that, so give the user the link to the branch list, `https://github.com/Bush2021/ayugram/branches`. If `dev` moved in between, rebase your commit. Run it again only when both sides touched the same code.

The run opens the first screen and Settings, no more. To see another part, add a test that draws it, as described below, or build here.

## Drive the app

```
Xvfb :94 -screen 0 1280x900x24 &
export DISPLAY=:94
out/Debug/AyuGram -noupdate -workdir "$(mktemp -d)" > /tmp/app.log 2>&1 &
sleep 8
xdotool mousemove 981 177 click 1   # Settings
import -window root /tmp/shot.png
```

Always pass a new `-workdir`. Never sign in to an account, and don't scan or share the login code.

For a widget that only a signed-in window shows, write a small test like `Telegram/SourceFiles/tests/test_bot_menu_hold.cpp`, which builds the widget alone and sends it real mouse events.

## Show chats without signing in

A `-testagent` run can make up a session on this machine and feed it messages, so chats, topics and saved deleted messages can be shown and checked without an account.

1. Write the case in `Telegram/SourceFiles/test/test_scenario.cpp`. Create the session with `Core::App().domain().active().createSession(...)` from an `MTP_user` with the `f_self` flag. Add peers with `processUser` and `processChat`, messages with `addNewMessage`, and take pictures with the helpers in `test_capture.h`. For secret chats, create the folder `tdata/D877F783D5D3EF8C` in the work directory before `createSession`, or their database can't be opened and nothing is stored. To answer a request as the server would, use `DeliverControlledRpcSuccess` from `test_rpc_fixture.h`.
2. Build, then run it without a network, so that nothing reaches Telegram. The work directory needs an empty file named `testing`, or the scenario refuses to start:

   ```
   mkdir -p /tmp/scn/wd /tmp/scn/ev && touch /tmp/scn/wd/testing
   TDESKTOP_TEST_EVIDENCE_DIR=/tmp/scn/ev TDESKTOP_TEST_WATCHDOG=60 timeout 90 unshare -n \
     xvfb-run -a -s "-screen 0 1280x900x24" out/Debug/AyuGram -testagent -noupdate -workdir /tmp/scn/wd/
   ```

   Results and pictures land in the evidence directory. Run it on the unchanged code too, to see it fail there.
3. Put `test_scenario.cpp` back before you commit: `git checkout -- Telegram/SourceFiles/test/test_scenario.cpp`.

## Known failures

`.github/scripts/linux_known_failures.txt` lists the checks of `test_text` that Telegram's own code fails. The check fails when another one appears and when a listed one is gone. Never add a line to get a change through: only for a failure that Telegram's unchanged code has too, with the proof in the commit. Never loosen a test.

## What this can't show

Say so in the report when the change touches one of these:

- Anything that needs Telegram's servers or another person: signing in, ghost mode, secret chats with a real peer, and what the server really answers. A made-up session shows only what the scenario feeds it.
- Windows and macOS: their `platform/` code, window frames, fonts, notifications, the installer and the update itself. The `Windows` and `macOS` workflows only compile them.
- The optimized Release build. This one is Debug, so it says nothing about speed.
- Calls, sound, camera, video decoding on a graphics card, the system tray, Wayland, and scales other than 100%.
- Tests that exist only for Windows or macOS: `test_core_settings`, `test_text_contracts`, `test_iv_editor_state`, `test_updater_win`. No workflow runs them.
