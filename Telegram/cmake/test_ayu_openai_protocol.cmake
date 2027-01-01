# This file is part of Telegram Desktop,
# the official desktop application for the Telegram messaging service.
#
# For license and copyright information please follow this link:
# https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL

add_executable(test_ayu_openai_protocol)
init_non_host_target(test_ayu_openai_protocol "(tests)")

nice_target_sources(test_ayu_openai_protocol ${src_loc}
PRIVATE
    ayu/features/translator/openai_config.h
    ayu/features/translator/openai_protocol.cpp
    ayu/features/translator/openai_protocol.h
    tests/test_ayu_openai_protocol.cpp
    tests/test_named_checks.h
)

target_include_directories(test_ayu_openai_protocol
PRIVATE
    ${src_loc}
)

target_link_libraries(test_ayu_openai_protocol
PRIVATE
    desktop-app::lib_base
)

set_target_properties(test_ayu_openai_protocol PROPERTIES
    EXCLUDE_FROM_ALL TRUE
    EXCLUDE_FROM_DEFAULT_BUILD TRUE
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/test_ayu_openai_protocol
)
