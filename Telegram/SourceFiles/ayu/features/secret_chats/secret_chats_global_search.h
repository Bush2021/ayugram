// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Bush2021, 2027
#pragma once

#include "base/weak_ptr.h"
#include "secret_chats/secret_chats_task.h"
#include "secret_chats/secret_chats_view_request.h"

namespace Main {
class Session;
} // namespace Main

namespace SecretChats {

class Chat;

struct FoundMessages {
	std::vector<FullMsgId> ids;
	std::vector<std::shared_ptr<void>> holds; // keep the messages loaded
};

class GlobalSearch final : public base::has_weak_ptr {
public:
	explicit GlobalSearch(not_null<Main::Session*> session);
	~GlobalSearch();

	void start(const QString &query, Fn<void(FoundMessages)> done);
	void cancel();

private:
	void request();
	[[nodiscard]] static Task<> SearchNext(base::weak_ptr<GlobalSearch> weak);
	void release();

	const not_null<Main::Session*> _session;
	const quint64 _owner = 0;
	QString _query;
	Fn<void(FoundMessages)> _done;
	std::vector<base::weak_ptr<Chat>> _left;
	FoundMessages _found;
	uint64 _generation = 0;
	ViewRequest _request;

};

} // namespace SecretChats
