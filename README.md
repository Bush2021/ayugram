# AyuGram (Bush2021's fork)

![AyuGram Logo](.github/AyuGram.png)
![AyuChan](.github/AyuChan.png)

[ English | [Русский](README-RU.md) ]

A personal fork of [AyuGram Desktop](https://github.com/AyuGram/AyuGramDesktop),
which is based on [Telegram Desktop](https://github.com/telegramdesktop/tdesktop).
Bush2021 maintains this fork to bring in upstream changes promptly while keeping
AyuGram features and adding features for personal use. Merge conflicts are resolved
with those features in mind, and changes are built on GitHub Actions runners.

Development builds are on the [Nightly](#development-builds) prerelease.
[Releases](https://github.com/Bush2021/ayugram/releases) follow upstream version
releases.

## What this fork adds

### Profile music covers

The profile keeps AyuGram's album-cover card below Telegram's music and balance
pills. Missing covers can be fetched, and the card can use colors from the cover.

### Qt 6 adjustments on Windows

The Windows build uses Qt 6 like upstream. This fork adjusts its CJK font fallback
and fixes Qt 6 popup menu behavior.

Translation language preferences are stored by language name so they survive
moving from an older Qt 5 build to a Qt 6 build.

### Rare scripts on Windows

Characters that the interface font lacks use the fonts Windows itself falls back to,
such as Sans Serif Collection and Segoe UI Historic. Text in scripts like Linear A,
Tai Tham, Yi or Bamum renders no matter how many other fonts are installed, instead
of showing boxes. A character that no installed font covers shows the usual box
rather than a black block. Windows 10 has no Sans Serif Collection, so some of these
scripts still show boxes there.

### AI translation

Translate messages with OpenAI or any service that has a compatible Chat Completions or
Responses API, including one on your own computer. Choose "AI (OpenAI-compatible)" as
the translation provider, then open "AI Translation" below it. "Test These Settings"
translates a sample and shows the answer, the time it took, or the service's error.

- **API URL** takes a base address or a full endpoint. The box shows where requests go.
- **Instructions** tell the model how to translate. Several messages share one request,
  and a message that the answer lacks is sent again on its own.
- **Extra Parameters** is a JSON object added to every request. It can replace a default
  parameter, and `null` removes one. Most services turn off thinking, which makes
  translation much faster, with one of these:

  | Service | Extra parameters |
  | --- | --- |
  | OpenAI | `{"reasoning_effort": "none"}` for Chat Completions, `{"reasoning": {"effort": "none"}}` for Responses |
  | DeepSeek, GLM | `{"thinking": {"type": "disabled"}}` |
  | Qwen | `{"enable_thinking": false}` |

  Some models always think and refuse these.

- **Translation-Only Model** is for models such as Qwen-MT. Every message is sent on its
  own, as plain text and without instructions. Qwen-MT also needs these extra parameters:
  `{"translation_options": {"source_lang": "auto", "target_lang": "{to_code}"}}`.
  For a model that expects a fixed prompt, change the message template.

`{to}` stands for the target language and `{to_code}` for its code, also in the extra
parameters.

The API key is optional and saved in the application's encrypted local settings.
Selecting an external translation provider prompts you to confirm where message text
will be sent.

### CJK spacing

Adds a space between Chinese or Japanese characters and Latin letters or digits, in
the style of pangu.js. In messages, captions, link previews, chat list previews and
notifications, the spacing only changes the display: quotes, Copy Text, and the
message itself keep the original text. Separate options add the spaces to messages
you send or edit. Code, links, mentions, hashtags and custom emoji stay untouched.

### Original date of forwarded messages

Shows when a forwarded message was first sent at the end of its "Forwarded from" line,
for example "Forwarded from Durov • Mar 12 at 14:30". The time in the corner of the
bubble still shows when the message arrived in the chat. The original time includes
seconds when Show Message Seconds is on. Turn it on in AyuGram's Chats settings, under
Messages.

### Settings backup

Export Settings and Import Settings on AyuGram's Other page save and restore one JSON
file. It holds the Telegram Desktop settings, experimental settings, keyboard
shortcuts, the local settings of each logged-in account, AyuGram settings and message
filters. Window positions, devices, the download folder and the interface scale stay
on the device. The API key and proxies are included only when you select them, as
plain text. Importing first saves the current settings to `tdata/ayu_backups`, then
restarts the app. Privacy, folders and other cloud settings are kept by Telegram and
are not part of the file.

### Selecting a range of messages

When unselected messages sit between the selected ones, the selection bar shows Select
Between. It selects every message from the first selected message to the last. To
select a range, select its first and last messages, then click Select Between. To
extend the range, select a message above or below it and click Select Between again.
Missing messages in the range load automatically, including in topics and comment
threads. At most 100 messages can be selected; if the range holds more, the
selection stays as it was and a notice says so.

### Copy as Markdown

The menu of a message has Copy as Markdown next to Copy Text. It also appears for selected
text and for several selected messages, which are copied with their authors and times. Bold,
italic, links, code blocks with their language, quotes, lists, tables and formulas become
GitHub Flavored Markdown, which GitHub, Obsidian and most editors read. Underline and a few
other styles that Markdown lacks become HTML tags, and spoilers become `||text||`.
Characters that Markdown would take for formatting are escaped, so the text reads the same
after pasting. Photos and files are not included. Hide the item, or show it only with Ctrl
or Shift held, in AyuGram's Chats settings, under Context Menu Elements.

### Messages in common groups

Another user's profile shows Messages in Common Groups when you share a group with them.
It lists their 20 most recent messages from each common group, newest first. Click one
to jump to it in its chat. Channels are not searched.

### Mention by ID

Typing @ and a user ID in the message field, such as @123456789, makes the mention
list suggest that user. In groups with Hide Members turned on, members who aren't
admins see only admins in that list, so typing an ID lets them mention members who
have no username. The suggestion appears only for someone the app already knows, such
as a contact or someone whose profile you opened. Choosing it inserts a mention with
their name, or their @username if they have one.

### Updates

AyuGram downloads updates in the background and installs them when it restarts,
including rebuilds of the same version such as `v7.5.2-r1`. Choose what it installs
with **Update channel** in AyuGram settings:

| Channel | Installs |
| --- | --- |
| Stable | Releases |
| Beta | Releases and prereleases, which follow Telegram Desktop beta versions |
| Nightly | All of the above and every build of the dev branch |

AyuGram never goes back to an older version on its own. After you move to Stable or
Beta, it keeps the version you have until that channel has a newer one. Changing the
channel or turning off **Update automatically** drops an update that was already
downloaded. Builds you compile yourself don't update, and AyuGram doesn't check for
updates while it uses an MTProto proxy, since the check would bypass the proxy.

### Privacy and external requests

This fork removes AyuGram's remote configuration service and crash report upload
paths. Update checks download files only from this repository's
[Update files](https://github.com/Bush2021/ayugram/releases/tag/updates) prerelease
on GitHub, every 8 to 16 hours. Turn off **Update automatically** in AyuGram
settings to stop them.

- External translation and GIF search show disclosures before sending data to
  the corresponding service or bot.
- A user's registration date is estimated on the device from the user ID. Asking
  a bot for a more precise date is optional and shows what will be sent first.
- Fetching missing music artwork from Apple's iTunes Search service is off by
  default. The setting explains which track information is sent when enabled.
- AyuGram language packs are cached, with network refreshes limited to once per day.
- Turning off Send Usage Statistics stops reporting how long channel posts stay on
  screen, what you open from them and from News, and how long you listen to music.
  Ghost mode's Don't Read Messages also stops these reports and skips marking
  featured sticker and emoji packs as read.
- Telegram's AI rewriting is unavailable in secret chats. Automatic rewriting
  in other chats requires a Telegram Premium subscription.
- Don't Sign In to Telegram Sites opens links to Telegram's own websites without the
  login token Telegram adds to them.
- Disable Global Search stops the chat list search from asking Telegram for public
  chats and channels that match what you type.
- Link Opening Rules remove the parameters you list from links you open, such as
  `utm_source` or YouTube's `si`, and can open another domain instead, for example
  old.reddit.com for reddit.com. No rules are set by default. Messages keep the
  original link.

### Other changes

- Ads have three modes: Show Ads, Camouflage, and Strict Block. Camouflage, the default,
  requests ads but hides them; Strict Block skips ad requests.
- The domains that Improve Link Previews uses can be edited as rules, one per line,
  such as `x.com fixupx.com`. A `*.` prefix covers subdomains and can keep them.
- Session details show more fields: whether it is an official app, API ID, platform,
  creation date, and the server region.
- Compatibility fixes preserve AyuGram settings as upstream UI code changes,
  including the gift button toggle and filtering out sticker packs you have not added.
- Reply to Forward is available for standard forwards. It is hidden in secret chats
  and for messages that AyuGram forwards by copying or reuploading.
- The build tooltip includes the source commit hash to help identify development builds.

### Secret chats (development builds)

Secret chats are Telegram Desktop's own since 7.6.1. Releases v7.5.4 to v7.6.0-r1
had this fork's version of them. On the first start after the update, its chats and
their messages move to Telegram Desktop's storage. A chat that the other person
hadn't accepted yet is closed, so start it again.

- New Secret Chat in the side menu starts one from your contacts.
- Don't Read Messages holds back read receipts in secret chats, including the one
  that starts the other side's self-destruct timer. Don't Send Typing covers them too.
  Read on Interact marks the chat as read when you send a message, and Burn in the
  menu of self-destructing media tells the other side that you opened it.
- Link previews are off by default, because a preview sends the link you type to
  Telegram. Turn them on in Settings > Privacy and Security > Secret chats.
- The profile page lists the photos, videos, files, links, music and voice messages of
  the chat. Media that starts its self-destruct timer when opened isn't listed.
- The search above the chat list also finds messages in secret chats, up to the 50
  newest in each. They are searched on your device. Telegram gets the words you search
  for, as in any search there.
- Hold a secret chat in the list, or click it with Alt, to preview it without marking it
  as read. A chat that is already open has no preview.
- Translate works when the translator is not Telegram. The text you translate goes to the
  service you chose.
- "Hide names in notifications", in the secret chat settings, leaves the name and the
  photo out of their notifications. It is off by default.
- Links open without Telegram's login token and follow Link Opening Rules.
- Deleted messages are never saved.

## Downloads and updates

### Development builds

The [Nightly](https://github.com/Bush2021/ayugram/releases/tag/nightly) prerelease
has the newest build of the dev branch. It can contain features added since the
latest release.

| System | Download |
| --- | --- |
| Windows x64 | `AyuGram_nightly_windows_x64.zip` |
| macOS, Apple silicon | `AyuGram_nightly_macOS_arm64.zip` |

Extract the whole archive; Windows builds include a `modules` folder that belongs
alongside the executable. To keep getting these builds, choose **Nightly** as the
update channel in AyuGram settings.

### Releases

Download versioned packages from [Releases](https://github.com/Bush2021/ayugram/releases).
Windows packages have `_windows_x64` in their filenames, and macOS packages have
`_macOS_arm64`. The macOS packages run on Apple silicon Macs with macOS 12 or later.
Older releases also have a `_Qt6_win10+` Windows package; the `_windows_x64`
package in those releases uses Qt 5.

Releases follow upstream releases. For newer changes between releases, use the
Nightly builds above.

### Building from source

See the build instructions for [Windows](docs/building-win.md),
[macOS](docs/building-mac.md), and [Linux](docs/building-linux.md).

For upstream AyuGram packages distributed through Winget, Scoop, Homebrew, or Linux
package repositories, see the [upstream download instructions](https://github.com/AyuGram/AyuGramDesktop#downloads).
The downloads for Bush2021's fork are the Actions artifacts and Releases linked above.

## Features inherited from AyuGram

- Configurable ghost mode
- Deleted and edited message history, with anti-recall
- Font and appearance customization
- Streamer mode
- Local Telegram Premium appearance
- Message translation
- Media preview and quick reactions with force click on macOS

See the [AyuGram documentation](https://docs.ayugram.one/desktop/) for shared features.
The screenshots below show AyuGram's interface and shared settings.

<h3>
  <details>
    <summary>Preview</summary>
    <table>
      <tr>
        <td><img src='.github/demos/demo1.png' width='268' alt='Preferences'></td>
        <td><img src='.github/demos/demo2.png' width='268' alt='AyuGram Options'></td>
        <td><img src='.github/demos/demo3.png' width='268' alt='Message Filters'></td>
      </tr>
      <tr>
        <td><img src='.github/demos/demo4.png' width='268' alt='Appearance'></td>
        <td><img src='.github/demos/demo5.png' width='268' alt='Chats'></td>
      </tr>
    </table>
  </details>
</h3>

## Support upstream

AyuGram's [donation page](https://docs.ayugram.one/donate/) supports the upstream
AyuGram project. The artwork and shared features in this fork come from AyuGram
and its contributors.

## Credits

### Telegram clients

- [AyuGram Desktop](https://github.com/AyuGram/AyuGramDesktop)
- [Telegram Desktop](https://github.com/telegramdesktop/tdesktop)
- [Kotatogram](https://github.com/kotatogram/kotatogram-desktop)
- [64Gram](https://github.com/TDesktop-x64/tdesktop)
- [Forkgram](https://github.com/forkgram/tdesktop)
- [Nnngram](https://github.com/NextAlone/Nnngram) for the user ID and registration
  date reference points

### Libraries used

- [JSON for Modern C++](https://github.com/nlohmann/json)
- [SQLite](https://github.com/sqlite/sqlite)
- [sqlite_orm](https://github.com/fnc12/sqlite_orm)
- [androidx sources](https://github.com/androidx/androidx)

### Icons

- [Solar Icon Set](https://www.figma.com/community/file/1166831539721848736)

### Bots

- [TelegramDB](https://t.me/tgdatabase) for username lookup by ID (until closing free inline mode at 2 April 2026)