// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Bush2021, 2026
#include "ayu/features/markdown_copy/markdown_text.h"

#include "base/unixtime.h"

#include <QtCore/QDateTime>
#include <QtCore/QLocale>
#include <QtCore/QRegularExpression>
#include <QtCore/QStringList>

namespace AyuFeatures::MarkdownCopy {
namespace {

constexpr auto kMaxColspan = 100;

using Block = Iv::RichPage::Block;
using Kind = Iv::RichPage::BlockKind;

struct Marker {
	QString sign;
	QString open;
	QString close;
	bool flanking = false;
};

[[nodiscard]] bool IsAsciiPunct(QChar ch) {
	const auto code = ch.unicode();
	return (code > 0x20 && code < 0x7F) && !ch.isLetterOrNumber();
}

[[nodiscard]] char32_t CodePointAt(QStringView text, int index) {
	const auto ch = text[index];
	return (ch.isHighSurrogate() && index + 1 < text.size())
		? QChar::surrogateToUcs4(ch, text[index + 1])
		: ch.isLowSurrogate() && index > 0
		? QChar::surrogateToUcs4(text[index - 1], ch)
		: char32_t(ch.unicode());
}

[[nodiscard]] bool IsPunct(QStringView text, int index) {
	const auto code = CodePointAt(text, index);
	return QChar::isPunct(code) || QChar::isSymbol(code);
}

// Parsers disagree about emoji and other symbols, so they count as letters.
[[nodiscard]] bool IsWord(QStringView text, int index) {
	return index >= 0
		&& index < text.size()
		&& !text[index].isSpace()
		&& !IsAsciiPunct(text[index])
		&& !QChar::isPunct(CodePointAt(text, index));
}

[[nodiscard]] bool IsBlank(QStringView text, int index) {
	return index < 0 || index >= text.size() || text[index].isSpace();
}

[[nodiscard]] std::optional<Marker> MarkerFor(EntityType type) {
	switch (type) {
	case EntityType::Bold:
	case EntityType::Semibold:
		return Marker{ u"**"_q, u"<b>"_q, u"</b>"_q, true };
	case EntityType::Italic:
		return Marker{ u"*"_q, u"<i>"_q, u"</i>"_q, true };
	case EntityType::StrikeOut:
		return Marker{ u"~~"_q, u"<del>"_q, u"</del>"_q, true };
	case EntityType::Spoiler: return Marker{ .sign = u"||"_q };
	case EntityType::Underline:
		return Marker{ {}, u"<u>"_q, u"</u>"_q };
	case EntityType::Subscript:
		return Marker{ {}, u"<sub>"_q, u"</sub>"_q };
	case EntityType::Superscript:
		return Marker{ {}, u"<sup>"_q, u"</sup>"_q };
	case EntityType::Marked:
		return Marker{ {}, u"<mark>"_q, u"</mark>"_q };
	default: return std::nullopt;
	}
}

[[nodiscard]] bool IsRawLink(EntityType type) {
	return (type == EntityType::Url) || (type == EntityType::Email);
}

[[nodiscard]] bool IsNamedLink(EntityType type) {
	return (type == EntityType::CustomUrl)
		|| (type == EntityType::MentionName);
}

[[nodiscard]] bool IsCode(EntityType type) {
	return (type == EntityType::Code) || (type == EntityType::Pre);
}

[[nodiscard]] bool IsInline(EntityType type) {
	return IsRawLink(type)
		|| IsNamedLink(type)
		|| IsCode(type)
		|| (type == EntityType::CustomEmoji)
		|| MarkerFor(type).has_value();
}

[[nodiscard]] int Rank(EntityType type) {
	return IsNamedLink(type) ? 0 : MarkerFor(type) ? 1 : 2;
}

[[nodiscard]] int LongestRun(QStringView text, QChar ch) {
	auto result = 0;
	auto run = 0;
	for (const auto other : text) {
		run = (other == ch) ? (run + 1) : 0;
		result = std::max(result, run);
	}
	return result;
}

[[nodiscard]] QString CodeSpan(QStringView text) {
	const auto fence = QString(LongestRun(text, '`') + 1, QChar('`'));
	const auto pad = (text.startsWith('`') || text.endsWith('`'))
		? u" "_q
		: QString();
	return fence + pad + text.toString() + pad + fence;
}

[[nodiscard]] QString Fence(const QString &code, const QString &language) {
	const auto fence = QString(
		std::max(LongestRun(code, '`') + 1, 3),
		QChar('`'));
	const auto end = code.endsWith('\n') ? QString() : u"\n"_q;
	const auto valid = !language.contains('`') && !language.contains('\n');
	return fence
		+ (valid ? language.trimmed() : QString())
		+ '\n'
		+ code
		+ end
		+ fence;
}

[[nodiscard]] QString Prefixed(
		const QString &text,
		const QString &first,
		const QString &rest) {
	auto lines = text.split('\n');
	for (auto i = 0, count = int(lines.size()); i != count; ++i) {
		const auto &prefix = i ? rest : first;
		lines[i] = lines[i].isEmpty()
			? QString(prefix).trimmed()
			: (prefix + lines[i]);
	}
	return lines.join('\n');
}

[[nodiscard]] QString Quoted(const QString &text) {
	return Prefixed(text, u"> "_q, u"> "_q);
}

[[nodiscard]] QString LinkTarget(QString url) {
	url.replace('\\', u"%5C"_q);
	url.replace(' ', u"%20"_q);
	url.replace('\n', QString());
	url.replace('<', u"%3C"_q);
	url.replace('>', u"%3E"_q);
	return (url.contains('(') || url.contains(')'))
		? ('<' + url + '>')
		: url;
}

[[nodiscard]] EntitiesInText Sorted(EntitiesInText entities) {
	ranges::stable_sort(entities, [](
			const EntityInText &a,
			const EntityInText &b) {
		return std::tuple(a.offset(), -a.length(), Rank(a.type()))
			< std::tuple(b.offset(), -b.length(), Rank(b.type()));
	});
	return entities;
}

[[nodiscard]] EntitiesInText Clipped(
		const EntitiesInText &entities,
		int from,
		int till) {
	auto result = EntitiesInText();
	for (const auto &entity : entities) {
		const auto start = std::max(entity.offset(), from);
		const auto end = std::min(entity.offset() + entity.length(), till);
		if (start < end) {
			result.push_back(EntityInText(
				entity.type(),
				start,
				end - start,
				entity.data()));
		}
	}
	return Sorted(std::move(result));
}

[[nodiscard]] EntitiesInText Merged(const EntitiesInText &entities) {
	auto result = EntitiesInText();
	for (const auto &entity : entities) {
		const auto type = (entity.type() == EntityType::Semibold)
			? EntityType::Bold
			: entity.type();
		const auto till = entity.offset() + entity.length();
		const auto same = (IsCode(type) || MarkerFor(type))
			? ranges::find_if(result, [&](const EntityInText &other) {
				return (other.type() == type)
					&& (other.offset() + other.length() >= entity.offset());
			})
			: result.end();
		if (same == result.end()) {
			result.push_back(EntityInText(
				type,
				entity.offset(),
				entity.length(),
				entity.data()));
		} else if (const auto add = till - same->offset() - same->length()
			; add > 0) {
			same->shrinkFromRight(-add);
		}
	}
	return Sorted(std::move(result));
}

class Line final {
public:
	Line(
		QStringView text,
		EntitiesInText entities,
		const Resolver &resolver);

	[[nodiscard]] QString render() const;

private:
	[[nodiscard]] QString part(
		int from,
		int till,
		const EntitiesInText &entities,
		bool nested,
		bool inLink) const;
	[[nodiscard]] QString marked(
		const Marker &marker,
		int from,
		int till,
		const EntitiesInText &children,
		const QString &before,
		bool inLink) const;
	[[nodiscard]] QString rawLink(
		int from,
		int till,
		bool nested,
		bool inLink) const;
	[[nodiscard]] QString plain(int from, int till, bool inLink) const;
	[[nodiscard]] bool escaped(int index, bool inLink) const;
	[[nodiscard]] bool edge(int index) const;

	const QStringView _text;
	const EntitiesInText _entities;
	const Resolver &_resolver;
	bool _headingUnderline = false;
	bool _manyDollars = false;

};

Line::Line(
	QStringView text,
	EntitiesInText entities,
	const Resolver &resolver)
: _text(text)
, _entities(std::move(entities))
, _resolver(resolver) {
	const auto trimmed = _text.trimmed();
	_headingUnderline = !trimmed.isEmpty()
		&& (trimmed[0] == '-' || trimmed[0] == '=')
		&& (LongestRun(trimmed, trimmed[0]) == trimmed.size());
	_manyDollars = (_text.count('$') > 1);
}

QString Line::render() const {
	return part(0, int(_text.size()), _entities, false, false);
}

QString Line::part(
		int from,
		int till,
		const EntitiesInText &entities,
		bool nested,
		bool inLink) const {
	auto result = QString();
	auto position = from;
	auto left = entities;
	while (!left.empty()) {
		const auto entity = left.front();
		const auto start = entity.offset();
		const auto end = start + entity.length();
		const auto type = entity.type();
		result += plain(position, start, inLink);

		auto inside = EntitiesInText(left.begin() + 1, left.end());
		const auto children = Clipped(inside, start, end);
		if (IsCode(type)) {
			result += CodeSpan(_text.mid(start, end - start));
		} else if (IsRawLink(type)) {
			result += rawLink(start, end, nested, inLink);
		} else if (IsNamedLink(type)) {
			const auto url = inLink
				? QString()
				: (type == EntityType::CustomUrl)
				? _resolver.link(entity.data())
				: u"tg://user?id=%1"_q.arg(
					TextUtilities::MentionNameDataToFields(
						entity.data()).userId);
			const auto label = part(
				start,
				end,
				children,
				true,
				!url.isEmpty() || inLink);
			result += url.isEmpty()
				? label
				: ('[' + label + u"]("_q + LinkTarget(url) + ')');
		} else if (type == EntityType::CustomEmoji) {
			const auto object = _resolver.object(entity.data());
			result += !object
				? plain(start, end, inLink)
				: object->formula
				? object->text
				: Line(object->text, {}, _resolver).render();
		} else {
			result += marked(
				*MarkerFor(type),
				start,
				end,
				children,
				result,
				inLink);
		}
		position = end;
		left = Clipped(inside, end, till);
	}
	return result + plain(position, till, inLink);
}

QString Line::marked(
		const Marker &marker,
		int from,
		int till,
		const EntitiesInText &children,
		const QString &before,
		bool inLink) const {
	const auto whole = [&](int index) {
		return ranges::any_of(children, [&](const EntityInText &entity) {
			return !MarkerFor(entity.type())
				&& (entity.offset() <= index)
				&& (entity.offset() + entity.length() > index);
		});
	};

	// WHY: "**Note:**text" shows its asterisks, because a mark between
	// punctuation and a letter neither opens nor closes. Chinese hits this
	// all the time, so the punctuation at the edge stays outside the mark.
	const auto skip = [&](int index, int outside) {
		return !whole(index)
			&& (_text[index].isSpace()
				|| (marker.flanking
					&& IsWord(_text, outside)
					&& IsPunct(_text, index)));
	};
	auto start = from;
	auto end = till;
	while (start < end && skip(start, start - 1)) {
		start += _text[start].isHighSurrogate() ? 2 : 1;
	}
	while (end > start && skip(end - 1, end)) {
		end -= _text[end - 1].isLowSurrogate() ? 2 : 1;
	}
	const auto piece = [&](int from, int till) {
		return part(from, till, Clipped(children, from, till), true, inLink);
	};
	if (start >= end) {
		return piece(from, till);
	}
	const auto head = piece(from, start);
	const auto tail = piece(end, till);
	const auto inner = piece(start, end);
	if (inner.isEmpty()) {
		return head + tail;
	}

	const auto sign = marker.sign.isEmpty() ? QChar() : marker.sign[0];
	const auto html = marker.sign.isEmpty() || (marker.flanking && [&] {
		auto first = 0;
		auto last = int(inner.size()) - 1;
		while (first < last && inner[first] == sign) {
			++first;
		}
		while (last > first && inner[last] == sign) {
			--last;
		}
		return (head.isEmpty() && before.endsWith(sign))
			|| (IsWord(_text, start - 1) && IsPunct(inner, first))
			|| (IsWord(_text, end) && IsPunct(inner, last));
	}());
	return head
		+ (html ? marker.open : marker.sign)
		+ inner
		+ (html ? marker.close : marker.sign)
		+ tail;
}

QString Line::rawLink(int from, int till, bool nested, bool inLink) const {
	const auto url = _text.mid(from, till - from).toString();
	const auto absolute = url.startsWith(u"http://"_q, Qt::CaseInsensitive)
		|| url.startsWith(u"https://"_q, Qt::CaseInsensitive);
	if (inLink || !absolute) {
		return plain(from, till, inLink);
	}
	return (!nested && IsBlank(_text, till)) ? url : ('<' + url + '>');
}

QString Line::plain(int from, int till, bool inLink) const {
	auto result = QString();
	for (auto i = from; i != till; ++i) {
		if (escaped(i, inLink)) {
			result += '\\';
		}
		result += _text[i];
	}
	return result;
}

bool Line::edge(int index) const {
	return ranges::any_of(_entities, [&](const EntityInText &entity) {
		const auto from = entity.offset();
		const auto till = from + entity.length();
		return (from == index)
			|| (from == index + 1)
			|| (till == index)
			|| (till == index + 1);
	});
}

bool Line::escaped(int index, bool inLink) const {
	const auto ch = _text[index];
	const auto next = (index + 1 < _text.size())
		? _text[index + 1]
		: QChar();
	const auto starts = _text.left(index).trimmed().isEmpty();
	switch (ch.unicode()) {
	case '\\': return !next.isLetterOrNumber() || edge(index);
	case '`': return true;
	case '$': return _manyDollars;
	case '*':
	case '~': {
		const auto bullet = starts && !next.isNull();
		return edge(index)
			|| !IsBlank(_text, index + 1)
			|| (!bullet
				&& (!_entities.isEmpty() || !IsBlank(_text, index - 1)));
	}
	case '_': return edge(index)
		|| ((!IsWord(_text, index - 1) || !IsWord(_text, index + 1))
			&& (!IsBlank(_text, index - 1) || !IsBlank(_text, index + 1)));
	case '[': return inLink;
	case ']': return inLink
		|| (next == '(')
		|| (next == '[')
		|| (next == ':');
	case '!': return ranges::any_of(_entities, [&](const EntityInText &e) {
		return IsNamedLink(e.type()) && (e.offset() == index + 1);
	});
	case '<': return next.isLetter()
		|| (next == '/')
		|| (next == '!')
		|| (next == '?');
	case '&': {
		static const auto kEntity = QRegularExpression(
			u"^&(#[0-9]+|#[xX][0-9a-fA-F]+|[a-zA-Z][a-zA-Z0-9]*);"_q);
		return kEntity.matchView(_text.mid(index)).hasMatch();
	}
	case '#': {
		static const auto kHeading = QRegularExpression(
			u"^#{1,6}(\\s|$)"_q);
		return starts && kHeading.matchView(_text.mid(index)).hasMatch();
	}
	case '-':
	case '=': return _headingUnderline && starts;
	}
	return false;
}

[[nodiscard]] EntitiesInText InlineEntities(
		const EntitiesInText &entities,
		int from,
		int till) {
	auto result = Clipped(entities, from, till);
	result.erase(ranges::remove_if(result, [](const EntityInText &entity) {
		return !IsInline(entity.type());
	}), result.end());
	for (auto &entity : result) {
		entity.shiftLeft(from);
	}
	return Merged(result);
}

[[nodiscard]] QStringList RenderLines(
		const TextWithEntities &text,
		int from,
		int till,
		const Resolver &resolver) {
	auto result = QStringList();
	const auto view = QStringView(text.text);
	while (from <= till) {
		const auto found = int(view.indexOf('\n', from));
		const auto end = (found < 0 || found > till) ? till : found;
		result.push_back(Line(
			view.mid(from, end - from),
			InlineEntities(text.entities, from, end),
			resolver).render());
		from = end + 1;
	}
	return result;
}

[[nodiscard]] QString RenderInline(
		const TextWithEntities &text,
		const QString &lineBreak,
		const Resolver &resolver) {
	return RenderLines(
		text,
		0,
		int(text.text.size()),
		resolver).join(lineBreak);
}

[[nodiscard]] QString PlainText(
		const TextWithEntities &text,
		const Resolver &resolver) {
	auto result = QString();
	auto position = 0;
	for (const auto &entity : Sorted(text.entities)) {
		if (entity.type() != EntityType::CustomEmoji
			|| entity.offset() < position) {
			continue;
		} else if (const auto object = resolver.object(entity.data())) {
			result += text.text.mid(position, entity.offset() - position);
			result += object->text;
			position = entity.offset() + entity.length();
		}
	}
	return result + text.text.mid(position);
}

[[nodiscard]] QString KeepIndent(const QString &line) {
	static const auto kIndent = QRegularExpression(
		u"^( {4,}| {0,3}\t\\s*)(?!\\s|[-*+] |[0-9]+[.)] )"_q);
	const auto match = kIndent.match(line);
	if (!match.hasMatch()) {
		return line;
	}
	auto indent = match.captured(1);
	const auto size = indent.size();
	indent.replace('\t', u"    "_q).replace(' ', QChar::Nbsp);
	return indent + line.mid(size);
}

[[nodiscard]] QString RenderParagraphs(
		const TextWithEntities &text,
		int from,
		int till,
		const Resolver &resolver) {
	while (from < till && text.text[from] == '\n') {
		++from;
	}
	while (till > from && text.text[till - 1] == '\n') {
		--till;
	}
	const auto lines = RenderLines(text, from, till, resolver);
	const auto quote = [](const QString &line) {
		return line.trimmed().startsWith('>');
	};
	auto result = QString();
	for (auto i = 0, count = int(lines.size()); i != count; ++i) {
		const auto &line = lines[i];
		const auto blank = line.trimmed().isEmpty();
		if (!blank) {
			const auto first = !i || lines[i - 1].trimmed().isEmpty();
			result += first ? KeepIndent(line) : line;
		}
		if (i + 1 == count) {
			break;
		}
		const auto &next = lines[i + 1];
		if (!blank && !next.trimmed().isEmpty()) {
			result += (quote(line) && !quote(next)) ? u"\n"_q : u"  "_q;
		}
		result += '\n';
	}
	return result.trimmed().isEmpty() ? QString() : result;
}

void AppendTextBlocks(
		QStringList &to,
		const TextWithEntities &text,
		int from,
		int till,
		bool quotes,
		const Resolver &resolver) {
	const auto kind = quotes ? EntityType::Blockquote : EntityType::Pre;
	const auto rest = [&](int from, int till) {
		if (quotes) {
			AppendTextBlocks(to, text, from, till, false, resolver);
		} else if (const auto result = RenderParagraphs(
				text,
				from,
				till,
				resolver); !result.isEmpty()) {
			to.push_back(result);
		}
	};
	for (const auto &entity : Clipped(text.entities, from, till)) {
		const auto end = entity.offset() + entity.length();
		if (entity.type() != kind || entity.offset() < from) {
			continue;
		}
		rest(from, entity.offset());
		if (quotes) {
			auto inner = QStringList();
			AppendTextBlocks(
				inner,
				text,
				entity.offset(),
				end,
				false,
				resolver);
			if (!inner.isEmpty()) {
				to.push_back(Quoted(inner.join(u"\n\n"_q)));
			}
		} else {
			to.push_back(Fence(
				text.text.mid(entity.offset(), entity.length()),
				entity.data()));
		}
		from = end;
	}
	rest(from, till);
}

[[nodiscard]] QString RenderList(
		const Block &block,
		const Resolver &resolver) {
	const auto ordered = (block.listKind == Iv::RichPage::ListKind::Ordered);
	const auto step = block.orderedList.reversed ? -1 : 1;
	auto number = block.orderedList.start.value_or(
		(step < 0) ? int(block.listItems.size()) : 1);
	auto delimiter = QChar('.');
	auto expected = std::optional<int>();
	auto result = QStringList();
	for (const auto &item : block.listItems) {
		number = std::max(item.number.value.value_or(number), 0);
		if (expected && number != *expected) {
			// Only another delimiter starts a new list with its own number.
			delimiter = (delimiter == '.') ? ')' : '.';
		}
		expected = number + 1;
		const auto marker = ordered
			? (QString::number(number) + delimiter + ' ')
			: u"- "_q;
		number += step;

		using State = Iv::RichPage::TaskState;
		auto content = (item.taskState == State::None)
			? QString()
			: (item.taskState == State::Checked)
			? u"[x] "_q
			: u"[ ] "_q;
		content += FromText(item.text.text, resolver);
		if (!item.blocks.empty()) {
			const auto tight = (item.blocks.front().kind == Kind::List);
			if (!item.text.text.empty()) {
				content += tight ? u"\n"_q : u"\n\n"_q;
			}
			content += FromBlocks(item.blocks, resolver);
		}
		result.push_back(Prefixed(
			content,
			marker,
			QString(marker.size(), QChar(' '))));
	}
	return result.join('\n');
}

[[nodiscard]] QString RenderTable(
		const Block &block,
		const Resolver &resolver) {
	using Alignment = Iv::RichPage::TableAlignment;
	struct Row {
		QStringList cells;
		bool header = false;
	};
	auto rows = std::vector<Row>();
	auto alignments = std::vector<Alignment>();
	auto spans = std::vector<int>();
	for (const auto &source : block.tableRows) {
		auto row = Row();
		const auto skipSpanned = [&] {
			while (row.cells.size() < int(spans.size())
				&& spans[row.cells.size()] > 0) {
				--spans[row.cells.size()];
				row.cells.push_back(QString());
			}
		};
		for (const auto &cell : source.cells) {
			skipSpanned();
			auto text = RenderInline(cell.text.text, u"<br>"_q, resolver);
			text.replace('|', u"\\|"_q);
			row.header |= cell.header;
			for (auto i = 0; i != std::clamp(cell.colspan, 1, kMaxColspan); ++i) {
				const auto column = int(row.cells.size());
				if (column >= int(spans.size())) {
					spans.resize(column + 1);
					alignments.resize(column + 1, cell.alignment);
				}
				spans[column] = std::max(cell.rowspan, 1) - 1;
				row.cells.push_back(i ? QString() : text);
			}
		}
		skipSpanned();
		rows.push_back(std::move(row));
	}
	const auto columns = int(spans.size());
	if (!columns) {
		return QString();
	} else if (!rows.front().header) {
		rows.insert(rows.begin(), Row());
	}
	auto result = QStringList();
	for (auto &row : rows) {
		while (row.cells.size() < columns) {
			row.cells.push_back(QString());
		}
		result.push_back(u"| "_q + row.cells.join(u" | "_q) + u" |"_q);
		if (result.size() == 1) {
			auto delimiters = QStringList();
			for (const auto alignment : alignments) {
				delimiters.push_back((alignment == Alignment::Center)
					? u":---:"_q
					: (alignment == Alignment::Right)
					? u"---:"_q
					: u"---"_q);
			}
			result.push_back(
				u"| "_q + delimiters.join(u" | "_q) + u" |"_q);
		}
	}
	return result.join('\n');
}

[[nodiscard]] QString NamedLink(
		const QString &title,
		const QString &url,
		const Resolver &resolver) {
	return FromText({
		title,
		{ EntityInText(EntityType::CustomUrl, 0, int(title.size()), url) },
	}, resolver);
}

[[nodiscard]] QString WithDate(const QString &text, TimeId date) {
	const auto formatted = date
		? QLocale().toString(
			base::unixtime::parse(date).date(),
			QLocale::LongFormat)
		: QString();
	return (text.isEmpty() || formatted.isEmpty())
		? (text + formatted)
		: (text + u" \u00B7 "_q + formatted);
}

[[nodiscard]] QStringList RenderBlock(
		const Block &block,
		const Resolver &resolver) {
	const auto text = [&] { return FromText(block.text.text, resolver); };
	const auto caption = [&] {
		return FromText(block.caption.text, resolver);
	};
	switch (block.kind) {
	case Kind::Heading: {
		const auto level = std::clamp(block.headingLevel, 1, 6);
		return {
			QString(level, QChar('#'))
				+ ' '
				+ RenderInline(block.text.text, u" "_q, resolver),
		};
	}
	case Kind::Paragraph:
	case Kind::Footer: return { text() };
	case Kind::AuthorDate: return { WithDate(text(), block.date) };
	case Kind::Thinking: return { Quoted(text()) };
	case Kind::Code: return {
		Fence(PlainText(block.text.text, resolver), block.language),
	};
	case Kind::Divider: return { u"---"_q };
	case Kind::List: return { RenderList(block, resolver) };
	case Kind::Quote: {
		auto parts = QStringList{
			text(),
			FromBlocks(block.blocks, resolver),
			caption(),
		};
		parts.removeAll(QString());
		return { Quoted(parts.join(u"\n\n"_q)) };
	}
	case Kind::Math:
		return { u"$$\n"_q + block.formula.trimmed() + u"\n$$"_q };
	case Kind::Table: return { text(), RenderTable(block, resolver) };
	case Kind::Details: return {
		u"<details><summary>"_q
			+ PlainText(
				block.text.text,
				resolver).toHtmlEscaped().replace('\n', ' ')
			+ u"</summary>"_q,
		FromBlocks(block.blocks, resolver),
		u"</details>"_q,
	};
	case Kind::Photo:
	case Kind::Video:
	case Kind::Audio:
	case Kind::File:
	case Kind::GroupedMedia:
	case Kind::Map: return {
		FromText({ resolver.media(block) }, resolver),
		caption(),
	};
	case Kind::Embed:
		return { NamedLink(block.url, block.url, resolver), caption() };
	case Kind::EmbedPost: {
		auto parts = QStringList{
			WithDate(
				NamedLink(block.author, block.url, resolver),
				block.date),
			FromBlocks(block.blocks, resolver),
			caption(),
		};
		parts.removeAll(QString());
		return { Quoted(parts.join(u"\n\n"_q)) };
	}
	case Kind::Channel: return {
		NamedLink(
			block.channelTitle,
			(block.username.isEmpty()
				? QString()
				: (u"https://t.me/"_q + block.username)),
			resolver),
	};
	case Kind::RelatedArticles: {
		auto links = QStringList();
		for (const auto &article : block.relatedArticles) {
			const auto &title = article.title.isEmpty()
				? article.url
				: article.title;
			links.push_back(
				u"- "_q + NamedLink(title, article.url, resolver));
		}
		return { text(), links.join('\n') };
	}
	case Kind::Anchor:
	case Kind::ButtonRow:
	case Kind::Unsupported: return {};
	}
	return {};
}

} // namespace

QString FromText(const TextWithEntities &text, const Resolver &resolver) {
	auto result = QStringList();
	AppendTextBlocks(
		result,
		text,
		0,
		int(text.text.size()),
		true,
		resolver);
	return result.join(u"\n\n"_q);
}

QString FromBlocks(
		const std::vector<Block> &blocks,
		const Resolver &resolver) {
	auto result = QStringList();
	for (const auto &block : blocks) {
		result += RenderBlock(block, resolver);
	}
	result.removeAll(QString());
	return result.join(u"\n\n"_q);
}

} // namespace AyuFeatures::MarkdownCopy
