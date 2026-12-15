// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Radolyn, 2026
#ifdef Q_OS_WIN

#include "ayu/utils/windows_utils.h"

#include "ayu/ui/ayu_logo.h"
#include "base/platform/win/base_windows_winrt.h"
#include "platform/win/windows_app_user_model_id.h"

#include <propvarutil.h>
#include <ShlObj_core.h>

namespace {

[[nodiscard]] bool HasIconLocation(
		IShellLink *shellLink,
		const QString &iconPath) {
	WCHAR location[MAX_PATH] = { 0 };
	auto index = 0;
	if (FAILED(shellLink->GetIconLocation(location, MAX_PATH, &index))
		|| index) {
		return false;
	}
	// The shell may keep the icon path with environment variables.
	WCHAR expanded[MAX_PATH] = { 0 };
	const auto size = ExpandEnvironmentStrings(location, expanded, MAX_PATH);
	if (!size || size > MAX_PATH) {
		return false;
	}
	const auto normalize = [](const QString &path) {
		return QDir::cleanPath(QDir::fromNativeSeparators(path));
	};
	return !normalize(QString::fromWCharArray(expanded)).compare(
		normalize(iconPath),
		Qt::CaseInsensitive);
}

bool ProcessIcon(const QString &shortcut, const QString &iconPath) {
	if (!QFile::exists(shortcut)) {
		return false;
	}

	const auto shellLink = base::WinRT::TryCreateInstance<IShellLink>(
		CLSID_ShellLink);
	if (!shellLink) {
		return false;
	}
	const auto persistFile = shellLink.try_as<IPersistFile>();
	if (!persistFile) {
		return false;
	}

	const auto shortcutPath = shortcut.toStdWString();
	if (SUCCEEDED(persistFile->Load(shortcutPath.c_str(), STGM_READWRITE))
		&& !HasIconLocation(shellLink.get(), iconPath)) {
		shellLink->SetIconLocation(iconPath.toStdWString().c_str(), 0);
		return SUCCEEDED(persistFile->Save(shortcutPath.c_str(), TRUE));
	}
	return false;
}

bool ProcessLegacy(const QString &iconPath) {
	const auto appdata = QDir::fromNativeSeparators(qgetenv("APPDATA"));
	const auto pinned = appdata
		+ u"/Microsoft/Internet Explorer/Quick Launch/User Pinned/TaskBar/"_q;
	auto shortcut = pinned + u"AyuGram Desktop.lnk"_q;
	if (!QFile::exists(shortcut)) {
		shortcut = pinned + u"AyuGram.lnk"_q;
	}
	if (!QFile::exists(shortcut)) {
		return false;
	}

	return ProcessIcon(shortcut, iconPath);
}

bool ProcessNewPinned(const QString &iconPath) {
	if (!SUCCEEDED(CoInitialize(nullptr))) {
		return false;
	}
	const auto coGuard = gsl::finally([] {
		CoUninitialize();
	});

	const auto path = Platform::AppUserModelId::PinnedIconsPath();
	const auto native = QDir::toNativeSeparators(path).toStdWString();

	const auto srcid = Platform::AppUserModelId::MyExecutablePathId();
	if (!srcid) {
		return false;
	}

	auto findData = WIN32_FIND_DATA();
	const auto findHandle = FindFirstFileEx(
		(native + L"*").c_str(),
		FindExInfoStandard,
		&findData,
		FindExSearchNameMatch,
		nullptr,
		0);
	if (findHandle == INVALID_HANDLE_VALUE) {
		return false;
	}
	const auto findGuard = gsl::finally([&] {
		FindClose(findHandle);
	});

	auto changed = false;
	do {
		if (findData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
			continue;
		}
		const auto fname = native + findData.cFileName;
		if (GetFileAttributes(fname.c_str()) == INVALID_FILE_ATTRIBUTES) {
			continue;
		}

		const auto shellLink = base::WinRT::TryCreateInstance<IShellLink>(
			CLSID_ShellLink);
		if (!shellLink) {
			continue;
		}

		const auto persistFile = shellLink.try_as<IPersistFile>();
		if (!persistFile
			|| !SUCCEEDED(persistFile->Load(fname.c_str(), STGM_READWRITE))) {
			continue;
		}

		WCHAR dst[MAX_PATH] = { 0 };
		if (!SUCCEEDED(shellLink->GetPath(dst, MAX_PATH, nullptr, 0))
			|| Platform::AppUserModelId::GetUniqueFileId(dst) != srcid
			|| !shellLink.try_as<IPropertyStore>()) {
			continue;
		}

		changed |= ProcessIcon(QString::fromStdWString(fname), iconPath);
	} while (FindNextFile(findHandle, &findData));
	return changed;
}

bool ProcessNewShortcuts(const QString &iconPath) {
	const auto path = Platform::AppUserModelId::systemShortcutPath();
	if (path.isEmpty()) {
		return false;
	}

	const auto shortcuts = {
		path + u"AyuGram Desktop/AyuGram.lnk"_q,
		path + u"AyuGram/AyuGram.lnk"_q,
		path + u"AyuGram.lnk"_q,
	};
	auto changed = false;
	for (const auto &shortcut : shortcuts) {
		const auto native = QDir::toNativeSeparators(shortcut).toStdWString();
		if (GetFileAttributes(native.c_str()) == INVALID_FILE_ATTRIBUTES) {
			continue;
		}

		changed |= ProcessIcon(QString::fromStdWString(native), iconPath);
	}
	return changed;
}

} // namespace

void reloadAppIconFromTaskBar() {
	auto changed = AyuAssets::loadAppIco();
	const auto iconPath = AyuAssets::appIcoPath();

	changed |= ProcessNewPinned(iconPath);
	changed |= ProcessNewShortcuts(iconPath);
	changed |= ProcessLegacy(iconPath);

	// Flushes every icon in the shell, so a launch with nothing to update skips it.
	if (changed) {
		SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
	}
}

#endif // Q_OS_WIN
