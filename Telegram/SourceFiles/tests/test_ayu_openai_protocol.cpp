// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Bush2021, 2027
#include "ayu/features/translator/openai_protocol.h"
#include "base/basic_types.h"
#include "tests/test_named_checks.h"

#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>

namespace {

using namespace Ayu::Translator;
using Test::NamedChecks::FirstFailure;

[[nodiscard]] QString Same(
		const char *what,
		const QString &got,
		const QString &expected) {
	return (got == expected)
		? QString()
		: u"%1 is \"%2\" instead of \"%3\""_q.arg(what, got, expected);
}

[[nodiscard]] QString True(const char *what, bool value) {
	return value ? QString() : QString::fromLatin1(what);
}

[[nodiscard]] QJsonObject Parse(const QByteArray &body) {
	return QJsonDocument::fromJson(body).object();
}

[[nodiscard]] QString Address(const char *url) {
	const auto parsed = ParseOpenAiEndpoint(QString::fromLatin1(url));
	return !parsed
		? u"refused"_q
		: ((parsed->api == OpenAiApi::Responses ? u"R "_q : u"C "_q)
			+ parsed->url.toString());
}

[[nodiscard]] QString Endpoints() {
	return FirstFailure({
		Same("OpenAI", Address("https://api.openai.com"),
			u"R https://api.openai.com/v1/responses"_q),
		Same("OpenAI chat", Address("api.openai.com/v1/chat/completions/"),
			u"C https://api.openai.com/v1/chat/completions"_q),
		Same("DeepSeek", Address("https://api.deepseek.com"),
			u"C https://api.deepseek.com/v1/chat/completions"_q),
		Same("Qwen", Address("https://x.aliyuncs.com/compatible-mode/v1"),
			u"C https://x.aliyuncs.com/compatible-mode/v1/chat/completions"_q),
		Same("full path", Address("https://a.b/api/v3/responses?v=1"),
			u"R https://a.b/api/v3/responses?v=1"_q),
		Same("local", Address("http://localhost:11434"),
			u"C http://localhost:11434/v1/chat/completions"_q),
		Same("local IPv6", Address("http://[::1]:80/v1"),
			u"C http://[::1]:80/v1/chat/completions"_q),
		Same("plain HTTP", Address("http://api.deepseek.com"), u"refused"_q),
		Same("other scheme", Address("ftp://localhost"), u"refused"_q),
		Same("no host", Address("https://"), u"refused"_q),
	});
}

[[nodiscard]] QString Parameters() {
	auto config = OpenAiConfig();
	config.textOnly = true;
	config.model = u"qwen-mt-flash"_q;
	config.parameters = u"{\"translation_options\": {\"source_lang\": "
		"\"auto\", \"target_lang\": \"{to_code}\", \"domains\": [\"{to}\"]},"
		"\"stream\": null, \"enable_thinking\": false}"_q;
	const auto body = Parse(OpenAiTextBody(
		config,
		OpenAiApi::ChatCompletions,
		u"Keep {to} \"as is\""_q,
		u"zh"_q));
	const auto messages = body.value(u"messages"_q).toArray();
	const auto options = body.value(u"translation_options"_q).toObject();
	return FirstFailure({
		True("one message", messages.size() == 1),
		Same("role", messages[0][u"role"_q].toString(), u"user"_q),
		Same("text", messages[0][u"content"_q].toString(),
			u"Keep {to} \"as is\""_q),
		Same("code", options.value(u"target_lang"_q).toString(), u"zh"_q),
		Same("name", options.value(u"domains"_q)[0].toString(), u"Chinese"_q),
		True("null removes", !body.contains(u"stream"_q)),
		True("added", body.value(u"enable_thinking"_q) == false),
		True("empty is fine", ParseOpenAiParameters(u" "_q).has_value()),
		True("array is refused", !ParseOpenAiParameters(u"[1]"_q)),
		True("broken is refused", !ParseOpenAiParameters(u"{\"a\":"_q)),
	});
}

[[nodiscard]] QString Template() {
	auto config = OpenAiConfig();
	config.textOnly = true;
	config.messageTemplate = u"Into {to}:\n{text}"_q;
	const auto body = Parse(OpenAiTextBody(
		config,
		OpenAiApi::ChatCompletions,
		u"Hi {to}"_q,
		u"fr"_q));
	config.messageTemplate = u"Into {to}"_q;
	return FirstFailure({
		Same("text", body[u"messages"_q][0][u"content"_q].toString(),
			u"Into French:\nHi {to}"_q),
		Same("without the text", config.normalized().messageTemplate,
			u"{text}"_q),
	});
}

[[nodiscard]] QString Batch() {
	const auto texts = std::vector<QString>(11, u"a\n\"b\""_q);
	const auto chat = Parse(OpenAiBatchBody(
		OpenAiConfig(),
		OpenAiApi::ChatCompletions,
		texts,
		u"de"_q));
	const auto sent = chat[u"messages"_q][1][u"content"_q].toString();
	const auto responses = Parse(OpenAiBatchBody(
		OpenAiConfig(),
		OpenAiApi::Responses,
		texts,
		u"de"_q));
	const auto back = ParseOpenAiBatch(sent, 12);
	const auto wrapped = ParseOpenAiBatch(
		u"Sure:\n```json\n{\"2\": \"zwei\", \"1\": 5}\n```"_q,
		2);
	return FirstFailure({
		Same("system role", chat[u"messages"_q][0][u"role"_q].toString(),
			u"system"_q),
		True("language name", chat[u"messages"_q][0][u"content"_q].toString(
			).contains(u"German"_q)),
		True("order", sent.indexOf(u"\"2\""_q) < sent.indexOf(u"\"10\""_q)),
		Same("last", back[10], u"a\n\"b\""_q),
		Same("missing", back[11], QString()),
		Same("wrapped", wrapped[1], u"zwei"_q),
		Same("not a string", wrapped[0], QString()),
		Same("not JSON", ParseOpenAiBatch(u"Hallo"_q, 1)[0], QString()),
		Same("input", responses[u"input"_q][0][u"content"_q][0][
			u"text"_q].toString(), sent),
		True("not stored", responses.value(u"store"_q) == false),
	});
}

[[nodiscard]] QString Replies() {
	const auto text = [](const char *body) {
		return ParseOpenAiReply(body).text;
	};
	const auto error = [](const char *body) {
		const auto reply = ParseOpenAiReply(body);
		return reply.text.isEmpty() ? reply.error : u"text"_q;
	};
	return FirstFailure({
		Same("chat", text(R"({"error":null,"choices":[{"finish_reason":"stop",
			"message":{"content":"Hallo"}}]})"), u"Hallo"_q),
		Same("thinking", text(R"({"choices":[{"message":{"content":
			"<think>\nhm\n</think>\n\nHallo"}}]})"), u"Hallo"_q),
		Same("thinking without a start", text(R"({"choices":[{"message":
			{"content":"hm\n</think>\n\nHallo"}}]})"), u"Hallo"_q),
		Same("status beside the text", text(R"({"message":"Success",
			"choices":[{"message":{"content":"Hallo"}}]})"), u"Hallo"_q),
		Same("filtered", error(R"({"choices":[{"finish_reason":
			"content_filter","message":{"content":"Hal"}}]})"),
			u"The answer was cut off."_q),
		Same("responses", text(R"({"status":"completed","output":[
			{"type":"reasoning","content":[{"type":"reasoning_text",
			"text":"hm"}]},{"type":"message","content":[
			{"type":"output_text","text":"Hallo"}]}]})"), u"Hallo"_q),
		Same("chat stream", text("data: {\"choices\":[{\"delta\":"
			"{\"content\":\"Hal\"}}]}\r\n\r\ndata: {\"choices\":[{\"delta\":"
			"{\"content\":\"lo\"}}]}\n\ndata: {\"choices\":[]}\n\n"
			"data: [DONE]\n\n"), u"Hallo"_q),
		Same("responses stream", text("event: response.output_text.delta\n"
			"data: {\"type\":\"response.output_text.delta\","
			"\"delta\":\"Hal\"}\n\ndata: {\"type\":\"response.completed\","
			"\"response\":{\"status\":\"completed\",\"output\":[{\"type\":"
			"\"message\",\"content\":[{\"text\":\"Hallo\"}]}]}}\n\n"),
			u"Hallo"_q),
		Same("error", error(R"({"error":{"message":"Bad key"}})"),
			u"Bad key"_q),
		Same("error text", error(R"({"error":"Bad key"})"), u"Bad key"_q),
		Same("other error", error(R"({"detail":"Bad key"})"), u"Bad key"_q),
		Same("stream error", error("data: {\"type\":\"response.failed\","
			"\"response\":{\"error\":{\"message\":\"Bad key\"}}}\n"),
			u"Bad key"_q),
		Same("cut", error(R"({"choices":[{"finish_reason":"length",
			"message":{"content":"Hal"}}]})"), u"The answer was cut off."_q),
		Same("cut stream", error("data: {\"choices\":[{\"finish_reason\":"
			"\"length\",\"delta\":{\"content\":\"Hal\"}}]}\n"),
			u"The answer was cut off."_q),
		Same("no text", error("<html></html>"),
			u"The answer has no text."_q),
	});
}

[[nodiscard]] QString Legacy() {
	const auto url = [](const QString &was) {
		return OpenAiConfig::FromLegacy(u"m"_q, was, QString(), QString()).url;
	};
	const auto custom = OpenAiConfig::FromLegacy(
		QString(),
		QString(),
		u"Be casual."_q,
		u"Into {to}: {messages_json}"_q);
	const auto plain = OpenAiConfig::FromLegacy(
		u"m"_q,
		u"https://api.openai.com"_q,
		QString(),
		QString());
	return FirstFailure({
		Same("OpenAI", url(u"https://api.openai.com"_q),
			u"https://api.openai.com"_q),
		Same("bare address", url(u"proxy.example/v1/"_q),
			u"https://proxy.example/v1/responses"_q),
		Same("bare host", url(u"http://localhost:1234"_q),
			u"http://localhost:1234/v1/responses"_q),
		Same("full address", url(u"https://a.b/v1/chat/completions"_q),
			u"https://a.b/v1/chat/completions"_q),
		Same("prompts", custom.instructions,
			u"Be casual.\n\nInto {to}: the messages of the user"_q),
		Same("default model", custom.model, OpenAiConfig::DefaultModel()),
		Same("default prompts", plain.instructions,
			OpenAiConfig::DefaultInstructions()),
	});
}

} // namespace

int main(int, char *[]) {
	return Test::NamedChecks::Run({
		{ "endpoints", Endpoints },
		{ "parameters", Parameters },
		{ "template", Template },
		{ "batch", Batch },
		{ "replies", Replies },
		{ "legacy settings", Legacy },
	});
}
