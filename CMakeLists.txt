cmake_minimum_required(VERSION 3.20)

project(xbtools LANGUAGES CXX VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

find_package(OpenSSL REQUIRED)
find_package(ZLIB REQUIRED)
find_package(CURL REQUIRED)
find_package(Threads REQUIRED)

# ZArchive is vendored and ships its own CMake project. Skip its standalone tool.
set(BUILD_STATIC_TOOL OFF CACHE BOOL "Build the standalone ZArchive tool" FORCE)
add_subdirectory(vendor/zarchive EXCLUDE_FROM_ALL)

# ZArchive resolves zstd through its own Findzstd module. Link the raw library
# here so we do not depend on imported-target scope from the subdirectory.
find_library(ZSTD_LIBRARY NAMES zstd REQUIRED)
find_library(LZ4_LIBRARY NAMES lz4 REQUIRED)
# Homebrew installs lz4 headers outside the compiler's default search path on
# Apple Silicon (/opt/homebrew/include), so ask CMake where they are.
find_path(LZ4_INCLUDE_DIR NAMES lz4.h lz4frame.h lz4hc.h REQUIRED)

file(GLOB_RECURSE XBTOOLS_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp"
)

add_executable(xbtools ${XBTOOLS_SOURCES})

target_include_directories(xbtools PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party"
    "${CMAKE_CURRENT_SOURCE_DIR}/vendor/zarchive/include"
    "${LZ4_INCLUDE_DIR}"
)

target_link_libraries(xbtools PRIVATE
    zarchive
    OpenSSL::Crypto
    OpenSSL::SSL
    ZLIB::ZLIB
    CURL::libcurl
    Threads::Threads
    ${ZSTD_LIBRARY}
    ${LZ4_LIBRARY}
)

install(TARGETS xbtools RUNTIME DESTINATION bin)
