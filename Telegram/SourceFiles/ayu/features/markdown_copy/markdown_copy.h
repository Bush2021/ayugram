// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Bush2021, 2026
#pragma once

#include "iv/iv_rich_page.h"

class HistoryItem;

namespace AyuFeatures::MarkdownCopy {

[[nodiscard]] QString FromSelectedText(
	const TextWithEntities &text,
	const Iv::RichPageBlocksSlice &blocks);
[[nodiscard]] QString FromMessage(not_null<HistoryItem*> item, bool asGroup);
[[nodiscard]] QString FromMessages(
	std::vector<not_null<HistoryItem*>> items);

} // namespace AyuFeatures::MarkdownCopy
