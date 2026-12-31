---
name: sync-tg
description: Merge Telegram Desktop upstream tg/dev into local dev while preserving AyuGram features, branding, resources, and forked-submodule histories. Use when asked to sync, update, or merge this repository with Telegram Desktop upstream.
---

# Sync Telegram Desktop

## Outcome

Merge current `tg/dev` into `dev` without losing Telegram changes or the AyuGram fork. Leave every submodule at an intentional commit and clearly distinguish local completion from publication. Do not build here: CI compiles and checks the merge once it is pushed.

Read `AGENTS.md` and `FORK.md` first. Treat `FORK.md` as the source of truth for remotes, protected fork surfaces, forked submodules, and branch roles.

## Safety boundary

- Start only from clean `dev` with all submodules initialized and aligned. Stop rather than stash, reset, clean, or disturb unrelated work.
- Capture enough of the starting fork surface to prove afterward that every change there is intentional.
- Never use `git submodule update --remote`.
- Publish without asking when nothing is left for the user to decide. Every force-push needs explicit approval, an exact lease, and the remote and ref being rewritten.

## Merge judgment

- Perform a real merge from `tg/dev` into `dev`.
- Preserve both features in shared conflicts. Adapt AyuGram code to Telegram's newer APIs and structure instead of restoring stale whole files or reverting upstream behavior.
- When both sides changed the same function, place the fork's code by when it runs, not by where it stood. The 7.6 merge kept a scheduled time that was worked out before Telegram's new wait for a transcription, so a long wait could outlast it.
- When Telegram adds a cache or a helper, give it the fork's value as one more parameter. A branch around it loses what Telegram added.
- Preserve AyuGram identity and branding. Take Telegram's current version and beta values.
- For each registered forked submodule, decide from ancestry and repository ownership. Keep the fork pointer when it already carries the required upstream history. If the fork itself must advance, rebase it onto its upstream, verify it, and push it to a new branch `sync-tg/<upstream sha>` of the fork before recording its new commit in the parent. Moving the fork's main branch there is a force-push.
- Let non-forked submodules follow Telegram's intended commits after verifying ambiguous ancestry.
- Stage only paths whose resolution has been inspected.

## Upstream feature audit

A sync also adapts the fork to what Telegram added, beyond resolving conflicts. Before publishing:

- Read every non-merge commit in `<merge-base>..tg/dev` and summarize them for the user, grouped by feature.
- List every MTP request, update, sponsored surface and `api.tl` method or flag the merge adds or changes. Check each against the fork's behavior:
  - ghost mode: anything that reports reading, viewing, listening, online state, typing or time spent, including analytics and recommendation feedback;
  - ad blocking: every sponsored request and parser, in each mode;
  - saved deleted and edited messages, filters, local premium, secret chats;
  - branding, and the privacy behavior `README.md` promises.
- Run `python3 .agents/skills/sync-tg/scripts/fork_gaps.py <merge-base> tg/dev` and settle every line it prints: follow the value to where it is used and say why the fork's behavior holds there, or adapt it. About half the gaps of past syncs were in files Telegram had just added, where nothing conflicts and the build passes.
- For a new server field or flag, check whether official clients use it too (Telegram-iOS `master`), to tell server features from tdesktop-only ones.
- Read Telegram's changes to CI and library preparation: `.github/workflows/`, including the files the fork deletes (`canary.yml`, `win7-gate.yml`), `Telegram/build/prepare/prepare.py` and `Telegram/build/prune_libraries.sh`. Port what the fork's `win.yml`, `mac.yml` and `mac_packaged.yml` need: new library stages, cache keys, and the sources a cache prune must keep.
- When `Telegram/build/docker/centos_env/` changed, pin the image Telegram built from it: put the digest of `ghcr.io/telegramdesktop/tdesktop/centos_env:latest` in `.github/scripts/linux_build.sh`.
- Close a gap yourself when the fork's existing behavior already settles how. Ask first, with a proposed design, when it concerns ghost mode, ad blocking or privacy, or means giving up or choosing between features.
- Commit adaptations separately from the merge.

## Verification and publication

The merge is locally complete only when:

- the merge contains the intended Telegram parent and preserves the AyuGram behavior;
- the conflict resolutions, as `git show --remerge-diff <merge>` prints them, are reviewed like the adaptation commits;
- every protected-surface difference from the starting snapshot is reviewed and intentional;
- the upstream feature audit is done, and every gap is closed or has the user's decision;
- all submodules are clean, aligned with their recorded commits, and forked pointers belong to the intended fork histories;
- the parent worktree is clean and the checkout has returned to `dev`.

While a question is open, push the merge to the branch `sync-tg/<upstream sha>` instead of `dev` and wait. Otherwise push the forked submodules, then `dev`, and report the audit with what you adapted. Pushing `dev` starts the Windows, macOS and Linux workflows. Follow them until they are green, and fix what fails with the `ci-triage` skill. Offer a `macOS packaged` dispatch after publication, and run it only with fresh approval. Report which branches remain local or published, and which workflows ran and with what result.

When a gap turns up after a sync, add what would have shown it in the same push: a pattern in `fork_gaps.py` when a line of Telegram's code gives it away, otherwise a sentence here.
