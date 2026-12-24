// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Bush2021, 2026
#include "ayu/features/markdown_copy/markdown_text.h"
#include "tests/test_named_checks.hpp"

namespace {

using namespace AyuFeatures::MarkdownCopy;
using Test::NamedChecks::Check;
using Test::NamedChecks::FirstFailure;
using Block = Iv::RichPage::Block;
using Kind = Iv::RichPage::BlockKind;
using Type = EntityType;

struct Part {
	QString text;
	std::vector<std::pair<Type, QString>> types;
};

[[nodiscard]] TextWithEntities Make(std::initializer_list<Part> parts) {
	auto result = TextWithEntities();
	for (const auto &part : parts) {
		for (const auto &[type, data] : part.types) {
			result.entities.push_back(EntityInText(
				type,
				int(result.text.size()),
				int(part.text.size()),
				data));
		}
		result.text += part.text;
	}
	return result;
}

[[nodiscard]] const Resolver &TestResolver() {
	static const auto result = Resolver{
		.link = [](const QString &data) {
			return data.startsWith(u"internal:"_q) ? QString() : data;
		},
		.object = [](const QString &data) {
			return data.startsWith('$')
				? std::make_optional(InlineObject{ data, true })
				: data.startsWith('@')
				? std::make_optional(InlineObject{ data.mid(1) })
				: std::nullopt;
		},
		.media = [](const Block &) { return u"[ __init__.py ]"_q; },
	};
	return result;
}

[[nodiscard]] QString Same(const QString &result, const QString &expected) {
	return (result == expected)
		? QString()
		: u"got <<%1>>, expected <<%2>>"_q.arg(result, expected);
}

[[nodiscard]] QString Text(
		std::initializer_list<Part> parts,
		const QString &expected) {
	return Same(FromText(Make(parts), TestResolver()), expected);
}

[[nodiscard]] QString Plain(const QString &text, const QString &expected) {
	return Text({ { text, {} } }, expected);
}

[[nodiscard]] Block TextBlock(Kind kind, TextWithEntities text) {
	auto result = Block();
	result.kind = kind;
	result.text.text = std::move(text);
	return result;
}

[[nodiscard]] QString Styles() {
	return FirstFailure({
		Text({ { u"a "_q }, { u"b"_q, { { Type::Bold, {} } } }, { u" c"_q } },
			u"a **b** c"_q),
		Text({ { u"i"_q, { { Type::Italic, {} } } } }, u"*i*"_q),
		Text({ { u"s"_q, { { Type::StrikeOut, {} } } } }, u"~~s~~"_q),
		Text({ { u"h"_q, { { Type::Spoiler, {} } } } }, u"||h||"_q),
		Text({ { u"u"_q, { { Type::Underline, {} } } } }, u"<u>u</u>"_q),
		Text({ { u"x"_q, { { Type::Bold, {} }, { Type::Italic, {} } } } },
			u"***x***"_q),
		Text({ { u"a`b"_q, { { Type::Code, {} } } } }, u"``a`b``"_q),
		Text({ { u"*x*"_q, { { Type::Code, {} } } } }, u"`*x*`"_q),
	});
}

[[nodiscard]] QString Edges() {
	const auto bold = std::vector<std::pair<Type, QString>>{
		{ Type::Bold, {} },
	};
	return FirstFailure({
		Text({ { u"注意："_q, bold }, { u"内容"_q } }, u"**注意**：内容"_q),
		Text({ { u"看"_q }, { u"（注）"_q, bold }, { u"吧"_q } },
			u"看（**注**）吧"_q),
		Text({ { u"注意："_q, bold }, { u" 内容"_q } }, u"**注意：** 内容"_q),
		Text({ { u"a"_q }, { u" b "_q, bold }, { u"c"_q } }, u"a **b** c"_q),
		Text({ { u"中"_q }, { u"文"_q, { { Type::Italic, {} } } }, { u"字"_q } },
			u"中*文*字"_q),
		Text({ { u"用"_q },
			{ u"ls"_q, { { Type::Bold, {} }, { Type::Code, {} } } },
			{ u"吧"_q } }, u"用<b>`ls`</b>吧"_q),
		Text({ { u"a"_q, bold }, { u"b"_q, { { Type::Italic, {} } } } },
			u"**a**<i>b</i>"_q),
		Text({ { u"a\n\nb"_q, bold } }, u"**a**\n\n**b**"_q),
		Text({ { u"  "_q, bold }, { u"x"_q } }, u"  x"_q),
		Text({ { u"a"_q, bold }, { u"b"_q, bold } }, u"**ab**"_q),
	});
}

[[nodiscard]] QString Overlap() {
	auto text = TextWithEntities{ u"abcdef"_q };
	text.entities.push_back(EntityInText(Type::Bold, 0, 4));
	text.entities.push_back(EntityInText(Type::StrikeOut, 2, 4));
	return Same(
		FromText(text, TestResolver()),
		u"<b>ab~~cd~~</b>~~ef~~"_q);
}

[[nodiscard]] QString Links() {
	const auto url = std::vector<std::pair<Type, QString>>{
		{ Type::Url, {} },
	};
	const auto link = [](const QString &data) {
		return std::vector<std::pair<Type, QString>>{
			{ Type::CustomUrl, data },
		};
	};
	return FirstFailure({
		Text({ { u"a[b]"_q, link(u"https://x.y/z"_q) } },
			u"[a\\[b\\]](https://x.y/z)"_q),
		Text({ { u"a"_q, link(u"https://x.y/a (b)"_q) } },
			u"[a](<https://x.y/a%20(b)>)"_q),
		Text({ { u"a"_q, link(u"internal:x"_q) } }, u"a"_q),
		Text({ { u"Hi!"_q }, { u"a"_q, link(u"https://x.y"_q) } },
			u"Hi\\![a](https://x.y)"_q),
		Text({ { u"https://x.y/a_b_*c"_q, url } }, u"https://x.y/a_b_*c"_q),
		Text({ { u"https://x.y"_q, url }, { u"很好"_q } },
			u"<https://x.y>很好"_q),
		Text({ { u"Kade"_q, { { Type::MentionName, u"123.456:789"_q } } } },
			u"[Kade](tg://user?id=123)"_q),
	});
}

[[nodiscard]] QString Escapes() {
	return FirstFailure({
		Plain(u"2*3*4 and a * b"_q, u"2\\*3\\*4 and a * b"_q),
		Plain(u"snake_case_name _x_"_q, u"snake_case_name \\_x\\_"_q),
		Plain(u"5~10 和 3~4"_q, u"5\\~10 和 3\\~4"_q),
		Plain(u"`x` C:\\a \\*"_q, u"\\`x\\` C:\\a \\\\\\*"_q),
		Plain(u"[ Photo ] [a](b)"_q, u"[ Photo ] [a\\](b)"_q),
		Plain(u"[a]: b"_q, u"[a\\]: b"_q),
		Plain(u"<b> 1 < 2 &amp; a & b"_q, u"\\<b> 1 < 2 \\&amp; a & b"_q),
		Plain(u"# a"_q, u"\\# a"_q),
		Plain(u"$5, not $6"_q, u"\\$5, not \\$6"_q),
		Plain(u"just $5"_q, u"just $5"_q),
		Text({ { u"x.y/__a__"_q, { { Type::Url, {} } } } },
			u"x.y/\\_\\_a\\_\\_"_q),
		Text({ { u"a"_q },
			{ u"?"_q, { { Type::Bold, {} }, { Type::CustomEmoji, u"@"_q } } },
			{ u"?"_q, { { Type::CustomEmoji, u"@_b_"_q } } } }, u"a\\_b\\_"_q),
		Plain(u"#tag"_q, u"#tag"_q),
		Plain(u"a\n---"_q, u"a  \n\\---"_q),
		Plain(u"- a\n- b\n1. c"_q, u"- a  \n- b  \n1. c"_q),
	});
}

[[nodiscard]] QString Lines() {
	return FirstFailure({
		Plain(u"a\nb\n\nc"_q, u"a  \nb\n\nc"_q),
		Plain(u"a\n\n    b*c*"_q,
			u"a\n\n\u00A0\u00A0\u00A0\u00A0b\\*c\\*"_q),
		Plain(u"    - a"_q, u"    - a"_q),
		Plain(u"> a\nb"_q, u"> a\n\nb"_q),
		Text({ { u"a "_q },
			{ u"q\nw"_q, { { Type::Blockquote, {} } } },
			{ u"b"_q } }, u"a \n\n> q  \n> w\n\nb"_q),
		Text({ { u"see\n"_q },
			{ u"int *a;\n\nb"_q, { { Type::Pre, u"cpp"_q } } },
			{ u"\nend"_q } }, u"see\n\n```cpp\nint *a;\n\nb\n```\n\nend"_q),
		Text({ { u"```"_q, { { Type::Pre, {} } } } }, u"````\n```\n````"_q),
		Text({ { u"q"_q, { { Type::Blockquote, {} }, { Type::Pre, {} } } } },
			u"> ```\n> q\n> ```"_q),
		Plain(u"\n \n"_q, QString()),
	});
}

[[nodiscard]] QString Lists() {
	auto nested = TextBlock(Kind::List, {});
	nested.listItems.push_back({ .text = { .text = { u"in"_q } } });

	auto list = TextBlock(Kind::List, {});
	list.listKind = Iv::RichPage::ListKind::Ordered;
	list.orderedList.start = 9;
	list.listItems.push_back({ .text = { .text = { u"a\nb"_q } } });
	list.listItems.push_back({
		.text = { .text = { u"c"_q } },
		.blocks = { nested },
	});

	auto reversed = list;
	reversed.orderedList.start = 2;
	reversed.orderedList.reversed = true;
	reversed.listItems.pop_back();
	reversed.listItems.push_back({ .text = { .text = { u"c"_q } } });

	auto tasks = TextBlock(Kind::List, {});
	tasks.listItems.push_back({
		.taskState = Iv::RichPage::TaskState::Checked,
		.text = { .text = { u"done"_q } },
	});
	return FirstFailure({
		Same(FromBlocks({ list }, TestResolver()),
			u"9. a  \n   b\n10. c\n    - in"_q),
		Same(FromBlocks({ reversed }, TestResolver()),
			u"2. a  \n   b\n1) c"_q),
		Same(FromBlocks({ tasks }, TestResolver()), u"- [x] done"_q),
	});
}

[[nodiscard]] QString Tables() {
	const auto cell = [](const QString &text, bool header) {
		auto result = Iv::RichPage::TableCell();
		result.text.text = { text };
		result.header = header;
		return result;
	};
	auto table = TextBlock(Kind::Table, {});
	table.tableRows.push_back({ { cell(u"A"_q, true), cell(u"B"_q, true) } });
	table.tableRows.push_back({ { cell(u"1|2"_q, false), cell(u"x\ny"_q, false) } });
	table.tableRows[0].cells[1].alignment = Iv::RichPage::TableAlignment::Right;
	auto spans = TextBlock(Kind::Table, {});
	spans.tableRows.push_back({ { cell(u"a"_q, false), cell(u"b"_q, false) } });
	spans.tableRows.push_back({ { cell(u"c"_q, false) } });
	spans.tableRows[0].cells[0].rowspan = 2;
	return FirstFailure({
		Same(FromBlocks({ table }, TestResolver()),
			u"| A | B |\n| --- | ---: |\n| 1\\|2 | x<br>y |"_q),
		Same(FromBlocks({ spans }, TestResolver()),
			u"|  |  |\n| --- | --- |\n| a | b |\n|  | c |"_q),
	});
}

[[nodiscard]] QString Blocks() {
	auto heading = TextBlock(Kind::Heading, { u"Title"_q });
	heading.headingLevel = 2;
	auto code = TextBlock(Kind::Code, { u"x = 1"_q });
	code.language = u"python"_q;
	auto math = Block();
	math.kind = Kind::Math;
	math.formula = u"x^2"_q;
	auto details = TextBlock(Kind::Details, Make({
		{ u"a < b "_q },
		{ u"?"_q, { { Type::CustomEmoji, u"$z$"_q } } },
	}));
	details.blocks.push_back(TextBlock(Kind::Paragraph, { u"in"_q }));
	auto quote = TextBlock(Kind::Quote, { u"q"_q });
	quote.caption.text = { u"who"_q };
	auto photo = Block();
	photo.kind = Kind::Photo;
	return Same(FromBlocks({
		heading,
		TextBlock(Kind::Paragraph, Make({
			{ u"so "_q },
			{ u"?"_q, { { Type::CustomEmoji, u"$y_1$"_q } } },
		})),
		code,
		TextBlock(Kind::Divider, {}),
		math,
		details,
		quote,
		photo,
	}, TestResolver()), u"## Title\n\nso $y_1$\n\n"
		u"```python\nx = 1\n```\n\n---\n\n$$\nx^2\n$$\n\n"
		u"<details><summary>a &lt; b $z$</summary>\n\nin\n\n</details>\n\n"
		u"> q\n>\n> who\n\n[ \\_\\_init\\_\\_.py ]"_q);
}

} // namespace

int main() {
	return Test::NamedChecks::Run({
		{ "styles", Styles },
		{ "marks next to punctuation", Edges },
		{ "overlapping styles", Overlap },
		{ "links", Links },
		{ "escaped characters", Escapes },
		{ "lines, quotes and code", Lines },
		{ "lists", Lists },
		{ "tables", Tables },
		{ "other blocks", Blocks },
	});
}
