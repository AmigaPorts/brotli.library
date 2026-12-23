# With an Amiga toolchain file this builds the libraries, their tests and the release
# archive. Without one it builds the portable parts and tests them on the host.
# See "Building" in README.md, and CMakePresets.json.
cmake_minimum_required(VERSION 3.21)

# library/version.h has the version, for the libraries as well.
file(STRINGS library/version.h version_lines REGEX "^#define LIB_(VERSION|REVISION) ")
list(TRANSFORM version_lines REPLACE "^#define LIB_[A-Z]+ +([0-9]+).*" "\\1")
list(JOIN version_lines "." version)

if(DEFINED M68K_CPU AND NOT CMAKE_TOOLCHAIN_FILE AND NOT DEFINED ENV{CMAKE_TOOLCHAIN_FILE})
    message(FATAL_ERROR "The Amiga build needs a toolchain file. Run this with tools/crosstools.")
endif()
project(brotli.library VERSION ${version} LANGUAGES C)

enable_testing()

# CMake's own -O3 and -DNDEBUG are not wanted: the targets have their own flags.
set(CMAKE_C_FLAGS_RELEASE "")
set(CMAKE_CXX_FLAGS_RELEASE "")

file(GLOB BROTLI_COMMON CONFIGURE_DEPENDS upstream/common/*.c)
file(GLOB BROTLI_DEC    CONFIGURE_DEPENDS upstream/dec/*.c)
file(GLOB BROTLI_ENC    CONFIGURE_DEPENDS upstream/enc/*.c)

set(BROTLI_INCLUDES ${PROJECT_SOURCE_DIR}/upstream ${PROJECT_SOURCE_DIR}/upstream/include
                    ${PROJECT_SOURCE_DIR}/core)
set(BROTLI_OPTIONS -DBROTLI_BUILD_ENC_EXTRA_API -Wno-vla-parameter)
# For Brotli's own files.
set(UPSTREAM_OPTIONS "SHELL:-include \"${PROJECT_SOURCE_DIR}/core/brocore.h\""
                     -DBROC_WRAP -DBROTLI_ENCODER_CLEANUP_ON_OOM)

if(AMIGA)
    include(cmake/amiga.cmake)
else()
    include(cmake/host.cmake)
endif()
