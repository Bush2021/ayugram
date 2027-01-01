// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Bush2021, 2027
#include "ayu/features/secret_chats/secret_chats_global_search.h"

#include "ayu/features/secret_chats/secret_chats_shared_media.h"
#include "base/random.h"
#include "data/data_secret_chat.h"
#include "main/main_session.h"
#include "secret_chats/secret_chats_chat.h"
#include "secret_chats/secret_chats_instance.h"
#include "storage/storage_account.h"

namespace SecretChats {
namespace {

constexpr auto kPerChatLimit = 50;

} // namespace

GlobalSearch::GlobalSearch(not_null<Main::Session*> session)
: _session(session)
, _owner(base::RandomValue<quint64>()) {
}

GlobalSearch::~GlobalSearch() {
	cancel();
}

void GlobalSearch::start(
		const QString &query,
		Fn<void(FoundMessages)> done) {
	cancel();
	_query = query;
	_done = std::move(done);
	for (const auto &chat : _session->secretChats().chats()) {
		_left.push_back(base::make_weak(chat));
	}
	if (!_left.empty()) {
		request();
	}
}

void GlobalSearch::cancel() {
	++_generation;
	_request.cancel();
	_done = nullptr;
	_found = {};
	if (!base::take(_query).isEmpty()) {
		release();
	}
	_left.clear();
}

void GlobalSearch::release() {
	_session->local().releaseSecretChatSearch(_owner);
	for (const auto &chat : _session->secretChats().chats()) {
		chat->wipeSearchCache(_owner);
	}
}

void GlobalSearch::request() {
	_request.submit(
		_session,
		[weak = base::make_weak(this)] { return SearchNext(weak); },
		_query.size() * sizeof(QChar));
}

Task<> GlobalSearch::SearchNext(base::weak_ptr<GlobalSearch> weak) {
	if (!weak || weak->_left.empty()) {
		co_return;
	}
	const auto generation = weak->_generation;
	const auto query = weak->_query;
	const auto chat = weak->_left.back();
	weak->_left.pop_back();
	if (chat) {
		const auto visible = chat->viewGuard();
		const auto valid = [=] {
			return weak && (weak->_generation == generation) && visible();
		};
		auto result = co_await chat->searchLocal(
			query,
			MsgId(),
			kPerChatLimit,
			weak->_owner);
		auto hold = (valid() && !result.ids.empty())
			? co_await chat->sharedMedia().hold(
				result.ids,
				valid)
			: nullptr;
		if (hold && valid()) {
			for (const auto id : result.ids) {
				weak->_found.ids.emplace_back(
					chat->peer()->id,
					MsgId(id));
			}
			weak->_found.holds.push_back(std::move(hold));
		}
	}
	if (!weak || weak->_generation != generation) {
		co_return;
	} else if (!weak->_left.empty()) {
		weak->request();
	} else if (const auto done = base::take(weak->_done)) {
		done(base::take(weak->_found));
	}
}

} // namespace SecretChats
