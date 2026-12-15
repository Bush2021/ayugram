// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Bush2021, 2026
#include "ayu/features/link_preview/link_preview_rules.h"

#include <QtCore/QRegularExpression>
#include <QtCore/QUrl>

namespace AyuFeatures::LinkPreviewRules {
namespace {

[[nodiscard]] bool IsWildcard(const QString &host) {
	return host.startsWith(u"*."_q);
}

[[nodiscard]] QString NormalizeHost(const QString &value) {
	const auto wildcard = IsWildcard(value);
	const auto host = wildcard ? value.mid(2) : value;
	if (!host.contains(u'.')
		|| host.startsWith(u'.')
		|| host.endsWith(u'.')) {
		return QString();
	}
	auto url = QUrl();
	url.setHost(host, QUrl::StrictMode);
	const auto normalized = url.isValid() ? url.host() : QString();
	if (normalized.isEmpty()) {
		return QString();
	}
	return wildcard ? (u"*."_q + normalized) : normalized;
}

[[nodiscard]] std::optional<QString> Subdomain(
		const QString &pattern,
		const QString &host) {
	if (!IsWildcard(pattern)) {
		return (host == pattern || host == (u"www."_q + pattern))
			? std::make_optional(QString())
			: std::nullopt;
	}
	const auto domain = pattern.mid(2);
	if (host == domain) {
		return QString();
	} else if (host.endsWith(u"."_q + domain)) {
		return host.left(host.size() - domain.size());
	}
	return std::nullopt;
}

[[nodiscard]] bool ValidParameter(const QString &name) {
	static const auto kName = QRegularExpression(
		u"\\A(?:\\*|[A-Za-z0-9_.+-]{1,64}\\*?)\\z"_q);
	return kName.match(name).hasMatch();
}

[[nodiscard]] bool Removes(const QStringList &patterns, const QString &name) {
	for (const auto &pattern : patterns) {
		if ((pattern == u"*"_q)
			|| (pattern.endsWith(u'*')
				? name.startsWith(pattern.chopped(1))
				: (name == pattern))) {
			return true;
		}
	}
	return false;
}

} // namespace

std::vector<Rule> Defaults() {
	return {
		{ u"twitter.com"_q, u"fixupx.com"_q },
		{ u"x.com"_q, u"fixupx.com"_q },
		{ u"*.tiktok.com"_q, u"*.kktiktok.com"_q },
		{ u"reddit.com"_q, u"vxreddit.com"_q },
		{ u"instagram.com"_q, u"kkclip.com"_q },
		{ u"pixiv.net"_q, u"phixiv.net"_q },
	};
}

std::optional<Rule> MakeRule(const QString &from, const QString &to) {
	const auto normalizedFrom = NormalizeHost(from.trimmed());
	const auto normalizedTo = NormalizeHost(to.trimmed());
	if (normalizedFrom.isEmpty()
		|| normalizedTo.isEmpty()
		|| (IsWildcard(normalizedTo) && !IsWildcard(normalizedFrom))) {
		return std::nullopt;
	}
	return Rule{ normalizedFrom, normalizedTo };
}

ParseResult Parse(const QString &text) {
	static const auto kSpaces = QRegularExpression(u"\\s+"_q);
	auto result = ParseResult();
	const auto lines = text.split(u'\n');
	for (auto i = 0; i != int(lines.size()); ++i) {
		const auto parts = lines[i].split(kSpaces, Qt::SkipEmptyParts);
		if (parts.isEmpty()) {
			continue;
		}
		const auto rule = (parts.size() == 2)
			? MakeRule(parts[0], parts[1])
			: std::nullopt;
		if (!rule) {
			return { .invalidLine = i + 1 };
		}
		result.rules.push_back(*rule);
	}
	return result;
}

QString Format(const std::vector<Rule> &rules) {
	auto lines = QStringList();
	lines.reserve(int(rules.size()));
	for (const auto &rule : rules) {
		lines.push_back(rule.from + u" "_q + rule.to);
	}
	return lines.join(u'\n');
}

QString Apply(const std::vector<Rule> &rules, const QString &url) {
	auto parsed = QUrl(url);
	if (!parsed.isValid() || parsed.host().isEmpty()) {
		return url;
	}
	const auto host = parsed.host().toLower();
	for (const auto &rule : rules) {
		if (const auto subdomain = Subdomain(rule.from, host)) {
			parsed.setHost(IsWildcard(rule.to)
				? (*subdomain + rule.to.mid(2))
				: rule.to);
			return parsed.toString();
		}
	}
	return url;
}

OpenParseResult ParseOpen(const QString &text) {
	static const auto kSpaces = QRegularExpression(u"\\s+"_q);
	auto result = OpenParseResult();
	const auto lines = text.split(u'\n');
	for (auto i = 0; i != int(lines.size()); ++i) {
		auto parts = lines[i].split(kSpaces, Qt::SkipEmptyParts);
		if (parts.isEmpty()) {
			continue;
		}
		auto rule = OpenRule();
		const auto from = parts.takeFirst();
		rule.from = (from == u"*"_q) ? from : NormalizeHost(from);
		if (!parts.isEmpty() && parts.front() == u">"_q) {
			rule.to = (parts.size() > 1) ? NormalizeHost(parts[1]) : QString();
			if (rule.to.isEmpty()
				|| (rule.from == u"*"_q)
				|| (IsWildcard(rule.to) && !IsWildcard(rule.from))) {
				return { .invalidLine = i + 1 };
			}
			parts = parts.mid(2);
		}
		rule.parameters = parts;
		if (rule.from.isEmpty()
			|| (rule.to.isEmpty() && rule.parameters.isEmpty())
			|| !ranges::all_of(rule.parameters, ValidParameter)) {
			return { .invalidLine = i + 1 };
		}
		result.rules.push_back(std::move(rule));
	}
	return result;
}

QString FormatOpen(const std::vector<OpenRule> &rules) {
	auto lines = QStringList();
	lines.reserve(int(rules.size()));
	for (const auto &rule : rules) {
		auto parts = QStringList{ rule.from };
		if (!rule.to.isEmpty()) {
			parts << u">"_q << rule.to;
		}
		parts += rule.parameters;
		lines.push_back(parts.join(u' '));
	}
	return lines.join(u'\n');
}

QString ApplyOpen(const std::vector<OpenRule> &rules, const QString &url) {
	auto parsed = QUrl(url);
	if (!parsed.isValid() || parsed.host().isEmpty()) {
		return url;
	}
	const auto host = parsed.host().toLower();
	auto changed = false;
	auto parameters = QStringList();
	for (const auto &rule : rules) {
		const auto subdomain = (rule.from == u"*"_q)
			? std::make_optional(QString())
			: Subdomain(rule.from, host);
		if (!subdomain) {
			continue;
		}
		if (!changed && !rule.to.isEmpty()) {
			parsed.setHost(IsWildcard(rule.to)
				? (*subdomain + rule.to.mid(2))
				: rule.to);
			changed = true;
		}
		parameters += rule.parameters;
	}
	if (!parameters.isEmpty() && parsed.hasQuery()) {
		const auto items = parsed.query(QUrl::FullyEncoded).split(u'&');
		auto kept = QStringList();
		for (const auto &item : items) {
			const auto name = QUrl::fromPercentEncoding(
				item.section(u'=', 0, 0).toUtf8());
			if (!Removes(parameters, name)) {
				kept.push_back(item);
			}
		}
		if (kept.size() != items.size()) {
			parsed.setQuery(kept.isEmpty() ? QString() : kept.join(u'&'));
			changed = true;
		}
	}
	return changed ? parsed.toString() : url;
}

} // namespace AyuFeatures::LinkPreviewRules
