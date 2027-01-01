// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Bush2021, 2027
#include "ayu/features/secret_chats_import/secret_chats_convert.h"

#include "secret_chats/secret_chats_encryption.h"
#include "secret_chats/secret_chats_rekey.h"
#include "secret_chats/secret_chats_tl_view.h"
#include "tests/test_named_checks.h"

namespace {

using namespace AyuFeatures::SecretChatsImport;
using namespace SecretChats;

// WHY: both were written by the serializer that this fork shipped in
// v7.6.0-r1, which is gone from the code, so they can't be generated here.
constexpr auto kChats = ""
	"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"
	"////";
constexpr auto kHistory = ""
	"AAAABQAAAAcAAAAAAAAAAQAAAAAAAABlAAAAAAAAAABlU/FkAAAAHmVT8YIAAAASAGIA"
	"bwBsAGQAIAB0AGUAeAB0AAAAFAAAAAEAAAAAAAAABAAAAAQAKgAqAAAAAAAAAAAAAAAA"
	"//////////8AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAACAAAAAAAAAGYAAAABAAAA"
	"AWVT8cgAAAAAAAAAAAAAAAoASABlAGwAbABv/////wAAAAAAAAABAAAAAP//////////"
	"AAAAAAAAAAAAAAAAAAAAAAAAAAEAAAAAAAAAAwAAAAAAAADJAAAAAQAAAAFlU/IsAAAA"
	"AAAAAAD//////////wAAAAAAAAAAAAAAAQAAAAI2MP////8AAAAAAAAAAAAAAAAAAAAA"
	"AAAAAAAAAAAAAAAEAAAAAAAAAGcAAAAAAAAAAWVT8jYAAAAAAAAAAP//////////AAAA"
	"AAAAAAAAAAAD//////////8AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAFAAAAAAAA"
	"AGgAAAAAAAAAAWVT8kAAAAAAAAAAAP//////////AAAAAAAAAAAAAAAC//////////8A"
	"AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAGAAAAAAAAAGkAAAAAAAAAAWVT8koAAAAA"
	"AAAAAAAAAAoAcABoAG8AdABv/////wAAAAAAAAAAAAAAAP////8AAABweI368QgBCA8W"
	"HSQrMgAAAAkAAAAJAAAAWgAAAFAAAADoAwAAIAUMExohKC82PURLUllgZ251fIOKkZif"
	"pq20u8LJ0NfeAAAAIAYNFBsiKTA3PkVMU1phaG92fYSLkpmgp661vMPK0djfAAAAAAAA"
	"AAAAAAEAAAAAAAADhP////////x8AAAAAAAAA/AAAAACAAAANwAAAAAAAAAAAAAAWAAA"
	"AAAAAAAAAAAACAAAAAAAAABqAAAAAQAAAAFlU/KQAAAAPAAAAAAAAAASAGIAbwBsAGQA"
	"IAB0AGUAeAB0AAAAFAAAAAEAAAAAAAAABAAAAAQAKgAqAAAAAAAAAAYAAAAA////////"
	"//8AAAAAAAAAAQAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAQAAAAA=";

constexpr auto kNow = TimeId(1700001000);

struct Sent {
	int layer = 0;
	int in = 0;
	int out = 0;
	SecretApi::MTPDecryptedMessage message;
};

[[nodiscard]] QVector<SecretApi::MTPMessageEntity> Entities(
		const EntitiesInText &entities,
		int32 layer) {
	auto result = QVector<SecretApi::MTPMessageEntity>();
	for (const auto &entity : entities) {
		if (entity.type() == EntityType::Bold) {
			result.push_back(SecretApi::MTP_messageEntityBold(
				MTP_int(entity.offset()),
				MTP_int(entity.length())));
		}
	}
	return result;
}

[[nodiscard]] std::vector<Legacy::Chat> Chats() {
	return Legacy::ReadChats(
		QByteArray::fromBase64(kChats)
	).value_or(std::vector<Legacy::Chat>());
}

[[nodiscard]] std::vector<Legacy::Record> History() {
	return Legacy::ReadHistory(
		QByteArray::fromBase64(kHistory)
	).value_or(std::vector<Legacy::Record>());
}

[[nodiscard]] Converted ConvertAt(int index) {
	const auto chats = Chats();
	return (int(chats.size()) > index)
		? Convert(
			chats[index],
			index ? std::vector<Legacy::Record>() : History(),
			Entities,
			kNow)
		: Converted();
}

[[nodiscard]] std::optional<Sent> Open(
		const ChatState &state,
		const QByteArray &key,
		const OutboxOp &op) {
	const auto opened = DecryptV2(
		bytes::make_span(key),
		bytes::make_span(op.wrapper).subspan(8),
		state.out);
	if (!opened) {
		return std::nullopt;
	}
	const auto primes = PrimesView(*opened);
	auto from = primes.data();
	auto layer = SecretApi::MTPDecryptedMessageLayer();
	if (!layer.read(from, primes.data() + primes.size())) {
		return std::nullopt;
	}
	const auto &data = layer.data();
	return Sent{
		data.vlayer().v,
		data.vin_seq_no().v,
		data.vout_seq_no().v,
		data.vmessage(),
	};
}

[[nodiscard]] QString Expect(bool condition, const char *what) {
	return condition ? QString() : QString::fromLatin1(what);
}

[[nodiscard]] QString ReadsOldFormat() {
	const auto chats = Chats();
	const auto history = History();
	const auto damaged = QByteArray::fromBase64(kChats).chopped(1);
	return Test::NamedChecks::FirstFailure({
		Expect(chats.size() == 3, "three chats"),
		Expect(history.size() == 7, "seven messages"),
		Expect(!Legacy::ReadChats(damaged), "a cut file is refused"),
		Expect(Legacy::ReadChats({})->empty(), "no file means no chats"),
	});
}

[[nodiscard]] QString KeepsState() {
	const auto converted = ConvertAt(0);
	const auto &state = converted.state;
	auto restored = DeserializeState(SerializeState(state));
	const auto keys = restored
		&& ApplyStateKeys(*restored, SerializeStateKeys(state));
	return Test::NamedChecks::FirstFailure({
		Expect(keys && HasRequiredKeyMaterial(*restored), "loads back"),
		Expect(state.state == State::Ready, "ready"),
		Expect(state.rawId == 1001 && state.out, "identity"),
		Expect(state.accessHash == uint64(-5001), "access hash"),
		Expect(state.inSeqNo == 5, "received count"),
		Expect(state.hisInSeqNo == 4, "acknowledged count"),
		Expect(state.outSeqNo == 11, "sent count with the queued messages"),
		Expect(state.myLayer == 0, "layer is announced again"),
		Expect(state.ttl == 60, "self-destruct timer"),
		Expect(state.keyHash.size() == kKeyHashSize, "key picture"),
		Expect(state.resendRequestedTill == 5, "requested gap"),
		Expect(state.inboxReadTillId == 1, "read mark"),
	});
}

[[nodiscard]] QString KeepsHistory() {
	const auto records = ConvertAt(0).records;
	if (records.size() != 8) {
		return u"%1 messages"_q.arg(records.size());
	}
	return Test::NamedChecks::FirstFailure({
		Expect(records[0].text == u"bold text"_q, "text"),
		Expect(!records[0].entitiesTl.isEmpty(), "formatting"),
		Expect(records[0].destroyAt == 1700000130, "deletion time"),
		Expect(records[1].replyToRandomId == 101, "reply"),
		Expect(records[1].silent && !records[1].unread, "sent silently"),
		Expect(records[2].ttlChange && records[2].ttl == 60, "timer change"),
		Expect(records[3].screenshot, "screenshot, no rejected file"),
		Expect(records[4].hasMedia && !records[4].fileMissing, "photo"),
		Expect(records[4].file.id == 900 && records[4].unread, "its file"),
		Expect(records[6].randomId == 202 && records[6].fileMissing,
			"photo on its way"),
		Expect(records[7].randomId == 203 && records[7].msgId == 10,
			"queued photo"),
	});
}

[[nodiscard]] QString KeepsOutbox() {
	const auto state = ConvertAt(0).state;
	const auto &list = state.outbox;
	if (list.size() != 7) {
		return u"%1 messages on their way"_q.arg(list.size());
	}
	for (auto i = 0; i != int(list.size()); ++i) {
		const auto &key = (i <= 4) ? state.oldKey : state.key;
		const auto sent = Open(state, key, list[i]);
		if (!sent) {
			return u"message %1 can't be decrypted"_q.arg(i);
		} else if (list[i].seq != 4 + i || sent->out != 2 * (4 + i) + 1) {
			return u"message %1 is out of order"_q.arg(i);
		} else if (sent->in != 2 * list[i].inSeqNo) {
			return u"message %1 acknowledges the wrong count"_q.arg(i);
		} else if (!DeserializeOutboxOp(SerializeOutboxOp(list[i]))) {
			return u"message %1 doesn't load back"_q.arg(i);
		}
	}
	return Test::NamedChecks::FirstFailure({
		Expect(list[0].sent && list[0].silent && list[0].msgId == 2, "text"),
		Expect(list[1].sent && list[1].service, "timer"),
		Expect(!list[2].sent && list[2].msgId == 9, "uploaded photo"),
		Expect(list[2].file.kind == OutboxFileKind::Uploaded
			&& list[2].file.id == uint64(-42)
			&& !list[2].file.big, "its upload"),
		Expect(!list[3].sent && list[3].service, "missing message"),
		Expect(!list[4].sent && list[4].service, "new key"),
		Expect(list[5].file.big && list[5].silent, "queued photo"),
		Expect(list[6].randomId == 106 && list[6].msgId == 8, "unsent text"),
	});
}

[[nodiscard]] QString FinishesRekey() {
	const auto state = ConvertAt(0).state;
	return Test::NamedChecks::FirstFailure({
		Expect(state.rekeyState == RekeyState::None, "exchange is over"),
		Expect(KeyFingerprint(bytes::make_span(state.key))
			== state.keyFingerprint, "new key"),
		Expect(state.oldKey.size() == kKeySize, "old key still decrypts"),
		Expect(state.keyOutCount == 2, "messages under the new key"),
		Expect(state.keyCreatedAt == kNow, "new key date"),
	});
}

[[nodiscard]] QString KeepsHeldMessages() {
	const auto state = ConvertAt(0).state;
	if (state.pendingInbound.size() != 1) {
		return u"%1 held messages"_q.arg(state.pendingInbound.size());
	}
	const auto &[seq, held] = *state.pendingInbound.begin();
	const auto asked = Open(state, state.oldKey, state.outbox[3]);
	const auto action = asked
		? &asked->message.c_decryptedMessageService().vaction()
		: nullptr;
	const auto resend = action
		&& (action->type() == SecretApi::mtpc_decryptedMessageActionResend)
		? &action->c_decryptedMessageActionResend()
		: nullptr;
	const auto primes = PrimesView(held.object);
	auto from = primes.data();
	auto message = SecretApi::MTPDecryptedMessage();
	return Test::NamedChecks::FirstFailure({
		Expect(seq == 6 && held.ack == 5, "its place"),
		Expect(message.read(from, primes.data() + primes.size()), "content"),
		Expect(resend
			&& resend->vstart_seq_no().v == 10
			&& resend->vend_seq_no().v == 10, "the gap is asked for again"),
	});
}

[[nodiscard]] QString FillsLostMessage() {
	auto chats = Chats();
	chats[0].unacked[1].layer.chop(4);
	const auto state = Convert(chats[0], History(), Entities, kNow).state;
	if (state.outbox.size() != 7) {
		return u"%1 messages on their way"_q.arg(state.outbox.size());
	}
	const auto &op = state.outbox[1];
	const auto sent = Open(state, state.oldKey, op);
	return Test::NamedChecks::FirstFailure({
		Expect(op.seq == 5 && op.sent && op.service, "its place"),
		Expect(op.inSeqNo >= state.outbox[0].inSeqNo
			&& op.inSeqNo <= state.outbox[2].inSeqNo, "its acknowledgement"),
		Expect(sent && sent->out == 11, "its number"),
		Expect(sent
			&& sent->message.c_decryptedMessageService().vaction().type()
				== SecretApi::mtpc_decryptedMessageActionNoop, "empty"),
	});
}

[[nodiscard]] QString KeepsDeliveredPhoto() {
	const auto chats = Chats();
	auto history = History();
	auto delivered = history.front();
	delivered.id = 9;
	delivered.randomId = 202;
	delivered.out = true;
	delivered.file = Legacy::EncryptedFile{
		.id = 901,
		.accessHash = 902,
		.size = 16,
		.dcId = 2,
	};
	history.push_back(delivered);
	const auto converted = Convert(chats[0], history, Entities, kNow);
	const auto &op = converted.state.outbox[2];
	return Test::NamedChecks::FirstFailure({
		Expect(op.randomId == 202 && op.msgId == 9, "its message"),
		Expect(op.sent, "not sent again"),
		Expect(op.file.kind == OutboxFileKind::Remote
			&& op.file.id == 901, "the file on the server"),
		Expect(converted.records.size() == 8, "no copy"),
	});
}

[[nodiscard]] QString AbortsUnfinishedRekey() {
	const auto state = ConvertAt(1).state;
	if (state.outbox.size() != 2) {
		return u"%1 messages on their way"_q.arg(state.outbox.size());
	}
	const auto sent = Open(state, state.key, state.outbox[1]);
	return Test::NamedChecks::FirstFailure({
		Expect(state.rawId == -1002 && !state.out, "identity"),
		Expect(state.rekeyState == RekeyState::None, "no exchange"),
		Expect(sent && sent->in == 5 && sent->out == 2, "its place"),
		Expect(sent
			&& sent->message.c_decryptedMessageService().vaction().type()
				== SecretApi::mtpc_decryptedMessageActionAbortKey, "abort"),
	});
}

[[nodiscard]] QString ClosesUnansweredChat() {
	const auto state = ConvertAt(2).state;
	return Test::NamedChecks::FirstFailure({
		Expect(state.state == State::Closed, "closed"),
		Expect(state.discardPending, "the other side is told"),
		Expect(HasRequiredKeyMaterial(state), "loads back"),
	});
}

} // namespace

int main() {
	return Test::NamedChecks::Run({
		{ "reads_old_format", ReadsOldFormat },
		{ "keeps_state", KeepsState },
		{ "keeps_history", KeepsHistory },
		{ "keeps_outbox", KeepsOutbox },
		{ "finishes_rekey", FinishesRekey },
		{ "keeps_held_messages", KeepsHeldMessages },
		{ "fills_lost_message", FillsLostMessage },
		{ "keeps_delivered_photo", KeepsDeliveredPhoto },
		{ "aborts_unfinished_rekey", AbortsUnfinishedRekey },
		{ "closes_unanswered_chat", ClosesUnansweredChat },
	});
}
