// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Bush2021, 2027
#pragma once

#include "ayu/features/secret_chats_import/legacy_secret_chats.h"
#include "secret_chats/secret_chats_store.h"
#include "secret_scheme.h"

namespace AyuFeatures::SecretChatsImport {

using SecretEntities = Fn<QVector<SecretApi::MTPMessageEntity>(
	const EntitiesInText &entities,
	int32 layer)>;

struct Converted {
	SecretChats::ChatState state;
	std::vector<SecretChats::HistoryRecord> records;
};

[[nodiscard]] Converted Convert(
	const Legacy::Chat &chat,
	const std::vector<Legacy::Record> &history,
	const SecretEntities &entities,
	TimeId now);

} // namespace AyuFeatures::SecretChatsImport
