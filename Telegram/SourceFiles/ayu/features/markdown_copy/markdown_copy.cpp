// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Bush2021, 2026
#include "ayu/features/markdown_copy/markdown_copy.h"

#include "api/api_transcribes.h"
#include "ayu/features/markdown_copy/markdown_text.h"
#include "data/data_forum_topic.h"
#include "data/data_groups.h"
#include "data/data_messages.h"
#include "data/data_session.h"
#include "history/history.h"
#include "history/history_item.h"
#include "history/history_item_text.h"
#include "iv/markdown/iv_markdown_prepare.h"
#include "iv/markdown/iv_markdown_prepare_serialize.h"
#include "lang/lang_keys.h"

#include <QtCore/QRegularExpression>

namespace AyuFeatures::MarkdownCopy {
namespace {

using Block = Iv::RichPage::Block;
using Kind = Iv::RichPage::BlockKind;

[[nodiscard]] QString ResolveLink(const QString &data) {
	const auto decoded = Iv::DecodeRichPageLinkUrl(data);
	const auto url = decoded ? decoded->url : data;
	if (url.isEmpty()
		|| url.startsWith('#')
		|| url.startsWith(u"internal:"_q)) {
		return QString();
	}
	static const auto kScheme = QRegularExpression(
		u"^(tel:|[a-zA-Z][a-zA-Z0-9+.\\-]*:(?![0-9]))"_q);
	return kScheme.match(url).hasMatch() ? url : (u"http://"_q + url);
}

[[nodiscard]] std::optional<InlineObject> ResolveObject(const QString &data) {
	using namespace Iv::Markdown;

	const auto object = ParseInlineTextObjectEntity(data);
	if (!object) {
		return std::nullopt;
	}
	return v::match(object->data, [](const InlineTextObjectFormulaData &data) {
		return InlineObject{
			.text = (data.copySource.isEmpty()
				? InlineFormulaCopySource(data.trimmedTex)
				: data.copySource),
			.formula = true,
		};
	}, [](const InlineTextObjectIvImageData &data) {
		return InlineObject{ data.replacementText };
	}, [](const InlineTextObjectButtonData &data) {
		return InlineObject{ data.label.text };
	});
}

[[nodiscard]] QString MediaLabel(const Block &block) {
	const auto label = [&] {
		switch (block.kind) {
		case Kind::Photo: return tr::lng_in_dlg_photo(tr::now);
		case Kind::Video: return tr::lng_in_dlg_video(tr::now);
		case Kind::GroupedMedia: return tr::lng_in_dlg_album(tr::now);
		case Kind::Map: return tr::lng_maps_point(tr::now);
		default: break;
		}
		return !block.audioTitle.isEmpty()
			? block.audioTitle
			: !block.fileName.isEmpty()
			? block.fileName
			: tr::lng_in_dlg_file(tr::now);
	}();
	return u"[ %1 ]"_q.arg(label);
}

[[nodiscard]] const Resolver &AppResolver() {
	static const auto result = Resolver{
		.link = ResolveLink,
		.object = ResolveObject,
		.media = MediaLabel,
	};
	return result;
}

[[nodiscard]] Iv::RichPageBlocksSlice ShownBlocks(
		not_null<HistoryItem*> item) {
	const auto &summary = item->summaryEntry();
	const auto page = item->translatedRichPage();
	return (page
		&& item->computeUnavailableReason().isEmpty()
		&& (!summary.shown || summary.result.empty()))
		? Iv::RichPageBlocksSlice{ .blocks = page->blocks, .rtl = page->rtl }
		: Iv::RichPageBlocksSlice();
}

} // namespace

QString FromSelectedText(
		const TextWithEntities &text,
		const Iv::RichPageBlocksSlice &blocks) {
	return blocks.empty()
		? FromText(text, AppResolver())
		: FromBlocks(blocks.blocks, AppResolver());
}

QString FromMessage(not_null<HistoryItem*> item, bool asGroup) {
	const auto group = asGroup
		? item->history()->owner().groups().find(item)
		: nullptr;
	return group
		? FromText(HistoryGroupText(group).rich, AppResolver())
		: FromSelectedText(HistoryItemText(item).rich, ShownBlocks(item));
}

QString FromMessages(std::vector<not_null<HistoryItem*>> items) {
	if (items.empty()) {
		return QString();
	}
	ranges::sort(items, ranges::less(), &HistoryItem::position);

	auto entries = std::vector<HistorySelectedTextEntry>();
	for (const auto &item : items) {
		const auto group = item->history()->owner().groups().find(item);
		const auto whole = group
			&& ranges::all_of(group->items, [&](not_null<HistoryItem*> part) {
				return ranges::contains(items, part);
			});
		if (!whole) {
			entries.push_back({ item });
		} else if (group->items.back() == item) {
			entries.push_back({ item, group });
		}
	}
	if (entries.size() == 1) {
		const auto &entry = entries.front();
		return FromMessage(entry.item, entry.group != nullptr);
	}
	const auto topicOf = [](const HistorySelectedTextEntry &entry) {
		return entry.item->topic();
	};
	const auto topics = ranges::any_of(entries, [&](const auto &entry) {
		return topicOf(entry) != topicOf(entries.front());
	});
	auto result = QStringList();
	auto shown = std::add_pointer_t<Data::ForumTopic>();
	for (const auto &entry : entries) {
		const auto topic = topicOf(entry);
		if (topics && topic && topic != shown) {
			result.push_back(u"### "_q
				+ FromText({ topic->title() }, AppResolver()));
		}
		shown = topic;
		const auto slice = entry.group
			? Iv::RichPageBlocksSlice()
			: ShownBlocks(entry.item);
		if (slice.empty()) {
			result.push_back(FromText(
				HistorySelectedItemsTextParts({ entry }, true).composed().rich,
				AppResolver()));
		} else {
			result.push_back(FromText(
				HistorySelectedItemHeader(entry).rich,
				AppResolver()).trimmed());
			result.push_back(FromBlocks(slice.blocks, AppResolver()));
		}
	}
	return result.join(u"\n\n"_q);
}

} // namespace AyuFeatures::MarkdownCopy
