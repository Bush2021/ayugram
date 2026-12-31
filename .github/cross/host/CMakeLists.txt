# The code generators as Linux programs. The cross build runs them in place of the macOS ones it compiles.
cmake_minimum_required(VERSION 3.25)
project(CodegenHost LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
find_package(Qt6 REQUIRED COMPONENTS Core Gui Svg)

get_filename_component(telegram ../../../Telegram REALPATH)
set(codegen ${telegram}/codegen/codegen)

file(GLOB common ${codegen}/common/*.cpp)
add_library(codegen_support STATIC
    ${common}
    ${telegram}/lib_base/base/crc32hash.cpp
)
target_include_directories(codegen_support PUBLIC
    ${telegram}/codegen
    ${telegram}/lib_base
    ${telegram}/lib_crl
    ${telegram}/lib_rpl
    ${telegram}/ThirdParty/GSL/include
    ${telegram}/ThirdParty/range-v3/include
    ${telegram}/ThirdParty/expected/include
)
target_link_libraries(codegen_support PUBLIC Qt6::Core Qt6::Gui Qt6::Svg)

foreach (name emoji lang style)
    file(GLOB sources ${codegen}/${name}/*.cpp)
    add_executable(codegen_${name} ${sources})
    target_link_libraries(codegen_${name} PRIVATE codegen_support)
endforeach()

add_executable(zxcvbn_dictgen ${telegram}/ThirdParty/zxcvbn/dict-generate.cpp)
target_compile_options(zxcvbn_dictgen PRIVATE -w)
add_executable(zxcvbn_translit
    ${telegram}/SourceFiles/_other/zxcvbn_translit.cpp
    ${telegram}/SourceFiles/ui/passcode_strength_translit.cpp
)
target_include_directories(zxcvbn_translit PRIVATE ${telegram}/SourceFiles)

find_package(LibLZMA REQUIRED)
find_package(OpenSSL REQUIRED)
find_package(ZLIB REQUIRED)
add_executable(Packer
    ${telegram}/SourceFiles/_other/packer.cpp
    ${telegram}/SourceFiles/core/update_verify.cpp
)
target_include_directories(Packer PRIVATE ${telegram}/SourceFiles)
target_compile_definitions(Packer PRIVATE PACKER_DISABLE_PRIVATE PACKER_USE_PACKAGED)
target_compile_options(Packer PRIVATE -Wno-deprecated-declarations)
target_link_libraries(Packer PRIVATE Qt6::Core LibLZMA::LibLZMA OpenSSL::Crypto ZLIB::ZLIB)
