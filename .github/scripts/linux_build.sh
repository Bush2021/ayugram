#!/bin/bash
# Builds the Linux Debug app and its tests in Telegram's Docker image.
set -euo pipefail

cd "$(dirname "$0")/../.."

# Telegram's image of Telegram/build/docker/centos_env, pinned so that a new one can't break a build here.
IMAGE="${IMAGE:-ghcr.io/telegramdesktop/tdesktop/centos_env@sha256:7580a4cdcc8196a6a1477298581a98e142ef88a9f4223e9fc8c8826864a9ae6e}"
CCACHE_DIR="${CCACHE_DIR:-$HOME/.cache/ayugram-ccache}"
mkdir -p "$CCACHE_DIR"

# The image's old ccache drops the precompiled headers, and with them every hit.
CCACHE=ccache-4.14.4-linux-x86_64-glibc
CCACHE_BIN="$HOME/.cache/$CCACHE"
if [ ! -x "$CCACHE_BIN/ccache" ]; then
	mkdir -p "$CCACHE_BIN"
	curl -sSfL --retry 5 -o "$CCACHE_BIN.tar.xz" \
		"https://github.com/ccache/ccache/releases/download/v4.14.4/$CCACHE.tar.xz"
	echo "dbc51b98cf6813a9c46b410d1859a010043a20e161f762e483079f87af6f34ba  $CCACHE_BIN.tar.xz" | sha256sum -c -
	tar -xf "$CCACHE_BIN.tar.xz" -C "$CCACHE_BIN" --strip-components=1
fi

# A cloud session reaches the network through a proxy with its own certificate.
NETWORK=()
if [ -n "${CARGO_HTTP_CAINFO:-}" ]; then
	NETWORK=(--network host -e HTTPS_PROXY -e NO_PROXY -e CARGO_HTTP_CAINFO=/etc/proxy-ca.crt
		-v "$CARGO_HTTP_CAINFO:/etc/proxy-ca.crt:ro")
fi

in_image() {
	docker run --rm -u "$(id -u):$(id -g)" "${NETWORK[@]}" \
		-v "$PWD:/usr/src/tdesktop" \
		-v "$CCACHE_DIR:/var/cache/ccache" \
		-v "$CCACHE_BIN/ccache:/usr/bin/ccache:ro" \
		-e CONFIG=Debug \
		-e KEEP_GOING \
		-e CCACHE_MAXSIZE=12G \
		-e CCACHE_SLOPPINESS=pch_defines,time_macros,include_file_mtime,include_file_ctime \
		-e QT_RCC_SOURCE_DATE_OVERRIDE=1767225600 \
		"$IMAGE" env -u CCACHE_DISABLE "$@"
}

in_image ccache --zero-stats > /dev/null

# Any build number turns on the updater and its tests. A fixed one keeps the compiler cache valid.
in_image Telegram/build/docker/centos_env/build.sh \
	-D CMAKE_CONFIGURATION_TYPES=Debug \
	-D CMAKE_C_FLAGS_DEBUG="-O0 -fpch-preprocess" \
	-D CMAKE_CXX_FLAGS_DEBUG="-O0 -fpch-preprocess" \
	-D TDESKTOP_API_ID=2040 \
	-D TDESKTOP_API_HASH=b18441a1ff607e10a989891a5462e627 \
	-D AYU_BUILD_NUMBER=1 \
	-D DESKTOP_APP_TEST_APPS=ON

# These tests are left out of the default target.
in_image cmake --build out --config Debug --target \
	test_ayu_markdown_copy \
	test_ayu_openai_protocol \
	test_ayu_secret_chats_import \
	test_calls_broadcast \
	test_export_formats \
	test_iv_editor_table_grid \
	test_mtproto_aes \
	test_speech_model_rules \
	test_wallet_card_tint \
	test_wallet_phrase_shares

in_image ccache --show-stats
