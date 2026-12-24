// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Bush2021, 2026
#pragma once

#include "iv/iv_rich_page.h"

namespace AyuFeatures::MarkdownCopy {

struct InlineObject {
	QString text;
	bool formula = false;
};

struct Resolver {
	Fn<QString(const QString &data)> link;
	Fn<std::optional<InlineObject>(const QString &data)> object;
	Fn<QString(const Iv::RichPage::Block &block)> media;
};

[[nodiscard]] QString FromText(
	const TextWithEntities &text,
	const Resolver &resolver);
[[nodiscard]] QString FromBlocks(
	const std::vector<Iv::RichPage::Block> &blocks,
	const Resolver &resolver);

} // namespace AyuFeatures::MarkdownCopy
