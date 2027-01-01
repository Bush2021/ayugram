// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Bush2021, 2027
#include "ayu/ui/boxes/openai_translation_box.h"

#include "ayu/ayu_settings.h"
#include "ayu/features/translator/implementations/openai.h"
#include "core/application.h"
#include "core/core_settings.h"
#include "lang/lang_keys.h"
#include "spellcheck/spellcheck_types.h"
#include "ui/layers/generic_box.h"
#include "ui/vertical_list.h"
#include "ui/widgets/buttons.h"
#include "ui/widgets/checkbox.h"
#include "ui/widgets/fields/input_field.h"
#include "ui/widgets/fields/password_input.h"
#include "ui/widgets/labels.h"
#include "ui/wrap/slide_wrap.h"

#include "styles/style_boxes.h"
#include "styles/style_layers.h"
#include "styles/style_widgets.h"

#include <QtNetwork/QNetworkReply>

namespace Ui {
namespace {

using namespace Ayu::Translator;

[[nodiscard]] object_ptr<InputField> MakeMultiline(
		not_null<QWidget*> parent,
		rpl::producer<QString> placeholder,
		const QString &value,
		int lines) {
	auto result = object_ptr<InputField>(
		parent,
		st::defaultInputField,
		InputField::Mode::MultiLine,
		std::move(placeholder),
		value);
	result->setSubmitSettings(InputField::SubmitSettings::None);
	result->setMinHeight(result->st().heightMin * lines);
	result->setMaxHeight(result->st().heightMin * 8);
	return result;
}

struct ApiKeyField {
	not_null<PasswordInput*> input;
	Fn<void(bool)> setShown;
};

[[nodiscard]] ApiKeyField AddApiKey(
		not_null<GenericBox*> box,
		const QString &value) {
	const auto wrap = box->addRow(object_ptr<RpWidget>(box));
	const auto field = CreateChild<PasswordInput>(
		wrap,
		st::defaultInputField,
		tr::ayu_OpenAiTranslationApiKey(),
		value);
	const auto toggle = CreateChild<LinkButton>(
		wrap,
		tr::lng_usernames_activate_confirm(tr::now));
	const auto setShown = [=](bool show) {
		field->setEchoMode(show ? QLineEdit::Normal : QLineEdit::Password);
		toggle->setText(show
			? tr::lng_usernames_deactivate_confirm(tr::now)
			: tr::lng_usernames_activate_confirm(tr::now));
	};
	setShown(false);
	toggle->setClickedCallback([=] {
		setShown(field->echoMode() == QLineEdit::Password);
	});
	rpl::combine(
		wrap->widthValue(),
		toggle->widthValue()
	) | rpl::on_next([=](int width, int toggleWidth) {
		field->resize(std::max(width - toggleWidth, 0), field->height());
		field->move(0, 0);
		toggle->moveToRight(
			0,
			(field->height() - toggle->height()) / 2,
			width);
		wrap->resize(width, field->height());
	}, wrap->lifetime());
	return { field, setShown };
}

[[nodiscard]] SlideWrap<VerticalLayout> *AddSlide(
		not_null<GenericBox*> box) {
	return box->addRow(
		object_ptr<SlideWrap<VerticalLayout>>(
			box,
			object_ptr<VerticalLayout>(box)),
		style::margins());
}

} // namespace

void OpenAiTranslationBox(not_null<GenericBox*> box) {
	const auto settings = &AyuSettings::getInstance()
		.openAiTranslationSettings();
	const auto &current = settings->config();
	const auto container = box->verticalLayout();
	box->setTitle(tr::ayu_OpenAiTranslationSettings());
	box->setWidth(st::boxWideWidth);

	const auto url = box->addRow(object_ptr<InputField>(
		box,
		st::defaultInputField,
		tr::ayu_OpenAiTranslationApiUrl(),
		current.url));
	url->setInputMethodHints(Qt::ImhUrlCharactersOnly
		| Qt::ImhNoAutoUppercase
		| Qt::ImhNoPredictiveText);
	const auto endpointValue = [=] {
		return rpl::single(rpl::empty) | rpl::then(
			url->changes()
		) | rpl::map([=] {
			const auto text = url->getLastText().trimmed();
			return ParseOpenAiEndpoint(
				text.isEmpty() ? OpenAiConfig::DefaultUrl() : text);
		});
	};
	AddDividerText(container, endpointValue(
	) | rpl::map([](const std::optional<OpenAiEndpoint> &endpoint) {
		return endpoint
			? tr::ayu_OpenAiTranslationApiUrlAbout(
				tr::now,
				lt_url,
				endpoint->url.toString())
			: tr::ayu_OpenAiTranslationApiUrlInvalid(tr::now);
	}));

	const auto [apiKey, setApiKeyShown] = AddApiKey(box, current.apiKey);
	const auto model = box->addRow(object_ptr<InputField>(
		box,
		st::defaultInputField,
		tr::ayu_OpenAiTranslationModel(),
		current.model));
	model->setInputMethodHints(Qt::ImhLatinOnly
		| Qt::ImhNoAutoUppercase
		| Qt::ImhNoPredictiveText);

	AddSkip(container);
	const auto textOnly = box->addRow(object_ptr<Checkbox>(
		box,
		tr::ayu_OpenAiTranslationTextOnly(tr::now),
		current.textOnly,
		st::defaultBoxCheckbox));
	AddSkip(container);
	AddDividerText(container, tr::ayu_OpenAiTranslationTextOnlyAbout());

	const auto instructionsWrap = AddSlide(box);
	const auto instructions = instructionsWrap->entity()->add(
		MakeMultiline(
			box,
			tr::ayu_OpenAiTranslationInstructions(),
			current.instructions,
			4),
		st::boxRowPadding);
	AddDividerText(
		instructionsWrap->entity(),
		tr::ayu_OpenAiTranslationInstructionsAbout(
			lt_to,
			rpl::single(u"{to}"_q),
			lt_to_code,
			rpl::single(u"{to_code}"_q)));
	instructionsWrap->toggleOn(
		textOnly->checkedValue() | rpl::map(!rpl::mappers::_1),
		anim::type::instant);

	const auto templateWrap = AddSlide(box);
	const auto messageTemplate = templateWrap->entity()->add(
		MakeMultiline(
			box,
			tr::ayu_OpenAiTranslationTemplate(),
			current.messageTemplate,
			1),
		st::boxRowPadding);
	AddDividerText(
		templateWrap->entity(),
		tr::ayu_OpenAiTranslationTemplateAbout(
			lt_text,
			rpl::single(u"{text}"_q),
			lt_to,
			rpl::single(u"{to}"_q),
			lt_to_code,
			rpl::single(u"{to_code}"_q)));
	templateWrap->toggleOn(textOnly->checkedValue(), anim::type::instant);

	const auto parameters = box->addRow(MakeMultiline(
		box,
		tr::ayu_OpenAiTranslationParameters(),
		current.parameters,
		2));
	AddDividerText(container, tr::ayu_OpenAiTranslationParametersAbout(
		lt_example,
		endpointValue(
		) | rpl::map([](const std::optional<OpenAiEndpoint> &endpoint) {
			return (endpoint && endpoint->api == OpenAiApi::Responses)
				? u"{\"reasoning\": {\"effort\": \"none\"}}"_q
				: u"{\"reasoning_effort\": \"none\"}"_q;
		})));

	const auto collect = [=] {
		return OpenAiConfig{
			.url = url->getLastText(),
			.apiKey = apiKey->getLastText(),
			.model = model->getLastText(),
			.textOnly = textOnly->checked(),
			.instructions = instructions->getLastText(),
			.messageTemplate = messageTemplate->getLastText(),
			.parameters = parameters->getLastText(),
		}.normalized();
	};
	const auto validate = [=](const OpenAiConfig &config) {
		if (!ParseOpenAiEndpoint(config.url)) {
			url->showError();
			return false;
		} else if (!ParseOpenAiParameters(config.parameters)) {
			parameters->showError();
			box->showToast(
				tr::ayu_OpenAiTranslationParametersInvalid(tr::now));
			return false;
		}
		return true;
	};

	AddSkip(container);
	const auto test = box->addRow(object_ptr<LinkButton>(
		box,
		tr::ayu_OpenAiTranslationTest(tr::now)));
	const auto result = box->addRow(object_ptr<FlatLabel>(
		box,
		QString(),
		st::boxLabel));
	const auto showResult = [=](const QString &text, bool error) {
		result->setTextColorOverride(error
			? st::boxTextFgError->c
			: std::optional<QColor>());
		result->setText(text);
		box->scrollToWidget(result);
	};
	const auto running = box->lifetime().make_state<
		QPointer<QNetworkReply>>();
	test->setClickedCallback([=] {
		const auto config = collect();
		if (!validate(config)) {
			return;
		} else if (const auto was = running->data()) {
			was->abort();
		}
		const auto to = Core::App().settings().translateTo();
		const auto text = (to.twoLetterCode() == u"en"_q)
			? u"Guten Morgen! Wie geht es dir?"_q
			: u"Good morning! How are you?"_q;
		const auto started = crl::now();
		showResult(tr::ayu_OpenAiTranslationTesting(tr::now), false);
		*running = OpenAITranslator::Instance().test(
			config,
			text,
			to.twoLetterCode(),
			crl::guard(result, [=](OpenAiReply reply) {
				if (!reply.error.isEmpty()) {
					showResult(reply.error, true);
					return;
				}
				const auto seconds = (crl::now() - started) / 1000.;
				showResult(tr::ayu_OpenAiTranslationTestDone(
					tr::now,
					lt_text,
					reply.text,
					lt_seconds,
					QString::number(seconds, 'f', 1)), false);
			}));
	});

	box->setFocusCallback([=] {
		url->setFocusFast();
	});
	box->addLeftButton(tr::ayu_BoxActionReset(), [=] {
		const auto defaults = OpenAiConfig();
		url->setText(defaults.url);
		apiKey->setText(defaults.apiKey);
		setApiKeyShown(false);
		model->setText(defaults.model);
		textOnly->setChecked(defaults.textOnly);
		instructions->setText(defaults.instructions);
		messageTemplate->setText(defaults.messageTemplate);
		parameters->setText(defaults.parameters);
	});
	box->addButton(tr::lng_settings_save(), [=] {
		const auto config = collect();
		if (validate(config)) {
			settings->apply(config);
			box->closeBox();
		}
	});
	box->addButton(tr::lng_cancel(), [=] {
		box->closeBox();
	});
}

} // namespace Ui
