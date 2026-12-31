# Compiles for macOS on Linux with the Clang and Swift of swift.org and LLVM's LLD. setup.sh sets the CROSS_ variables.
set(CMAKE_SYSTEM_NAME Darwin)
set(CMAKE_SYSTEM_VERSION 21.0.0)
set(CMAKE_SYSTEM_PROCESSOR arm64)

set(cross_llvm $ENV{CROSS_LLVM})
set(cross_shims $ENV{CROSS_SHIMS})
set(cross_target arm64-apple-macosx12.0)

set(CMAKE_OSX_SYSROOT $ENV{CROSS_SDK} CACHE PATH "" FORCE)
set(CMAKE_OSX_ARCHITECTURES arm64 CACHE STRING "" FORCE)
set(CMAKE_OSX_DEPLOYMENT_TARGET 12.0 CACHE STRING "" FORCE)

set(CMAKE_C_COMPILER ${cross_llvm}/clang)
set(CMAKE_CXX_COMPILER ${cross_llvm}/clang++)
set(CMAKE_OBJC_COMPILER ${cross_llvm}/clang)
set(CMAKE_OBJCXX_COMPILER ${cross_llvm}/clang++)
set(CMAKE_Swift_COMPILER ${cross_shims}/swiftc)
foreach (language C CXX OBJC OBJCXX Swift)
    set(CMAKE_${language}_COMPILER_TARGET ${cross_target})
endforeach()

# The test program would be linked with Swift's own LLD.
set(CMAKE_Swift_COMPILER_WORKS TRUE)

set(CMAKE_AR ${cross_llvm}/llvm-ar CACHE FILEPATH "")
set(CMAKE_RANLIB ${cross_llvm}/llvm-ranlib CACHE FILEPATH "")
set(CMAKE_NM ${cross_llvm}/llvm-nm CACHE FILEPATH "")
set(CMAKE_STRIP ${cross_shims}/strip CACHE FILEPATH "")
set(CMAKE_INSTALL_NAME_TOOL ${cross_shims}/install_name_tool CACHE FILEPATH "")

# A precompiled header with its time inside would never hit the compiler cache.
# With -faddrsig the linker knows which functions it may merge.
set(CMAKE_C_FLAGS_INIT "-faddrsig")
set(CMAKE_OBJC_FLAGS_INIT "-faddrsig")
set(CMAKE_CXX_FLAGS_INIT "-faddrsig -Xclang -fno-pch-timestamp")
set(CMAKE_OBJCXX_FLAGS_INIT "-faddrsig -Xclang -fno-pch-timestamp")

# With --icf=safe_thunks the app ends right after it starts.
# LLD takes each symbol from the first library that has it. libavif carries a part of the libyuv in tg_owt,
# so tg_owt goes first.
string(JOIN " " CMAKE_EXE_LINKER_FLAGS_INIT
    -B$ENV{CROSS_TOOLS}/bin
    -fuse-ld=lld
    -L$ENV{CROSS_SWIFT}/macosx
    -L$ENV{CROSS_SDK}/usr/lib/swift
    -Wl,-x
    -Wl,-fixup_chains
    -Wl,-dead_strip
    -Wl,--icf=safe
    -Wl,--slop_scale=1024
    $ENV{CROSS_LIBRARIES}/tg_owt/out/Release/libtg_owt.a
)

set(CMAKE_CROSSCOMPILING_EMULATOR ${CMAKE_CURRENT_LIST_DIR}/emulator.sh)

set(CMAKE_FIND_ROOT_PATH $ENV{CROSS_SDK} $ENV{CROSS_LIBRARIES})
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
