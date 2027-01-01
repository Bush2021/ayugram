// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Bush2021, 2027
#pragma once

#include "base/timer.h"
#include "base/weak_ptr.h"
#include "data/data_sparse_ids.h"
#include "secret_chats/secret_chats_task.h"
#include "secret_chats/secret_chats_view_request.h"
#include "storage/storage_shared_media.h"

namespace Main {
class Session;
} // namespace Main

namespace SecretChats {

class Chat;
struct HistoryRecord;

[[nodiscard]] Storage::SharedMediaTypesMask SharedMediaTypes(
	const HistoryRecord &record);

[[nodiscard]] rpl::producer<SparseIdsSlice> SharedMediaViewer(
	not_null<Main::Session*> session,
	Storage::SharedMediaKey key,
	int limitBefore,
	int limitAfter);

// WHY: the server keeps no index of a secret chat and the chat itself keeps
// only a window of its messages, so the lists are made from the database
// and their messages outlive the window while a list shows them.
class SharedMedia final : public base::has_weak_ptr {
public:
	explicit SharedMedia(not_null<Chat*> chat);

	[[nodiscard]] rpl::producer<SparseIdsSlice> viewer(
		Storage::SharedMediaType type,
		MsgId around,
		int limitBefore,
		int limitAfter);

	[[nodiscard]] Task<std::shared_ptr<void>> hold(
		std::vector<int64> ids,
		Fn<bool()> visible);

	void changed();
	[[nodiscard]] bool keep(int64 msgId);

private:
	struct Slice {
		std::vector<int64> ids;
		int skippedBefore = 0;
		int fullCount = 0;

		friend bool operator==(const Slice &, const Slice &) = default;
	};
	struct Viewer {
		Storage::SharedMediaType type = {};
		int64 around = 0;
		int before = 0;
		int after = 0;
		Fn<void(SparseIdsSlice)> send;
		std::vector<int64> requested;
		std::optional<Slice> sent;
	};
	enum class Step {
		Done,
		More,
		Failed,
	};

	void request();
	[[nodiscard]] Task<> refresh();
	[[nodiscard]] Task<Step> indexNext(Fn<bool()> visible);
	[[nodiscard]] Task<bool> dropMissing(Fn<bool()> visible);
	[[nodiscard]] Task<bool> update(uint64 viewerId, Fn<bool()> visible);
	[[nodiscard]] Task<bool> createItems(
		const std::vector<int64> &ids,
		Fn<bool()> visible);
	[[nodiscard]] Slice computeSlice(const Viewer &viewer) const;
	[[nodiscard]] bool dropWrong(const Viewer &viewer, const Slice &slice);
	[[nodiscard]] bool shown(int64 msgId) const;
	void removeExtraItems();

	const not_null<Chat*> _chat;
	base::flat_map<int64, Storage::SharedMediaTypesMask> _index;
	int64 _indexedTill = 0;
	bool _checkMissing = false;

	base::flat_map<uint64, Viewer> _viewers;
	uint64 _lastViewerId = 0;
	base::flat_map<uint64, std::vector<int64>> _holds;
	uint64 _lastHoldId = 0;
	base::flat_set<int64> _extraItems;

	ViewRequest _request;
	base::Timer _refreshTimer;
	rpl::lifetime _lifetime;

};

} // namespace SecretChats
