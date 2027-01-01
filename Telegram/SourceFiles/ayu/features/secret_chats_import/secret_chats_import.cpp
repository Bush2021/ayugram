// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Bush2021, 2027
#include "ayu/features/secret_chats_import/secret_chats_import.h"

#include "ayu/features/secret_chats_import/secret_chats_convert.h"
#include "base/unixtime.h"
#include "data/data_session.h"
#include "data/data_user.h"
#include "main/main_session.h"
#include "secret_chats/secret_chats_encryption.h"
#include "secret_chats/secret_chats_entities.h"
#include "storage/details/storage_secret_chat_records.h"
#include "storage/serialize_common.h"
#include "storage/serialize_peer.h"
#include "storage/storage_account.h"

namespace AyuFeatures::SecretChatsImport {
namespace {

using SecretChats::Task;
using SecretChats::WipeAndClear;

constexpr auto kMaxReadAttempts = 3;

struct Imported {
	std::vector<Converted> chats;

	~Imported() {
		for (auto &chat : chats) {
			SecretChats::WipeState(chat.state);
			for (auto &record : chat.records) {
				SecretChats::WipeRecord(record);
			}
		}
	}
};

void FillUser(
		not_null<Main::Session*> session,
		const QByteArray &serialized,
		SecretChats::ChatState &state) {
	if (!serialized.isEmpty()) {
		auto stream = Serialize::ByteArrayReader(serialized);
		auto appVersion = quint32();
		stream >> appVersion;
		if (stream.ok()) {
			Serialize::readPeer(session, int(appVersion), stream);
		}
	}
	const auto user = session->data().userLoaded(UserId(state.userId));
	if (user) {
		state.userAccessHash = user->accessHash();
		state.userFirstName = user->firstName;
		state.userLastName = user->lastName;
	}
}

[[nodiscard]] Task<bool> Save(
		not_null<Main::Session*> session,
		const Converted &chat) {
	auto &local = session->local();
	const auto id = secretChatIdFromRawId(chat.state.rawId);
	auto state = SecretChats::SerializeState(chat.state);
	auto keys = SecretChats::SerializeStateKeys(chat.state);
	const auto wipe = gsl::finally([&] {
		WipeAndClear(state);
		WipeAndClear(keys);
	});
	if (!co_await local.writeSecretChatSession(id, state, keys)) {
		co_return false;
	}
	for (const auto &record : chat.records) {
		if (!co_await local.writeSecretChatRecord(id, record, false)) {
			co_return false;
		}
	}
	for (const auto &op : chat.state.outbox) {
		const auto saved = co_await local.writeSecretChatOutbox(id, {
			.key = qint64(op.randomId),
			.payload = SecretChats::SerializeOutboxOp(op),
		});
		if (!saved) {
			co_return false;
		}
	}
	co_return co_await local.importLegacySecretDrafts(id);
}

} // namespace

Task<bool> Run(not_null<Main::Session*> session, int attempt) {
	auto &local = session->local();
	if (!local.hasLegacySecretChats()) {
		co_return true;
	}
	const auto lastRead = (attempt >= kMaxReadAttempts);
	auto serialized = local.readLegacySecretChats();
	auto chats = serialized
		? Legacy::ReadChats(*serialized)
		: std::nullopt;
	if (serialized) {
		WipeAndClear(*serialized);
	}
	if (!chats) {
		LOG(("Secret Import Error: could not read the old chats."));
		co_return lastRead;
	}
	const auto wipe = gsl::finally([&] {
		for (auto &chat : *chats) {
			Legacy::Wipe(chat);
		}
	});
	const auto entities = [](const EntitiesInText &list, int32 layer) {
		return SecretChats::EntitiesToSecret(list, layer);
	};
	auto imported = Imported();
	auto unreadable = base::flat_set<int32>();
	for (const auto &chat : *chats) {
		const auto id = secretChatIdFromRawId(chat.chatId);
		if (!chat.chatId || !chat.userId || local.hasStoredSecretChat(id)) {
			continue;
		}
		auto history = local.readLegacySecretHistory(peerFromSecretChat(id));
		auto records = history
			? Legacy::ReadHistory(*history)
			: std::nullopt;
		if (history) {
			WipeAndClear(*history);
		}
		if (!records) {
			LOG(("Secret Import Error: could not read the history of %1."
				).arg(chat.chatId));
			if (!lastRead) {
				co_return false;
			}
			unreadable.emplace(chat.chatId);
			records.emplace();
		}
		imported.chats.push_back(
			Convert(chat, *records, entities, base::unixtime::now()));
		for (auto &record : *records) {
			Legacy::Wipe(record);
		}
		FillUser(session, chat.user, imported.chats.back().state);
	}
	const auto saved = co_await local.secretChatTransaction(
		[&]() -> Task<bool> {
			for (const auto &chat : imported.chats) {
				if (!co_await Save(session, chat)) {
					co_return false;
				}
			}
			// The server then repeats everything not confirmed to it yet.
			co_return (local.secretChatsQts() >= 0)
				|| co_await local.writeSecretChatsQts(0);
		});
	if (!saved) {
		LOG(("Secret Import Error: could not save %1 chats."
			).arg(imported.chats.size()));
		co_return false;
	}
	for (const auto &chat : *chats) {
		if (!unreadable.contains(chat.chatId)) {
			local.writeLegacySecretHistory(
				peerFromSecretChat(secretChatIdFromRawId(chat.chatId)),
				QByteArray());
		}
	}
	local.writeLegacySecretChats(QByteArray());
	LOG(("Secret Import Info: imported %1 chats."
		).arg(imported.chats.size()));
	co_return true;
}

} // namespace AyuFeatures::SecretChatsImport
