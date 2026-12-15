// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Bush2021, 2026
#include "ayu/ui/boxes/link_preview_rules_box.h"

#include "ayu/ayu_settings.h"
#include "ayu/features/link_preview/link_preview_rules.h"
#include "lang/lang_keys.h"
#include "ui/layers/generic_box.h"
#include "ui/vertical_list.h"
#include "ui/widgets/fields/input_field.h"

#include "styles/style_layers.h"
#include "styles/style_widgets.h"

namespace Ui {
namespace {

namespace Rules = AyuFeatures::LinkPreviewRules;

void FillRulesBox(
		not_null<Ui::GenericBox*> box,
		rpl::producer<QString> title,
		rpl::producer<QString> about,
		const QString &current,
		const QString &defaults,
		Fn<int(const QString &)> save) {
	box->setTitle(std::move(title));
	box->setWidth(st::boxWideWidth);

	const auto field = box->addRow(object_ptr<Ui::InputField>(
		box,
		st::defaultInputField,
		Ui::InputField::Mode::MultiLine,
		tr::ayu_LinkPreviewRulesPlaceholder(),
		current));
	field->setSubmitSettings(Ui::InputField::SubmitSettings::None);
	field->setMinHeight(field->st().heightMin * 4);
	field->setMaxHeight(field->st().heightMin * 10);
	Ui::AddDividerText(box->verticalLayout(), std::move(about));

	const auto submit = [=] {
		if (const auto invalidLine = save(field->getLastText())) {
			field->showError();
			box->showToast(tr::ayu_LinkPreviewRulesInvalidLine(
				tr::now,
				lt_line,
				QString::number(invalidLine)));
			return;
		}
		box->closeBox();
	};

	box->setFocusCallback([=] {
		field->setFocusFast();
	});
	box->addLeftButton(tr::ayu_BoxActionReset(), [=] {
		field->setText(defaults);
	});
	box->addButton(tr::lng_settings_save(), submit);
	box->addButton(tr::lng_cancel(), [=] {
		box->closeBox();
	});
}

} // namespace

void LinkPreviewRulesBox(not_null<Ui::GenericBox*> box) {
	FillRulesBox(
		box,
		tr::ayu_LinkPreviewRules(),
		tr::ayu_LinkPreviewRulesAbout(),
		Rules::Format(AyuSettings::getInstance().linkPreviewRules()),
		Rules::Format(Rules::Defaults()),
		[](const QString &text) {
			auto parsed = Rules::Parse(text);
			if (!parsed.invalidLine) {
				AyuSettings::getInstance().setLinkPreviewRules(
					std::move(parsed.rules));
			}
			return parsed.invalidLine;
		});
}

void LinkOpenRulesBox(not_null<Ui::GenericBox*> box) {
	FillRulesBox(
		box,
		tr::ayu_LinkOpenRules(),
		tr::ayu_LinkOpenRulesAbout(),
		Rules::FormatOpen(AyuSettings::getInstance().linkOpenRules()),
		QString(),
		[](const QString &text) {
			auto parsed = Rules::ParseOpen(text);
			if (!parsed.invalidLine) {
				AyuSettings::getInstance().setLinkOpenRules(
					std::move(parsed.rules));
			}
			return parsed.invalidLine;
		});
}

} // namespace Ui
