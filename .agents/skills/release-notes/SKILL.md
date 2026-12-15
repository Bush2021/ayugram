---
name: release-notes
description: Write release notes for a Bush2021/ayugram release, usually the draft that the Prepare release workflow made, before it is published. Links the matching Telegram Desktop release, any new AyuGram releases, and summarizes this fork's own commits.
---

# Release Notes

Argument: tag (default: the newest draft, else the latest release). Compare against the previous published release.

A draft has no tag yet; its commit is `targetCommitish` in `gh release view <tag> --json targetCommitish`. A published release's tag exists on `origin`, and a local tag of the same name usually came from `tg` and points elsewhere. Resolve published tags with `git ls-remote origin refs/tags/<tag>` and compare those SHAs, never the local tags.

- Link the Telegram Desktop release with the same tag, and AyuGram releases published since the previous release.
- List fork-only commits (not in `tg/dev` or `ayu/dev`), plus new Bush2021 commits in forked submodules. Those submodules are rebased, so skip rebased copies of old commits.
- Keep user-visible changes only. One line each, linked to its commit.
- Use present tense for feature and fix entries, with no trailing period.
- Use named Markdown links for upstream release names and commit references, as shown in the template.
- Leave the Full Changelog URL bare so GitHub renders it.

```markdown
## Upstream
- [Telegram Desktop TAG](https://github.com/telegramdesktop/tdesktop/releases/tag/TAG)
- [AyuGram vX.Y.Z](https://github.com/AyuGram/AyuGramDesktop/releases/tag/vX.Y.Z)

## Features
- <change> ([abc1234](<commit link>))

## Fixes
- <fix> ([abc1234](<commit link>))

**Full Changelog**: https://github.com/Bush2021/ayugram/compare/PREV...TAG
```

Show the draft. Update the release only after approval.
