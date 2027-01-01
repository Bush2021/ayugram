---
paths:
  - "Telegram/SourceFiles/secret_chats/**"
  - "Telegram/SourceFiles/storage/storage_account*secret*"
  - "Telegram/SourceFiles/storage/storage_secret_chat*"
  - "Telegram/SourceFiles/ayu/features/secret_chats/**"
  - "Telegram/SourceFiles/ayu/features/secret_chats_import/**"
  - "Telegram/SourceFiles/tests/test_ayu_secret_chats_import.cpp"
  - "Telegram/SourceFiles/settings/sections/settings_secret_chats.cpp"
  - "Telegram/SourceFiles/core/core_settings.cpp"
---

# Secret chats

They are Telegram's own since the 7.6.1 merge. Releases v7.5.4 to v7.6.0-r1 had this fork's version, and `ayu/features/secret_chats_import/` moves its chats over on the first start.

- The import runs in `Instance::start()` before any update is handled. Until an old chat is stored, a message for it counts as accepted and the server drops it, so a failed import has to lock secret chats and try again.
- `Account::applySecretChatOpening()` erases the drafts of secret chats that the database doesn't know. While the old chats are still on disk it has to keep them for the import.
- The peer closes a chat when it asks for a message number that we can't send. An old message that can't be read is replaced by an empty one with the same number.
- The samples in `test_ayu_secret_chats_import.cpp` were written by the code of v7.6.0-r1. Never generate them again with the current code.
- `SendOptions::silentResolved` marks a choice that `ShouldSendSilent()` already made. Without it, sending without sound is turned around twice.
- Link previews are off by default here and on in Telegram Desktop. `Core::Settings` keeps the choice in the `ayu-secret-link-previews` pref, because the value in the stream can be Telegram's default that nobody chose. Keep the pref in a sync.

## Messages outside the open chat

`Chat` keeps one window of messages as `HistoryItem`s and destroys the rest when the window moves. Messages of secret chats have `MessageFlag::Local`, so `isRegular()` is false for them and Telegram's code often leaves them out.

- `SharedMedia` in `ayu/features/secret_chats/` indexes the media of a chat from the database in memory and creates the messages that a list shows. `SharedMedia::hold()` does the same for other lists, such as the search above the chat list. `Chat` asks `SharedMedia::keep()` before it destroys a message.
- Erase records from `Chat::_history` only inside a job of the secret chat queue. Other jobs keep indexes into it.
- When the window moves, its messages are destroyed before the new rows arrive. `ListWidget::restoreScrollState()` keeps a pending jump until then, or a jump to a far message stops halfway.
- Two views of one chat share its window. That is why an open chat has no preview.
- Translation must never send text of a secret chat to Telegram. `Ui::CanTranslateFrom()` hides the menu item when Telegram is the translator, and the automatic translation stays off.
