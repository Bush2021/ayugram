// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Bush2021, 2026
#include "core/update_channel.h"

#ifndef AYU_BUILD_NUMBER
#define AYU_BUILD_NUMBER 0
#endif // AYU_BUILD_NUMBER

namespace Core {

quint32 AyuBuildNumber() {
	return quint32(AYU_BUILD_NUMBER);
}

} // namespace Core
// Trial.
