// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Bush2021, 2027
#pragma once

#include "ayu/features/translator/openai_config.h"

#include <QtCore/QByteArray>
#include <QtCore/QJsonObject>
#include <QtCore/QUrl>

#include <optional>
#include <vector>

namespace Ayu::Translator {

enum class OpenAiApi {
	ChatCompletions,
	Responses,
};

struct OpenAiEndpoint {
	QUrl url;
	OpenAiApi api = OpenAiApi::ChatCompletions;
};

struct OpenAiReply {
	QString text;
	QString error;
	bool refused = false; // the service reported the error, not this app
	bool temporary = false; // the same request may work a little later
};

[[nodiscard]] std::optional<OpenAiEndpoint> ParseOpenAiEndpoint(
	const QString &url);

// Empty text gives an empty object, anything but a JSON object gives nothing.
[[nodiscard]] std::optional<QJsonObject> ParseOpenAiParameters(
	const QString &text);

[[nodiscard]] QByteArray OpenAiTextBody(
	const OpenAiConfig &config,
	OpenAiApi api,
	const QString &text,
	const QString &toLang);
[[nodiscard]] QByteArray OpenAiBatchBody(
	const OpenAiConfig &config,
	OpenAiApi api,
	const std::vector<QString> &texts,
	const QString &toLang);

// Reads an answer of both APIs, sent whole or as a stream of events.
[[nodiscard]] OpenAiReply ParseOpenAiReply(const QByteArray &body);

// Messages that the answer lacks stay empty.
[[nodiscard]] std::vector<QString> ParseOpenAiBatch(
	const QString &text,
	int count);

} // namespace Ayu::Translator
