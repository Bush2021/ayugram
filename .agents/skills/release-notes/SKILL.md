---
name: release-notes
description: Draft English release notes for Bush2021/ayugram, separating AyuGram Desktop highlights from changes made in this fork, including after sync-ayu.
---

# Release Notes

Use the requested tag or the newest draft, falling back to the latest published version. Compare with the previous published version, including prereleases. Skip the rolling `nightly` and `updates` releases.

Read a draft's `targetCommitish` with `gh release view <tag> -R Bush2021/ayugram --json targetCommitish`. Resolve published tags with `git ls-remote origin refs/tags/<tag>`. Local tags often point to Telegram Desktop.

## Attribute changes

Compare the two release trees with `git diff PREV_SHA TARGET_SHA`. After sync-ayu, rewritten commits can repeat features already shipped. Check the final behavior against the previous release and read the original patches, including merge resolutions and co-author credits. Describe each user-visible change once.

- **Upstream** links the matching Telegram Desktop release, unless the previous version was built on the same one. Strip the fork's `-rN` suffix only from the Telegram tag. Link new AyuGram Desktop releases included in the target. For unreleased Ayu changes, link the upstream comparison between the Ayu revisions actually included in the two builds. Identify those revisions on Ayu's first-parent history. A shared Telegram merge base can give the wrong range.
- **Highlights from AyuGram Desktop** goes under Upstream when the release incorporates new Ayu work. Summarize the main changes users get, grouped by feature. The upstream link covers these bullets. Skip changes excluded by fork policy and features already available in the previous build.
- **Changes in this fork** covers only this fork's new behavior, including new Bush2021 work in forked submodules. Check the pinned submodule revisions for rebased copies. If the fork extends an upstream feature, describe only the extra behavior here. Link each entry to the commit in the repository that ships it.

Check local release notes in `.local/HANDOFF.md` for one-time upgrade steps. Verify they apply to this version and put any required user action next to the affected change. Keep internal details private.

Omit empty sections. Use short bullets, present tense and no trailing periods. Keep the fork's full tags in the bare Full Changelog URL.

```markdown
## Upstream
- [Telegram Desktop TG_TAG](https://github.com/telegramdesktop/tdesktop/releases/tag/TG_TAG)
- [AyuGram Desktop (OLD...NEW)](https://github.com/AyuGram/AyuGramDesktop/compare/OLD...NEW)

### Highlights from AyuGram Desktop
- <upstream highlight>

## Changes in this fork
- <fork change> ([abc1234](<commit link>))

**Full Changelog**: https://github.com/Bush2021/ayugram/compare/PREV...TAG
```

Show the draft. Obtain explicit approval immediately before editing a GitHub release. Publishing requires separate approval.
