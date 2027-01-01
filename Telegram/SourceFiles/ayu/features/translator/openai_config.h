// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Bush2021, 2027
#pragma once

#include <QtCore/QString>

namespace Ayu::Translator {

struct OpenAiConfig {
	[[nodiscard]] static QString DefaultUrl();
	[[nodiscard]] static QString DefaultModel();
	[[nodiscard]] static QString DefaultInstructions();
	[[nodiscard]] static QString DefaultMessageTemplate();

	// Settings written before the request format was reworked.
	[[nodiscard]] static OpenAiConfig FromLegacy(
		const QString &model,
		const QString &url,
		const QString &systemPrompt,
		const QString &promptTemplate);

	// Trims the values and puts the defaults in place of empty ones.
	[[nodiscard]] OpenAiConfig normalized() const;

	QString url = DefaultUrl();
	QString apiKey;
	QString model = DefaultModel();
	bool textOnly = false; // for models made only for translation
	QString instructions = DefaultInstructions();
	QString messageTemplate = DefaultMessageTemplate();
	QString parameters;

	friend bool operator==(
		const OpenAiConfig &,
		const OpenAiConfig &) = default;
};

} // namespace Ayu::Translator
