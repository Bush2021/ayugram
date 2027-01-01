// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Bush2021, 2027
#include "ayu/features/secret_chats_import/secret_chats_convert.h"

#include "base/debug_log.h"
#include "base/random.h"
#include "secret_chats/secret_chats_encryption.h"
#include "secret_chats/secret_chats_media_tl.h"
#include "secret_chats/secret_chats_outbox.h"
#include "secret_chats/secret_chats_rekey.h"
#include "secret_chats/secret_chats_resend.h"
#include "secret_chats/secret_chats_tl_view.h"

namespace AyuFeatures::SecretChatsImport {
namespace {

using namespace SecretChats;

constexpr auto kMinLayer = 73;

template <typename Type>
[[nodiscard]] std::optional<Type> Parse(const QByteArray &serialized) {
	if (serialized.isEmpty() || (serialized.size() % sizeof(mtpPrime))) {
		return std::nullopt;
	}
	const auto primes = PrimesView(serialized);
	auto from = primes.data();
	const auto end = from + primes.size();
	auto result = Type();
	if (!result.read(from, end) || from != end) {
		return std::nullopt;
	}
	return result;
}

template <typename Type>
[[nodiscard]] QByteArray Serialize(const Type &value) {
	auto buffer = mtpBuffer();
	value.write(buffer);
	return QByteArray(
		reinterpret_cast<const char*>(buffer.constData()),
		buffer.size() * sizeof(mtpPrime));
}

[[nodiscard]] QByteArray SerializeEntities(
		const QVector<SecretApi::MTPMessageEntity> &entities) {
	return entities.isEmpty()
		? QByteArray()
		: Serialize(MTP_vector<SecretApi::MTPMessageEntity>(entities));
}

[[nodiscard]] const SecretApi::MTPDecryptedMessageAction *ServiceAction(
		const SecretApi::MTPDecryptedMessage &message) {
	return message.match([](
			const SecretApi::MTPDdecryptedMessageService &data) {
		return &data.vaction();
	}, [](const SecretApi::MTPDdecryptedMessageService8 &data) {
		return &data.vaction();
	}, [](const auto &) {
		return (const SecretApi::MTPDecryptedMessageAction*)(nullptr);
	});
}

[[nodiscard]] bool IsSilent(const SecretApi::MTPDecryptedMessage &message) {
	return message.match([](const SecretApi::MTPDdecryptedMessage &data) {
		return data.is_silent();
	}, [](const auto &) {
		return false;
	});
}

[[nodiscard]] EnvelopeFile ConvertFile(
		const std::optional<Legacy::EncryptedFile> &file) {
	return !file ? EnvelopeFile() : EnvelopeFile{
		.id = uint64(file->id),
		.accessHash = uint64(file->accessHash),
		.size = file->size,
		.dcId = file->dcId,
		.fingerprint = file->keyFingerprint,
	};
}

[[nodiscard]] OutboxFile ConvertFile(const Legacy::OutgoingFile &file) {
	const auto remote = (file.kind == Legacy::OutgoingFileKind::Existing);
	return {
		.kind = remote ? OutboxFileKind::Remote : OutboxFileKind::Uploaded,
		.id = uint64(file.id),
		.accessHash = uint64(file.accessHash),
		.parts = file.parts,
		.fingerprint = file.fingerprint,
		.big = (file.kind == Legacy::OutgoingFileKind::BigUploaded),
	};
}

class Converter final {
public:
	Converter(
		const Legacy::Chat &chat,
		const std::vector<Legacy::Record> &history,
		const SecretEntities &entities,
		TimeId now);

	[[nodiscard]] Converted convert();

private:
	void fillChat();
	void fillHistory();
	void fillReadState();
	void fillRekey();
	void fillSent();
	void fillHeld();
	void queueLost(const Legacy::UnackedMessage &message);
	void requestMissing();
	void queueServices();
	void queueFiles();
	void queueTexts();

	[[nodiscard]] HistoryRecord convert(const Legacy::Record &record) const;
	[[nodiscard]] uint64 randomIdOf(int64 recordId) const;
	[[nodiscard]] int64 addPending(const QByteArray &record);
	void queue(
		const SecretApi::MTPDecryptedMessage &message,
		OutboxOp &&op);

	const Legacy::Chat &_chat;
	const std::vector<Legacy::Record> &_history;
	const SecretEntities &_entities;
	const TimeId _now = 0;

	base::flat_map<int64, uint64> _randomIds;
	ChatState _state;
	std::vector<HistoryRecord> _records;

};

Converter::Converter(
	const Legacy::Chat &chat,
	const std::vector<Legacy::Record> &history,
	const SecretEntities &entities,
	TimeId now)
: _chat(chat)
, _history(history)
, _entities(entities)
, _now(now) {
	for (const auto &record : _history) {
		_randomIds.emplace(record.id, record.randomId);
	}
}

Converted Converter::convert() {
	fillChat();
	fillHistory();
	fillReadState();
	if (_state.state == State::Ready) {
		fillRekey();
		fillSent();
		fillHeld();
		requestMissing();
		queueServices();
		queueFiles();
		queueTexts();
	}
	return { std::move(_state), std::move(_records) };
}

void Converter::fillChat() {
	const auto ready = (_chat.stage == Legacy::ChatStage::Ready)
		&& (_chat.key.size() == kKeySize)
		&& (KeyFingerprint(bytes::make_span(_chat.key))
			== uint64(_chat.keyFingerprint));
	_state.rawId = _chat.chatId;
	_state.accessHash = uint64(_chat.accessHash);
	_state.userId = _chat.userId;
	_state.state = ready ? State::Ready : State::Closed;
	_state.discardPending = !ready
		&& (_chat.stage != Legacy::ChatStage::Closed);
	_state.out = _chat.creator;
	_state.date = _chat.date;
	_state.hisLayer = _chat.layerHis;
	_state.ttl = _chat.ttl;
	_state.inSeqNo = _chat.inCount;
	_state.outSeqNo = _chat.outCount;
	_state.hisInSeqNo = _chat.hisInSeqNo / 2;
	_state.mtprotoV2Watermark = 0; // the old code never took 1.0 messages
	_state.resendRequestedTill = _chat.resendRequestedUpTo - 1;
	if (_chat.keyHash.size() == kKeyHashSize) {
		_state.keyHash = _chat.keyHash;
	}
	if (ready) {
		_state.key = _chat.key;
		_state.keyFingerprint = uint64(_chat.keyFingerprint);
		_state.keyCreatedAt = _chat.keySetDate;
		_state.keyOutCount = _chat.messagesSinceKey;
		if (_state.keyHash.isEmpty()) {
			_state.keyHash = KeyVisualizationHash(
				bytes::make_span(_state.key));
		}
	}
}

uint64 Converter::randomIdOf(int64 recordId) const {
	const auto i = _randomIds.find(recordId);
	return (i != end(_randomIds)) ? i->second : 0;
}

HistoryRecord Converter::convert(const Legacy::Record &record) const {
	const auto ttlChange = (record.service == Legacy::ServiceKind::SetTtl);
	auto result = HistoryRecord{
		.msgId = record.id,
		.randomId = record.randomId,
		.out = record.out,
		.unread = record.unread && !record.out,
		.silent = record.silent,
		.ttlChange = ttlChange,
		.screenshot = (record.service == Legacy::ServiceKind::Screenshot),
		.ttl = ttlChange ? record.serviceTtl : record.ttl,
		.destroyAt = record.destroyAt,
		.date = record.date,
		.text = record.text.text,
		.entitiesTl = SerializeEntities(_entities(
			record.text.entities,
			SecretApi::details::kCurrentLayer)),
		.mediaTl = record.media,
		.file = ConvertFile(record.file),
		.groupedId = record.groupedId,
		.replyToRandomId = randomIdOf(record.replyToLocalId),
	};
	RefreshMediaFlags(result);
	return result;
}

void Converter::fillHistory() {
	auto used = base::flat_set<int64>();
	_state.lastMsgId = _chat.nextMsgId - 1;
	_records.reserve(_history.size());
	for (const auto &record : _history) {
		if (record.id <= 0
			|| record.service == Legacy::ServiceKind::FileRejected
			|| !used.emplace(record.id).second) {
			continue;
		}
		_state.lastMsgId = std::max(_state.lastMsgId, record.id);
		_records.push_back(convert(record));
	}
	ranges::sort(_records, ranges::less(), &HistoryRecord::msgId);
}

void Converter::fillReadState() {
	auto sorted = std::vector<const Legacy::Record*>();
	sorted.reserve(_history.size());
	for (const auto &record : _history) {
		sorted.push_back(&record);
	}
	ranges::sort(sorted, ranges::less(), &Legacy::Record::id);
	const auto readTill = [&](bool out) {
		auto result = int64();
		for (const auto record : sorted) {
			if (record->out != out) {
				continue;
			} else if (record->unread) {
				break;
			}
			result = record->id;
		}
		return result;
	};
	_state.inboxReadTillId = readTill(false);
	_state.inboxReadKnown = true;
	_state.outboxReadTillId = readTill(true);
}

void Converter::fillRekey() {
	if (_chat.rekeyOtherKey.size() != kKeySize) {
		return;
	} else if (_chat.rekeyStage == Legacy::RekeyStage::None) {
		_state.oldKey = _chat.rekeyOtherKey;
		_state.oldKeyFingerprint = uint64(_chat.rekeyOtherFingerprint);
	} else if (_chat.rekeyStage == Legacy::RekeyStage::Accepted) {
		_state.rekeyState = RekeyState::Accepted;
		_state.rekeyExchangeId = _chat.rekeyExchangeId;
		_state.rekeyKey = _chat.rekeyOtherKey;
		_state.rekeyKeyFingerprint = uint64(_chat.rekeyOtherFingerprint);
	}
}

int64 Converter::addPending(const QByteArray &serialized) {
	auto records = Legacy::ReadHistory(serialized);
	if (!records || records->size() != 1) {
		return 0;
	}
	auto &record = records->front();
	const auto i = ranges::find(
		_records,
		record.randomId,
		&HistoryRecord::randomId);
	if (i != end(_records)) {
		Legacy::Wipe(record);
		return i->msgId;
	}
	record.id = ++_state.lastMsgId;
	_records.push_back(convert(record));
	Legacy::Wipe(record);
	return _state.lastMsgId;
}

void Converter::fillSent() {
	for (const auto &message : _chat.unacked) {
		const auto seq = message.outSeqNo / 2;
		const auto layer = Parse<SecretApi::MTPDecryptedMessageLayer>(
			message.layer);
		if (!layer) {
			LOG(("Secret Import Error: chat %1 lost sent message %2."
				).arg(_state.rawId
				).arg(seq));
			queueLost(message);
			continue;
		}
		const auto &data = layer->data();
		const auto record = ranges::find(
			_records,
			message.randomId,
			&HistoryRecord::randomId);
		const auto known = (record != end(_records));
		const auto uploaded = known && record->file.valid();
		const auto waiting = !uploaded && !message.pendingRecord.isEmpty();
		auto op = OutboxOp{
			.seq = seq,
			.randomId = message.randomId,
			.msgId = (waiting
				? addPending(message.pendingRecord)
				: known
				? record->msgId
				: 0),
			.service = (ServiceAction(data.vmessage()) != nullptr),
			.silent = IsSilent(data.vmessage()),
			.sent = !waiting,
			.wrapper = Encrypt(
				bytes::make_span(_state.key),
				_state.keyFingerprint,
				bytes::make_span(message.layer),
				_state.out),
			.inSeqNo = data.vin_seq_no().v / 2,
		};
		if (uploaded) {
			op.file = {
				.kind = OutboxFileKind::Remote,
				.id = record->file.id,
				.accessHash = record->file.accessHash,
			};
		} else if (message.file) {
			op.file = ConvertFile(*message.file);
		}
		_state.outbox.push_back(std::move(op));
	}
}

void Converter::queueLost(const Legacy::UnackedMessage &message) {
	// The peer asks for it by number and closes the chat on a hole.
	auto inSeqNo = _chat.inCount;
	for (const auto &next : _chat.unacked) {
		if (next.outSeqNo <= message.outSeqNo) {
			continue;
		} else if (const auto layer
				= Parse<SecretApi::MTPDecryptedMessageLayer>(next.layer)) {
			inSeqNo = layer->data().vin_seq_no().v / 2;
			break;
		}
	}
	auto op = Outbox::Replacement(_state, {
		.seq = message.outSeqNo / 2,
		.randomId = message.randomId,
		.sent = message.pendingRecord.isEmpty(),
		.inSeqNo = inSeqNo,
	});
	if (op && !op->wrapper.isEmpty()) {
		_state.outbox.push_back(std::move(*op));
	}
}

void Converter::fillHeld() {
	for (const auto &message : _chat.held) {
		const auto seq = message.outSeqNo / 2;
		const auto layer = Parse<SecretApi::MTPDecryptedMessageLayer>(
			message.layer);
		if (!layer || seq <= _state.inSeqNo) {
			continue;
		} else if (_state.pendingInbound.size() == kMaxPendingInbound) {
			break;
		}
		const auto &data = layer->data();
		_state.pendingInbound.emplace(seq, PendingInbound{
			.object = Serialize(data.vmessage()),
			.date = message.date,
			.seq = seq,
			.ack = data.vin_seq_no().v / 2,
			.file = ConvertFile(message.file),
			.layer = data.vlayer().v,
		});
	}
}

void Converter::queue(
		const SecretApi::MTPDecryptedMessage &message,
		OutboxOp &&op) {
	op.seq = _state.outSeqNo;
	op.wrapper = ChatHelpers::BuildWrapper(_state, message);
	Outbox::Enqueue(_state, std::move(op));
}

void Converter::requestMissing() {
	using namespace SecretApi;

	if (_state.pendingInbound.empty()) {
		return;
	}
	// The old request may have never left this device.
	_state.resendRequestedTill = -1;
	for (const auto &[seq, message] : _state.pendingInbound) {
		const auto range = Resend::Missing(_state, seq);
		if (!range) {
			continue;
		}
		const auto wire = Resend::ToWire(_state, *range);
		const auto randomId = base::RandomValue<uint64>();
		_state.resendRequestedTill = range->last;
		queue(
			MTP_decryptedMessageService(
				MTP_long(randomId),
				MTP_decryptedMessageActionResend(
					MTP_int(wire.first),
					MTP_int(wire.last))),
			{ .randomId = randomId, .service = true });
	}
}

void Converter::queueServices() {
	using namespace SecretApi;

	const auto exchangeId = _chat.rekeyExchangeId;
	auto requested = (_chat.rekeyStage == Legacy::RekeyStage::Requested);
	for (const auto &service : _chat.services) {
		const auto message = Parse<MTPDecryptedMessage>(service.message);
		const auto action = message ? ServiceAction(*message) : nullptr;
		if (!action) {
			continue;
		}
		const auto type = action->type();
		if (requested && type == mtpc_decryptedMessageActionRequestKey) {
			requested = false;
			continue;
		} else if (type == mtpc_decryptedMessageActionResend) {
			continue;
		}
		queue(*message, { .randomId = service.randomId, .service = true });
		if (type == mtpc_decryptedMessageActionCommitKey
			&& _state.rekeyState == RekeyState::Accepted
			&& (action->c_decryptedMessageActionCommitKey(
				).vexchange_id().v == exchangeId)) {
			Rekey::Adopt(_state, _now);
		}
	}
	if (requested) {
		// WHY: the peer may have answered already, but the prime that the
		// exchange used was never stored, so it can't be finished.
		const auto randomId = base::RandomValue<uint64>();
		queue(
			MTP_decryptedMessageService(
				MTP_long(randomId),
				MTP_decryptedMessageActionAbortKey(MTP_long(exchangeId))),
			{ .randomId = randomId, .service = true });
	}
}

void Converter::queueFiles() {
	for (const auto &queued : _chat.queuedFiles) {
		const auto message = Parse<SecretApi::MTPDecryptedMessage>(
			queued.message);
		const auto msgId = message ? addPending(queued.record) : 0;
		if (!msgId) {
			continue;
		}
		queue(*message, {
			.randomId = queued.randomId,
			.msgId = msgId,
			.silent = queued.silent,
			.file = ConvertFile(queued.file),
		});
	}
}

void Converter::queueTexts() {
	using namespace SecretApi;

	for (const auto &record : _history) {
		const auto sent = ranges::contains(
			_state.outbox,
			record.randomId,
			&OutboxOp::randomId);
		if (!record.unsent || sent) {
			continue;
		}
		const auto media = ParseMedia(record.media);
		const auto entities = _entities(
			record.text.entities,
			std::max(_state.hisLayer, kMinLayer));
		const auto replyTo = randomIdOf(record.replyToLocalId);
		using Flag = MTPDdecryptedMessage::Flag;
		queue(
			MTP_decryptedMessage(
				MTP_flags(Flag()
					| (record.silent ? Flag::f_silent : Flag())
					| (media ? Flag::f_media : Flag())
					| (entities.isEmpty() ? Flag() : Flag::f_entities)
					| (replyTo ? Flag::f_reply_to_random_id : Flag())
					| (record.groupedId ? Flag::f_grouped_id : Flag())),
				MTP_long(record.randomId),
				MTP_int(record.ttl),
				MTP_string(record.text.text),
				media.value_or(MTPDecryptedMessageMedia()),
				MTP_vector<SecretApi::MTPMessageEntity>(entities),
				MTPstring(), // via_bot_name
				MTP_long(replyTo),
				MTP_long(record.groupedId)),
			{
				.randomId = record.randomId,
				.msgId = record.id,
				.silent = record.silent,
			});
	}
}

} // namespace

Converted Convert(
		const Legacy::Chat &chat,
		const std::vector<Legacy::Record> &history,
		const SecretEntities &entities,
		TimeId now) {
	return Converter(chat, history, entities, now).convert();
}

} // namespace AyuFeatures::SecretChatsImport
