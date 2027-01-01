# This is the source code of AyuGram for Desktop.
#
# We do not and cannot prevent the use of our code,
# but be respectful and credit the original author.
#
# Copyright @Bush2021, 2027

add_executable(test_ayu_secret_chats_import)
init_non_host_target(test_ayu_secret_chats_import "(tests)")

target_precompile_headers(test_ayu_secret_chats_import PRIVATE ${src_loc}/secret_chats/secret_core_pch.h)
nice_target_sources(test_ayu_secret_chats_import ${src_loc}
PRIVATE
    ayu/features/secret_chats_import/legacy_secret_chats.cpp
    ayu/features/secret_chats_import/legacy_secret_chats.h
    ayu/features/secret_chats_import/secret_chats_convert.cpp
    ayu/features/secret_chats_import/secret_chats_convert.h
    tests/test_ayu_secret_chats_import.cpp
    tests/test_named_checks.h
)

target_include_directories(test_ayu_secret_chats_import PRIVATE ${src_loc})

target_link_libraries(test_ayu_secret_chats_import
PRIVATE
    tdesktop::td_secret_core
    tdesktop::td_secret_scheme
    tdesktop::td_scheme
    desktop-app::lib_ui
)

set_target_properties(test_ayu_secret_chats_import PROPERTIES
    EXCLUDE_FROM_ALL TRUE
    EXCLUDE_FROM_DEFAULT_BUILD TRUE
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}
)
