// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Bush2021, 2026
#pragma once

#include "ui/text/text_entity.h"

#include <optional>
#include <vector>

// What this fork's own secret chats, which Telegram's replaced, left on disk.
namespace AyuFeatures::SecretChatsImport::Legacy {

enum class ChatStage : qint32 {
	Requested,
	Waiting,
	Ready,
	Closed,
};

enum class RekeyStage : qint32 {
	None,
	Requested,
	Accepted,
};

enum class OutgoingFileKind : qint32 {
	Uploaded = 1,
	BigUploaded = 2,
	Existing = 3,
};

enum class ServiceKind : qint32 {
	None,
	SetTtl,
	Screenshot,
	FileRejected,
};

struct EncryptedFile {
	int64 id = 0;
	int64 accessHash = 0;
	int64 size = 0;
	int32 dcId = 0;
	int32 keyFingerprint = 0;
};

struct OutgoingFile {
	OutgoingFileKind kind = OutgoingFileKind::Uploaded;
	int64 id = 0;
	int32 parts = 0;
	int32 fingerprint = 0;
	int64 accessHash = 0;
};

struct UnackedMessage {
	int32 outSeqNo = 0;
	uint64 randomId = 0;
	QByteArray layer;
	std::optional<OutgoingFile> file;
	QByteArray pendingRecord;
};

struct HeldMessage {
	int32 outSeqNo = 0;
	QByteArray layer;
	TimeId date = 0;
	std::optional<EncryptedFile> file;
};

struct QueuedService {
	uint64 randomId = 0;
	QByteArray message;
};

struct QueuedFile {
	uint64 randomId = 0;
	QByteArray message;
	OutgoingFile file;
	QByteArray record;
	bool silent = false;
};

struct Chat {
	int32 chatId = 0;
	int64 accessHash = 0;
	uint64 userId = 0;
	bool creator = false;
	ChatStage stage = ChatStage::Closed;
	TimeId date = 0;
	int32 layerHis = 0;
	QByteArray key;
	int64 keyFingerprint = 0;
	QByteArray keyHash;
	TimeId keySetDate = 0;
	int32 messagesSinceKey = 0;
	int32 ttl = 0;
	int32 inCount = 0;
	int32 outCount = 0;
	int64 nextMsgId = 1;
	RekeyStage rekeyStage = RekeyStage::None;
	int64 rekeyExchangeId = 0;
	QByteArray rekeyOtherKey;
	int64 rekeyOtherFingerprint = 0;
	std::vector<UnackedMessage> unacked;
	std::vector<HeldMessage> held;
	std::vector<QueuedService> services;
	std::vector<QueuedFile> queuedFiles;
	int32 resendRequestedUpTo = 0;
	int32 hisInSeqNo = 0;
	QByteArray user;
};

struct Record {
	int64 id = 0;
	uint64 randomId = 0;
	bool out = false;
	bool unread = false;
	bool unsent = false;
	bool silent = false;
	TimeId date = 0;
	int32 ttl = 0;
	TimeId destroyAt = 0;
	TextWithEntities text;
	int64 replyToLocalId = 0;
	ServiceKind service = ServiceKind::None;
	int32 serviceTtl = 0;
	QByteArray media;
	std::optional<EncryptedFile> file;
	uint64 groupedId = 0;
};

void Wipe(Chat &chat);
void Wipe(Record &record);

[[nodiscard]] std::optional<std::vector<Chat>> ReadChats(
	const QByteArray &serialized);
[[nodiscard]] std::optional<std::vector<Record>> ReadHistory(
	const QByteArray &serialized);

} // namespace AyuFeatures::SecretChatsImport::Legacy
