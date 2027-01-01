// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Bush2021, 2027
#pragma once

#include "secret_chats/secret_chats_task.h"

namespace Main {
class Session;
} // namespace Main

namespace AyuFeatures::SecretChatsImport {

// Returns false when it should be tried again before any update is handled.
[[nodiscard]] SecretChats::Task<bool> Run(
	not_null<Main::Session*> session,
	int attempt);

} // namespace AyuFeatures::SecretChatsImport
