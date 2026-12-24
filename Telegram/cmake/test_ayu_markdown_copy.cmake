# This is the source code of AyuGram for Desktop.
#
# We do not and cannot prevent the use of our code,
# but be respectful and credit the original author.
#
# Copyright @Bush2021, 2026

add_executable(test_ayu_markdown_copy)
init_non_host_target(test_ayu_markdown_copy "(tests)")

target_precompile_headers(test_ayu_markdown_copy PRIVATE ${src_loc}/iv/iv_pch.h)
nice_target_sources(test_ayu_markdown_copy ${src_loc}
PRIVATE
    ayu/features/markdown_copy/markdown_text.cpp
    ayu/features/markdown_copy/markdown_text.h
    tests/test_ayu_markdown_copy.cpp
    tests/test_named_checks.hpp
)

target_include_directories(test_ayu_markdown_copy
PRIVATE
    ${src_loc}
    ${CMAKE_CURRENT_BINARY_DIR}/gen
)

add_dependencies(test_ayu_markdown_copy td_scheme_scheme)

target_link_libraries(test_ayu_markdown_copy
PRIVATE
    desktop-app::lib_webview
    desktop-app::lib_tl
)

set_target_properties(test_ayu_markdown_copy PROPERTIES
    EXCLUDE_FROM_ALL TRUE
    EXCLUDE_FROM_DEFAULT_BUILD TRUE
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}
)
