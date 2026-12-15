// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Radolyn, 2026
#include "ayu/ayu_infra.h"

#include "ayu/data/ayu_database.h"
#include "ayu/features/translator/ayu_translator.h"
#include "ayu/ayu_lang.h"
#include "ayu/ayu_settings.h"
#include "ayu/ayu_ui_settings.h"
#include "ayu/ayu_worker.h"
#include "core/update_checker.h"
#include "lang/lang_instance.h"
#include "ui/chat/chat_style_radius.h"

#ifdef Q_OS_WIN
#include "ayu/utils/windows_utils.h"
#endif // Q_OS_WIN

namespace AyuInfra {
namespace {

void InitLang() {
	const auto id = Lang::GetInstance().id();
	const auto baseId = Lang::GetInstance().baseId();
	if (id.isEmpty()) {
		LOG(("Language is not loaded"));
		return;
	}
	AyuLanguage::init();
	AyuLanguage::currentInstance()->fetchLanguage(id, baseId);
}

void InitUiSettings() {
	const auto &settings = AyuSettings::getInstance();

	AyuUiSettings::setMonoFont(settings.monoFont());
	AyuUiSettings::setWideMultiplier(settings.wideMultiplier());
	AyuUiSettings::setMaterialSwitches(settings.materialSwitches());
	AyuUiSettings::setAvatarCorners(settings.avatarCorners());
	AyuUiSettings::setCjkSpacing(settings.cjkSpacingInMessages());
	Ui::SetAppliedBubbleRadius(settings.messageBubbleRadius());
}

void InitDatabase() {
	AyuDatabase::initialize();
}

void InitWorker() {
	AyuWorker::initialize();
}

void InitTranslator() {
	Ayu::Translator::TranslateManager::init();
}

void InitIcon() {
#ifdef Q_OS_WIN
	reloadAppIconFromTaskBar();
#endif
}

// Every package is signed for the stable channel, so the check before
// installing cannot refuse a package fetched for another channel. The
// channel changes from Settings, a reset and an imported backup alike.
void InitUpdateChannel() {
	if (Core::UpdaterDisabled()) {
		return;
	}
	static auto lifetime = rpl::lifetime();
	AyuSettings::getInstance().updateChannelValue(
	) | rpl::distinct_until_changed(
	) | rpl::skip(1) | rpl::on_next([] {
		Core::UpdateChecker().discardPending();
	}, lifetime);
}

} // namespace

void init() {
	InitLang();
	InitDatabase();
	InitUiSettings();
	InitIcon();
	InitWorker();
	InitTranslator();
	InitUpdateChannel();
}

} // namespace AyuInfra
