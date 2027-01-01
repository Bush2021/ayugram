// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Bush2021, 2026
#include "ayu/features/secret_chats_import/legacy_secret_chats.h"

#include "secret_chats/secret_chats_encryption.h"

#include <QtCore/QDataStream>

#include <algorithm>

namespace AyuFeatures::SecretChatsImport::Legacy {
namespace {

using SecretChats::WipeAndClear;

constexpr auto kChatsVersion = qint32(8);
constexpr auto kHistoryVersion = qint32(5);
constexpr auto kMaxChats = qint32(10'000);
constexpr auto kMaxRecords = qint32(1'000'000);
constexpr auto kMaxPending = qint32(100'000);
constexpr auto kMaxHeld = qint32(1'000);
constexpr auto kMaxTtl = qint32(7 * 86400);

[[nodiscard]] bool Good(const QDataStream &stream) {
	return stream.status() == QDataStream::Ok;
}

[[nodiscard]] bool ReadCount(
		QDataStream &stream,
		qint32 &count,
		qint32 limit) {
	stream >> count;
	return Good(stream) && (count >= 0) && (count <= limit);
}

[[nodiscard]] bool ReadFlag(QDataStream &stream) {
	auto value = qint32();
	stream >> value;
	return (value == 1);
}

void SkipBytes(QDataStream &stream) {
	auto skipped = QByteArray();
	stream >> skipped;
	WipeAndClear(skipped);
}

[[nodiscard]] TextWithEntities ReadText(QDataStream &stream) {
	auto text = QString();
	auto tags = QByteArray();
	stream >> text >> tags;
	return {
		text,
		TextUtilities::ConvertTextTagsToEntities(
			TextUtilities::DeserializeTags(tags, int(text.size()))),
	};
}

[[nodiscard]] EncryptedFile ReadEncryptedFile(QDataStream &stream) {
	auto result = EncryptedFile();
	stream
		>> result.id
		>> result.accessHash
		>> result.size
		>> result.dcId
		>> result.keyFingerprint;
	return result;
}

[[nodiscard]] std::optional<OutgoingFile> ReadOutgoingFile(
		QDataStream &stream) {
	auto result = OutgoingFile();
	auto kind = qint32();
	auto checksum = QString();
	stream
		>> kind
		>> result.id
		>> result.parts
		>> checksum
		>> result.fingerprint
		>> result.accessHash;
	result.kind = OutgoingFileKind(kind);
	if (!Good(stream)
		|| kind < qint32(OutgoingFileKind::Uploaded)
		|| kind > qint32(OutgoingFileKind::Existing)
		|| !result.id
		|| (result.kind != OutgoingFileKind::Existing
			&& result.parts <= 0)) {
		return std::nullopt;
	}
	return result;
}

[[nodiscard]] bool ReadRekey(QDataStream &stream, Chat &chat) {
	auto stage = qint32();
	stream >> stage >> chat.rekeyExchangeId;
	SkipBytes(stream);
	stream >> chat.rekeyOtherKey >> chat.rekeyOtherFingerprint;
	chat.rekeyStage = (stage >= qint32(RekeyStage::None)
		&& stage <= qint32(RekeyStage::Accepted))
		? RekeyStage(stage)
		: RekeyStage::None;
	return Good(stream);
}

[[nodiscard]] bool ReadUnacked(
		QDataStream &stream,
		qint32 version,
		UnackedMessage &message) {
	stream >> message.outSeqNo >> message.randomId >> message.layer;
	if (version >= 6) {
		auto present = qint32();
		stream >> present;
		if (!Good(stream) || (present != 0 && present != 1)) {
			return false;
		} else if (present) {
			message.file = ReadOutgoingFile(stream);
			if (!message.file) {
				return false;
			}
		}
	}
	if (version >= 7) {
		stream >> message.pendingRecord;
	}
	return Good(stream);
}

[[nodiscard]] bool ReadHeld(QDataStream &stream, HeldMessage &message) {
	stream >> message.outSeqNo >> message.layer >> message.date;
	if (ReadFlag(stream)) {
		message.file = ReadEncryptedFile(stream);
		if (message.file->size <= 0) {
			return false;
		}
	}
	return Good(stream);
}

[[nodiscard]] bool ReadQueuedFile(QDataStream &stream, QueuedFile &queued) {
	stream >> queued.randomId >> queued.message;
	const auto file = ReadOutgoingFile(stream);
	auto silent = qint32();
	stream >> queued.record >> silent;
	if (!Good(stream)
		|| !file
		|| !queued.randomId
		|| (silent != 0 && silent != 1)) {
		return false;
	}
	queued.file = *file;
	queued.silent = (silent == 1);
	return true;
}

[[nodiscard]] bool ReadChat(
		QDataStream &stream,
		qint32 version,
		Chat &chat) {
	stream >> chat.chatId >> chat.accessHash >> chat.userId;
	chat.creator = ReadFlag(stream);
	auto stage = qint32();
	stream
		>> stage
		>> chat.date
		>> chat.layerHis
		>> chat.key
		>> chat.keyFingerprint
		>> chat.keySetDate
		>> chat.messagesSinceKey;
	chat.stage = (stage >= qint32(ChatStage::Requested)
		&& stage <= qint32(ChatStage::Closed))
		? ChatStage(stage)
		: ChatStage::Closed;
	SkipBytes(stream); // exponent, no prime is stored next to it
	stream
		>> chat.ttl
		>> chat.inCount
		>> chat.outCount
		>> chat.nextMsgId;
	chat.ttl = std::clamp(chat.ttl, 0, kMaxTtl);
	if (!Good(stream)
		|| chat.messagesSinceKey < 0
		|| chat.inCount < 0
		|| chat.outCount < 0
		|| chat.nextMsgId <= 0
		|| !ReadRekey(stream, chat)) {
		return false;
	}

	auto count = qint32();
	if (!ReadCount(stream, count, kMaxPending)) {
		return false;
	}
	for (auto i = 0; i != count; ++i) {
		if (!ReadUnacked(stream, version, chat.unacked.emplace_back())) {
			return false;
		}
	}
	if (!ReadCount(stream, count, kMaxHeld)) {
		return false;
	}
	for (auto i = 0; i != count; ++i) {
		if (!ReadHeld(stream, chat.held.emplace_back())) {
			return false;
		}
	}
	stream >> chat.resendRequestedUpTo;
	if (version >= 2) {
		stream >> chat.hisInSeqNo;
	}
	if (version >= 3) {
		SkipBytes(stream);
	}
	if (version >= 4) {
		if (!ReadCount(stream, count, kMaxPending)) {
			return false;
		}
		for (auto i = 0; i != count; ++i) {
			auto &service = chat.services.emplace_back();
			stream >> service.randomId >> service.message;
			if (!Good(stream)) {
				return false;
			}
		}
	}
	if (version >= 5) {
		stream >> chat.user;
	}
	if (version >= 8) {
		if (!ReadCount(stream, count, kMaxPending)) {
			return false;
		}
		for (auto i = 0; i != count; ++i) {
			if (!ReadQueuedFile(stream, chat.queuedFiles.emplace_back())) {
				return false;
			}
		}
	}
	return Good(stream);
}

[[nodiscard]] bool ReadRecord(
		QDataStream &stream,
		qint32 version,
		Record &record) {
	stream >> record.id >> record.randomId;
	record.out = ReadFlag(stream);
	record.unread = ReadFlag(stream);
	stream >> record.date >> record.ttl >> record.destroyAt;
	record.ttl = std::clamp(record.ttl, 0, kMaxTtl);
	record.text = ReadText(stream);
	auto service = qint32();
	stream >> record.replyToLocalId >> service;
	record.service = (service >= qint32(ServiceKind::None)
		&& service <= qint32(ServiceKind::FileRejected))
		? ServiceKind(service)
		: ServiceKind::None;
	auto payload = QByteArray();
	stream >> payload;
	record.serviceTtl = std::clamp(payload.toInt(), 0, kMaxTtl);
	if (version >= 2) {
		stream >> record.media;
		if (ReadFlag(stream)) {
			record.file = ReadEncryptedFile(stream);
			if (record.file->size <= 0) {
				return false;
			}
		}
	}
	if (version >= 3) {
		record.unsent = ReadFlag(stream);
	}
	if (version >= 4) {
		stream >> record.groupedId;
	}
	if (version >= 5) {
		record.silent = ReadFlag(stream);
	}
	return Good(stream);
}

template <typename Entry, typename ReadEntry, typename ReadTail>
[[nodiscard]] std::optional<std::vector<Entry>> ReadList(
		const QByteArray &serialized,
		qint32 maxVersion,
		qint32 maxCount,
		ReadEntry &&readEntry,
		ReadTail &&readTail) {
	auto result = std::vector<Entry>();
	if (serialized.isEmpty()) {
		return result;
	}
	auto valid = false;
	const auto wipe = gsl::finally([&] {
		if (!valid) {
			for (auto &entry : result) {
				Wipe(entry);
			}
		}
	});
	auto stream = QDataStream(serialized);
	stream.setVersion(QDataStream::Qt_5_1);
	auto version = qint32();
	auto count = qint32();
	stream >> version;
	if (!Good(stream)
		|| version < 1
		|| version > maxVersion
		|| !ReadCount(stream, count, maxCount)) {
		return std::nullopt;
	}
	for (auto i = 0; i != count; ++i) {
		if (!readEntry(stream, version, result.emplace_back())) {
			return std::nullopt;
		}
	}
	if (!stream.atEnd()) {
		for (auto &entry : result) {
			readTail(stream, entry);
		}
	}
	if (!Good(stream) || !stream.atEnd()) {
		return std::nullopt;
	}
	valid = true;
	return std::make_optional(std::move(result));
}

} // namespace

void Wipe(Chat &chat) {
	WipeAndClear(chat.key);
	WipeAndClear(chat.keyHash);
	WipeAndClear(chat.rekeyOtherKey);
	for (auto &message : chat.unacked) {
		WipeAndClear(message.layer);
		WipeAndClear(message.pendingRecord);
	}
	for (auto &message : chat.held) {
		WipeAndClear(message.layer);
	}
	for (auto &service : chat.services) {
		WipeAndClear(service.message);
	}
	for (auto &queued : chat.queuedFiles) {
		WipeAndClear(queued.message);
		WipeAndClear(queued.record);
	}
}

void Wipe(Record &record) {
	WipeAndClear(record.text.text);
	WipeAndClear(record.media);
}

std::optional<std::vector<Chat>> ReadChats(const QByteArray &serialized) {
	return ReadList<Chat>(
		serialized,
		kChatsVersion,
		kMaxChats,
		ReadChat,
		[](QDataStream &stream, Chat &chat) { stream >> chat.keyHash; });
}

std::optional<std::vector<Record>> ReadHistory(const QByteArray &serialized) {
	return ReadList<Record>(
		serialized,
		kHistoryVersion,
		kMaxRecords,
		ReadRecord,
		[](QDataStream &stream, Record &) {
			auto mediaUnread = qint32();
			stream >> mediaUnread;
		});
}

} // namespace AyuFeatures::SecretChatsImport::Legacy
