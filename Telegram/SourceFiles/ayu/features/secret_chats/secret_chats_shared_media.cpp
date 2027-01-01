// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Bush2021, 2027
#include "ayu/features/secret_chats/secret_chats_shared_media.h"

#include "base/unixtime.h"
#include "core/application.h"
#include "data/data_secret_chat.h"
#include "data/data_session.h"
#include "history/history.h"
#include "history/history_item.h"
#include "main/main_session.h"
#include "secret_chats/secret_chats_chat.h"
#include "secret_chats/secret_chats_chat_helpers.h"
#include "secret_chats/secret_chats_instance.h"
#include "secret_chats/secret_chats_lifetime.h"
#include "secret_chats/secret_chats_media_tl.h"
#include "storage/storage_account.h"

namespace SecretChats {
namespace {

using Type = Storage::SharedMediaType;
using Types = Storage::SharedMediaTypesMask;

constexpr auto kIndexPage = 256;
constexpr auto kCheckPage = 1024;
constexpr auto kRefreshDelay = crl::time(200);
constexpr auto kRetryDelay = crl::time(5000);

[[nodiscard]] Types DocumentTypes(const FileFields &fields) {
	auto animated = false;
	auto video = false;
	auto audio = false;
	for (const auto &attribute : fields.attributes) {
		auto result = std::optional<Types>();
		attribute.match([&](const MTPDdocumentAttributeSticker &) {
			result = Types();
		}, [&](const MTPDdocumentAttributeCustomEmoji &) {
			result = Types();
		}, [&](const MTPDdocumentAttributeAnimated &) {
			animated = true;
		}, [&](const MTPDdocumentAttributeVideo &data) {
			video = true;
			if (data.is_round_message()) {
				result = Types(Type::RoundFile).added(Type::RoundVoiceFile);
			}
		}, [&](const MTPDdocumentAttributeAudio &data) {
			audio = true;
			if (data.is_voice()) {
				result = Types(Type::VoiceFile).added(Type::RoundVoiceFile);
			}
		}, [](const auto &) {
		});
		if (result) {
			return *result;
		}
	}
	return (fields.mime == u"video/webm"_q && !video)
		? Types()
		: (animated && fields.mime == u"video/mp4"_q)
		? Types(Type::GIF)
		: animated
		? Types(Type::File)
		: video
		? Types(Type::Video).added(Type::PhotoVideo)
		: audio
		? Types(Type::MusicFile)
		: Types(Type::File);
}

[[nodiscard]] bool HasLinks(const EntitiesInText &entities) {
	return ranges::any_of(entities, [](const EntityInText &entity) {
		const auto type = entity.type();
		return (type == EntityType::Url)
			|| (type == EntityType::CustomUrl)
			|| (type == EntityType::Phone)
			|| (type == EntityType::BankCard)
			|| (type == EntityType::TonAddress)
			|| (type == EntityType::Email);
	});
}

} // namespace

Types SharedMediaTypes(const HistoryRecord &record) {
	if (record.mediaTl.isEmpty()
		|| CountdownOnOpen(record.mediaTl, record.ttl)) {
		return {};
	}
	const auto media = ParseMedia(record.mediaTl);
	const auto fields = media ? ReadFileFields(*media) : std::nullopt;
	return !fields
		? Types()
		: fields->photo
		? Types(Type::Photo).added(Type::PhotoVideo)
		: DocumentTypes(*fields);
}

rpl::producer<SparseIdsSlice> SharedMediaViewer(
		not_null<Main::Session*> session,
		Storage::SharedMediaKey key,
		int limitBefore,
		int limitAfter) {
	const auto peer = session->data().peer(key.peerId)->asSecretChat();
	const auto chat = peer
		? session->secretChats().chatByRawId(peer->rawId())
		: nullptr;
	return chat
		? chat->sharedMedia().viewer(
			key.type,
			key.messageId,
			limitBefore,
			limitAfter)
		: rpl::single(SparseIdsSlice({}, 0, 0, 0)) | rpl::type_erased;
}

SharedMedia::SharedMedia(not_null<Chat*> chat)
: _chat(chat)
, _refreshTimer([=] { request(); }) {
	Core::App().passcodeLockChanges(
	) | rpl::filter([=](bool locked) {
		return !locked && !_viewers.empty();
	}) | rpl::on_next([=] {
		request();
	}, _lifetime);
}

rpl::producer<SparseIdsSlice> SharedMedia::viewer(
		Type type,
		MsgId around,
		int limitBefore,
		int limitAfter) {
	return [=, weak = base::make_weak(this)](auto consumer) {
		auto lifetime = rpl::lifetime();
		if (!weak) {
			return lifetime;
		}
		const auto id = ++_lastViewerId;
		_viewers.emplace(id, Viewer{
			.type = type,
			.around = around.bare,
			.before = limitBefore,
			.after = limitAfter,
			.send = [=](SparseIdsSlice slice) {
				consumer.put_next(std::move(slice));
			},
		});
		request();
		lifetime.add([=] {
			if (weak) {
				_viewers.remove(id);
				if (!_extraItems.empty()) {
					request();
				}
			}
		});
		return lifetime;
	};
}

Task<std::shared_ptr<void>> SharedMedia::hold(
		std::vector<int64> ids,
		Fn<bool()> visible) {
	const auto weak = base::make_weak(this);
	const auto id = ++_lastHoldId;
	_holds.emplace(id, ids);
	const auto result = std::make_shared<rpl::lifetime>([=] {
		if (weak && weak->_holds.remove(id) && !weak->_extraItems.empty()) {
			weak->request();
		}
	});
	if (!co_await createItems(ids, visible)) {
		co_return nullptr;
	}
	co_return result;
}

void SharedMedia::changed() {
	_checkMissing = true;
	if (!_viewers.empty() && !_refreshTimer.isActive()) {
		_refreshTimer.callOnce(kRefreshDelay);
	}
}

bool SharedMedia::shown(int64 msgId) const {
	for (const auto &[id, ids] : _holds) {
		if (ranges::contains(ids, msgId)) {
			return true;
		}
	}
	return ranges::any_of(_viewers, [&](const auto &pair) {
		const auto &viewer = pair.second;
		return ranges::contains(viewer.requested, msgId)
			|| (viewer.sent && ranges::contains(viewer.sent->ids, msgId));
	});
}

bool SharedMedia::keep(int64 msgId) {
	if (!shown(msgId)) {
		return false;
	}
	_extraItems.emplace(msgId);
	return true;
}

void SharedMedia::request() {
	_request.submit(&_chat->session(), [=] { return refresh(); });
}

Task<> SharedMedia::refresh() {
	const auto visible = _chat->viewGuard();
	if (!_viewers.empty() && visible()) {
		const auto retry = [&] {
			if (visible()) {
				_refreshTimer.callOnce(kRetryDelay);
			}
		};
		const auto step = co_await indexNext(visible);
		if (step == Step::More) {
			request();
			co_return;
		} else if (step == Step::Failed || !co_await dropMissing(visible)) {
			retry();
			co_return;
		}
		auto ids = std::vector<uint64>();
		for (const auto &[id, viewer] : _viewers) {
			ids.push_back(id);
		}
		for (const auto id : ids) {
			if (!co_await update(id, visible)) {
				retry();
				co_return;
			}
		}
	}
	removeExtraItems();
}

Task<SharedMedia::Step> SharedMedia::indexNext(Fn<bool()> visible) {
	auto heads = co_await _chat->queryHeads({
		.first = _indexedTill + 1,
		.limit = kIndexPage,
	});
	if (!heads || !visible()) {
		co_return Step::Failed;
	} else if (heads->empty()) {
		co_return Step::Done;
	}
	const auto wipe = gsl::finally([&] {
		for (auto &head : *heads) {
			WipeRecord(head);
		}
	});
	if (!co_await _chat->loadWindowPayloads(*heads) || !visible()) {
		co_return Step::Failed;
	}
	for (const auto &head : *heads) {
		if (!head.payloadLoaded || head.payloadUnreadable) {
			continue;
		}
		auto types = SharedMediaTypes(head);
		if (HasLinks(ChatHelpers::RecordEntities(
				&_chat->session(),
				head,
				head.text))) {
			types.set(Type::Link);
		}
		if (types) {
			_index[head.msgId] = types;
		}
	}
	_indexedTill = heads->back().msgId;
	co_return (int(heads->size()) < kIndexPage) ? Step::Done : Step::More;
}

Task<bool> SharedMedia::dropMissing(Fn<bool()> visible) {
	if (!_checkMissing) {
		co_return true;
	}
	_checkMissing = false;
	auto ids = std::vector<qint64>();
	for (const auto &[id, types] : _index) {
		ids.push_back(id);
	}
	for (auto from = 0; from < int(ids.size()); from += kCheckPage) {
		const auto till = std::min(from + kCheckPage, int(ids.size()));
		const auto heads = co_await _chat->queryHeads({
			.messageIds = { ids.begin() + from, ids.begin() + till },
			.limit = till - from,
		});
		if (!heads || !visible()) {
			_checkMissing = true;
			co_return false;
		}
		auto left = base::flat_set<int64>();
		for (const auto &head : *heads) {
			left.emplace(head.msgId);
		}
		for (auto i = from; i != till; ++i) {
			if (!left.contains(ids[i])) {
				_index.remove(ids[i]);
			}
		}
	}
	co_return true;
}

Task<bool> SharedMedia::update(uint64 viewerId, Fn<bool()> visible) {
	while (true) {
		auto i = _viewers.find(viewerId);
		if (i == end(_viewers)) {
			co_return true;
		}
		const auto slice = computeSlice(i->second);
		i->second.requested = slice.ids;
		if (!co_await createItems(slice.ids, visible)) {
			co_return false;
		}
		i = _viewers.find(viewerId);
		if (i == end(_viewers)) {
			co_return true;
		} else if (dropWrong(i->second, slice)) {
			continue;
		} else if (i->second.sent == slice) {
			co_return true;
		}
		i->second.sent = slice;
		const auto send = i->second.send;
		const auto size = int(slice.ids.size());
		auto ids = base::flat_set<MsgId>();
		for (const auto id : slice.ids) {
			ids.emplace(id);
		}
		send(SparseIdsSlice(
			std::move(ids),
			slice.fullCount,
			slice.skippedBefore,
			slice.fullCount - slice.skippedBefore - size));
		co_return visible();
	}
}

Task<bool> SharedMedia::createItems(
		const std::vector<int64> &ids,
		Fn<bool()> visible) {
	auto &data = _chat->session().data();
	const auto peerId = _chat->peer()->id;
	auto missing = std::vector<qint64>();
	for (const auto id : ids) {
		if (!data.message(peerId, MsgId(id))) {
			missing.push_back(id);
		}
	}
	for (auto from = 0; from < int(missing.size()); from += kIndexPage) {
		const auto till = std::min(from + kIndexPage, int(missing.size()));
		auto heads = co_await _chat->queryHeads({
			.messageIds = { missing.begin() + from, missing.begin() + till },
			.limit = till - from,
		});
		if (!heads || !visible()) {
			co_return false;
		}
		const auto wipe = gsl::finally([&] {
			for (auto &head : *heads) {
				WipeRecord(head);
			}
		});
		if (!co_await _chat->loadWindowPayloads(*heads) || !visible()) {
			co_return false;
		}
		const auto now = base::unixtime::now();
		for (const auto &head : *heads) {
			if (!head.payloadLoaded
				|| head.payloadUnreadable
				|| _chat->hidden(head.msgId)
				|| ExpiredAt(head.destroyAt, now)
				|| data.message(peerId, MsgId(head.msgId))) {
				continue;
			}
			auto &record = _chat->_history[_chat->cacheHead(head)];
			if (!record.payloadLoaded) {
				record = head;
			}
			if (_chat->createMaterializedItem(record)) {
				_extraItems.emplace(head.msgId);
			}
		}
	}
	co_return true;
}

SharedMedia::Slice SharedMedia::computeSlice(const Viewer &viewer) const {
	auto all = std::vector<int64>();
	for (const auto &[id, types] : _index) {
		if (types.test(viewer.type) && !_chat->hidden(id)) {
			all.push_back(id);
		}
	}
	const auto count = int(all.size());
	if (!viewer.around) {
		return { .fullCount = count };
	}
	const auto around = int(ranges::lower_bound(all, viewer.around)
		- begin(all));
	const auto from = std::max(around - viewer.before, 0);
	const auto till = std::min(around + viewer.after + 1, count);
	return {
		.ids = { begin(all) + from, begin(all) + till },
		.skippedBefore = from,
		.fullCount = count,
	};
}

bool SharedMedia::dropWrong(const Viewer &viewer, const Slice &slice) {
	auto result = false;
	for (const auto id : slice.ids) {
		const auto item = _chat->session().data().message(
			_chat->peer()->id,
			MsgId(id));
		const auto types = item ? item->sharedMediaTypes() : Types();
		if (!types.test(viewer.type)) {
			_index[id] = types;
			result = true;
		}
	}
	return result;
}

void SharedMedia::removeExtraItems() {
	const auto waiting = ranges::any_of(_viewers, [](const auto &pair) {
		return !pair.second.sent;
	});
	if (_extraItems.empty() || waiting) {
		return;
	}
	const auto wasDematerializing = _chat->_dematerializing;
	const auto wasReplacing = _chat->_replacingHistoryWindow;
	_chat->_dematerializing = _chat->_replacingHistoryWindow = true;
	const auto restore = gsl::finally([&] {
		_chat->_dematerializing = wasDematerializing;
		_chat->_replacingHistoryWindow = wasReplacing;
	});
	for (const auto id : base::take(_extraItems)) {
		if (shown(id)) {
			_extraItems.emplace(id);
			continue;
		}
		const auto item = _chat->session().data().message(
			_chat->peer()->id,
			MsgId(id));
		if (item) {
			if (item->mainView()
				|| item->isSending()
				|| _chat->history()->lastMessage() == item) {
				continue;
			}
			item->destroy();
		}
		const auto index = _chat->recordIndexByMsgId(MsgId(id));
		if (index < int(_chat->_history.size())
			&& _chat->_history[index].msgId == id) {
			auto &record = _chat->_history[index];
			_chat->_randomIdToMsgId.remove(record.randomId);
			WipeRecord(record);
			_chat->eraseRecordAt(index);
			_chat->_evictValid = false;
		}
	}
}

} // namespace SecretChats
