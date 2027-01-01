// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Radolyn, 2026
#include "ayu/features/translator/implementations/openai.h"

#include "ayu/ayu_settings.h"
#include "ayu/features/translator/html_parser.h"

#include <QtCore/QJsonDocument>
#include <QtNetwork/QNetworkReply>
#include <QtNetwork/QNetworkRequest>

namespace Ayu::Translator {
namespace {

// A model that thinks first needs much longer than a translation service.
// The int overload would pull QDnsLookup into the Windows link.
constexpr auto kRequestTimeout = std::chrono::seconds(60);

[[nodiscard]] const OpenAiConfig &SavedConfig() {
	return AyuSettings::getInstance().openAiTranslationSettings().config();
}

} // namespace

OpenAITranslator &OpenAITranslator::Instance() {
	static const auto instance = new OpenAITranslator();
	return *instance;
}

OpenAITranslator::OpenAITranslator(QObject *parent)
: MultiThreadTranslator(parent) {
}

void OpenAITranslator::startTranslation(const StartTranslationArgs &args) {
	const auto config = SavedConfig();
	const auto endpoint = ParseOpenAiEndpoint(config.url);
	const auto toLang = args.parsedData.toLang.trimmed();
	if (!endpoint || toLang.isEmpty()) {
		args.onFail();
		return;
	}
	const auto count = int(args.parsedData.texts.size());
	if (config.textOnly || count < 2) {
		MultiThreadTranslator::startTranslation(args);
		return;
	}
	const auto texts = ranges::views::all(
		args.parsedData.texts
	) | ranges::views::transform(&TextWithEntities::text) | ranges::to_vector;
	const auto body = OpenAiBatchBody(config, endpoint->api, texts, toLang);
	send(config, endpoint->url, body, [=](OpenAiReply reply) {
		if (reply.refused) {
			args.onFail();
			return;
		}
		auto result = std::vector<TextWithEntities>();
		auto missing = std::vector<int>();
		for (const auto &text : ParseOpenAiBatch(reply.text, count)) {
			if (text.isEmpty()) {
				missing.push_back(int(result.size()));
			}
			result.push_back(Html::HtmlToEntities(text));
		}
		if (missing.empty()) {
			args.onSuccess(result);
			return;
		}

		// The model lost some of the messages, so they go out one by one.
		auto rest = args;
		rest.parsedData.texts = ranges::views::all(
			missing
		) | ranges::views::transform([&](int index) {
			return args.parsedData.texts[index];
		}) | ranges::to_vector;
		rest.onSuccess = [=](const std::vector<TextWithEntities> &list) {
			auto full = result;
			for (auto i = 0; i != int(missing.size()); ++i) {
				full[missing[i]] = list[i];
			}
			args.onSuccess(full);
		};
		if (int(missing.size()) < count) {
			rest.onFail = [=] { args.onSuccess(result); };
		}
		MultiThreadTranslator::startTranslation(rest);
	});
}

QPointer<QNetworkReply> OpenAITranslator::startSingleTranslation(
		const MultiThreadArgs &args) {
	return test(
		SavedConfig(),
		args.parsedData.text.text,
		args.parsedData.toLang.trimmed(),
		[=](OpenAiReply reply) {
			if (reply.error.isEmpty()) {
				args.onSuccess(Html::HtmlToEntities(reply.text));
			} else if (reply.temporary) {
				args.onFail();
			} else {
				args.onGiveUp();
			}
		});
}

QPointer<QNetworkReply> OpenAITranslator::test(
		const OpenAiConfig &config,
		const QString &text,
		const QString &toLang,
		Fn<void(OpenAiReply)> done) {
	const auto endpoint = ParseOpenAiEndpoint(config.url);
	if (!endpoint) {
		return nullptr;
	}
	return send(
		config,
		endpoint->url,
		OpenAiTextBody(config, endpoint->api, text, toLang),
		std::move(done));
}

QPointer<QNetworkReply> OpenAITranslator::send(
		const OpenAiConfig &config,
		const QUrl &url,
		const QByteArray &body,
		Fn<void(OpenAiReply)> done) {
	auto request = QNetworkRequest(url);
	request.setAttribute(
		QNetworkRequest::RedirectPolicyAttribute,
		QNetworkRequest::SameOriginRedirectPolicy);
	request.setTransferTimeout(kRequestTimeout);
	request.setHeader(
		QNetworkRequest::UserAgentHeader,
		RandomDesktopUserAgent());
	request.setHeader(
		QNetworkRequest::ContentTypeHeader,
		u"application/json"_q);
	request.setRawHeader("Accept", "application/json");
	if (!config.apiKey.isEmpty()) {
		request.setRawHeader(
			"Authorization",
			"Bearer " + config.apiKey.toUtf8());
	}

	const auto reply = _nam.post(request, body);
	connect(reply, &QNetworkReply::finished, reply, [=] {
		reply->deleteLater();
		const auto error = reply->error();
		const auto body = reply->readAll();
		auto result = ParseOpenAiReply(body);
		if (error != QNetworkReply::NoError) {
			const auto status = reply->attribute(
				QNetworkRequest::HttpStatusCodeAttribute).toInt();
			const auto known = !body.isEmpty()
				&& QJsonDocument::fromJson(body).isObject();
			const auto timeout = (error == QNetworkReply::OperationCanceledError);
			result.text = QString();
			result.refused = true;
			result.temporary = status
				? (status == 429 || status >= 500)
				: !timeout;
			result.error = known ? result.error : reply->errorString();
			if (status) {
				result.error = u"HTTP %1: "_q.arg(status) + result.error;
			}
		}
		done(std::move(result));
	});
	return reply;
}

} // namespace Ayu::Translator
