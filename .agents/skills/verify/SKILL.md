---
name: verify
description: Build the Linux Debug app, run the tests, start the app without a screen and look at pictures of it, in a cloud session or in CI. Use after changing code here and before saying that a change works, and when asked to run, start or screenshot the app.
---

# Verify a change

Compiling is not proof. Run the changed part, look at the picture, and say what you could not reach.

## Where

- **In this session** when Docker runs and there are 4 cores, 15 GB of memory and 30 GB of free disk. The first build takes about 85 minutes, a small change after it under a minute. The compiler cache in `~/.cache/ayugram-ccache` makes a rebuild from an empty `out/` short too.
- **In CI** otherwise. The `Linux` workflow runs the same two scripts on every push to `dev` that builds, and on any branch with `gh api -X POST repos/Bush2021/ayugram/actions/workflows/linux.yml/dispatches -f ref=<branch>`. The artifact `linux-check` holds its pictures and logs. A cloud session can read the job's log but usually can't download artifacts, so link the run for the user to open. It publishes nothing.

## Build and check

1. Start Docker if it isn't running: `nohup dockerd > /tmp/dockerd.log 2>&1 &`. The image's layers come from `pkg-containers.githubusercontent.com`, which the network settings must allow.
2. Get the submodules: `git submodule update --init --recursive --depth=1 --jobs 4`.
3. Build: `KEEP_GOING=1 .github/scripts/linux_build.sh > /tmp/build.log 2>&1` in the background. Wait for it within the turn, because an idle session stops it. Don't edit the script while it runs.
4. Install the tools once: `apt-get install -y xvfb xdotool imagemagick`.
5. Check: `.github/scripts/linux_check.sh /tmp/check`. It runs 14 tests, starts the app, opens Settings and quits it. Then open `app-start.png`, `app-settings.png` and `test_text.png` there.

A new test goes into the list in `linux_check.sh`, and into `linux_build.sh` if the default target leaves it out. A listed test that wasn't built fails.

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

## Known failures

`.github/scripts/linux_known_failures.txt` lists the checks of `test_text` that Telegram's own code fails. The check fails when another one appears and when a listed one is gone. Never add a line to get a change through: only for a failure that Telegram's unchanged code has too, with the proof in the commit. Never loosen a test.

## What this can't show

Say so in the report when the change touches one of these:

- Anything behind the login: chats, messages, AyuGram's own settings page, ghost mode, saved deleted messages, filters, secret chats with a real peer. The app stays on its first screen.
- Windows and macOS: their `platform/` code, window frames, fonts, notifications, the installer and the update itself. The `Windows` and `macOS` workflows only compile them.
- The optimized Release build. This one is Debug, so it says nothing about speed.
- Calls, sound, camera, video decoding on a graphics card, the system tray, Wayland, and scales other than 100%.
- Tests that exist only for Windows or macOS: `test_core_settings`, `test_text_contracts`, `test_iv_editor_state`, `test_updater_win`. No workflow runs them.
