// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Radolyn, 2026
#pragma once

#include "ayu/features/translator/implementations/base.h"
#include "ayu/features/translator/openai_protocol.h"

#include <QtNetwork/QNetworkAccessManager>

namespace Ayu::Translator {

// Any service with the Chat Completions or the Responses API of OpenAI.
class OpenAITranslator final : public MultiThreadTranslator {
	Q_OBJECT

public:
	static OpenAITranslator &Instance();

	[[nodiscard]] int getConcurrencyLimit() const override { return 4; }

	// Sends several messages in one request when the model can take them.
	void startTranslation(const StartTranslationArgs &args) override;

	[[nodiscard]] QPointer<QNetworkReply> startSingleTranslation(
		const MultiThreadArgs &args) override;

	// Translates one text with settings that may not be saved yet.
	QPointer<QNetworkReply> test(
		const OpenAiConfig &config,
		const QString &text,
		const QString &toLang,
		Fn<void(OpenAiReply)> done);

private:
	explicit OpenAITranslator(QObject *parent = nullptr);

	QPointer<QNetworkReply> send(
		const OpenAiConfig &config,
		const QUrl &url,
		const QByteArray &body,
		Fn<void(OpenAiReply)> done);

	QNetworkAccessManager _nam;

};

} // namespace Ayu::Translator
