#!/bin/bash
# Builds the Linux Debug app and its tests in Telegram's Docker image.
set -euo pipefail

cd "$(dirname "$0")/../.."

# Telegram's image of Telegram/build/docker/centos_env, pinned so that a new one can't break a build here.
IMAGE="${IMAGE:-ghcr.io/telegramdesktop/tdesktop/centos_env@sha256:7580a4cdcc8196a6a1477298581a98e142ef88a9f4223e9fc8c8826864a9ae6e}"
CCACHE_DIR="${CCACHE_DIR:-$HOME/.cache/ayugram-ccache}"
mkdir -p "$CCACHE_DIR"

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
		-e CONFIG=Debug \
		-e KEEP_GOING \
		-e CCACHE_MAXSIZE=3G \
		-e CCACHE_SLOPPINESS=pch_defines,time_macros,include_file_mtime,include_file_ctime \
		-e QT_RCC_SOURCE_DATE_OVERRIDE=1767225600 \
		"$IMAGE" env -u CCACHE_DISABLE "$@"
}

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
	test_calls_broadcast \
	test_export_formats \
	test_iv_editor_table_grid \
	test_mtproto_aes \
	test_speech_model_rules \
	test_wallet_card_tint \
	test_wallet_phrase_shares

in_image ccache -s
