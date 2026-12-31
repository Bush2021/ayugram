# A library with Swift in it would make CMake link the app with swiftc, which Xcode doesn't do.
get_property(deferred GLOBAL PROPERTY cross_deferred)
if (NOT deferred)
    set_property(GLOBAL PROPERTY cross_deferred 1)
    cmake_language(DEFER DIRECTORY ${CMAKE_SOURCE_DIR} CALL
        set_target_properties Telegram PROPERTIES LINKER_LANGUAGE CXX)
endif()
