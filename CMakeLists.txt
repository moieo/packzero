# packzero - zero-allocation MessagePack C library for MCUs and hosts.
#
# Standalone build: static and shared library builds are both supported through
# the standard CMake option BUILD_SHARED_LIBS:
#
#   cmake -S . -B build -DBUILD_SHARED_LIBS=OFF   # static (default)
#   cmake -S . -B build -DBUILD_SHARED_LIBS=ON    # shared
#
# Subdirectory / git submodule use:
#
#   add_subdirectory(third_party/packzero)
#   target_link_libraries(app PRIVATE packzero::packzero)
#
# Tests, examples and install rules are enabled by default only when packzero
# is the top-level project. Feature macros mirror the packzero.h defaults and
# can be toggled with -DPACKZERO_ENABLE_*=ON/OFF.

cmake_minimum_required(VERSION 3.14)

project(packzero
    VERSION 1.0.0
    DESCRIPTION "Zero-allocation MessagePack C library for MCUs and servers"
    LANGUAGES C)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    set(PACKZERO_IS_TOP_LEVEL ON)
else()
    set(PACKZERO_IS_TOP_LEVEL OFF)
endif()

include(GNUInstallDirs)

# ---------------------------------------------------------------------------
# Options
# ---------------------------------------------------------------------------
if(PACKZERO_IS_TOP_LEVEL)
    option(BUILD_SHARED_LIBS "Build packzero as a shared library instead of static" OFF)
endif()
option(PACKZERO_BUILD_TESTS "Build the unit tests" ${PACKZERO_IS_TOP_LEVEL})
option(PACKZERO_BUILD_EXAMPLES "Build the examples" ${PACKZERO_IS_TOP_LEVEL})
option(PACKZERO_ENABLE_INSTALL "Generate install rules for packzero" ${PACKZERO_IS_TOP_LEVEL})

option(PACKZERO_ENABLE_FLOAT "Enable IEEE-754 float32 helpers" ON)
option(PACKZERO_ENABLE_FLOAT64 "Enable IEEE-754 binary64 helpers" ON)
option(PACKZERO_ENABLE_INT64 "Enable 64-bit integer helpers" ON)
option(PACKZERO_ENABLE_EXT "Enable extension type helpers" ON)
option(PACKZERO_ENABLE_TIMESTAMP "Enable MessagePack timestamp helpers" ON)
option(PACKZERO_ENABLE_ERROR_STRING "Enable compact error-name strings" OFF)
option(PACKZERO_USE_LIBC_MEMCPY "Use libc memcpy for bulk payload copies" ON)

# binary64 helpers build on the float helpers; keep them consistent.
if(NOT PACKZERO_ENABLE_FLOAT)
    set(PACKZERO_ENABLE_FLOAT64 OFF)
endif()

# ---------------------------------------------------------------------------
# Library
# ---------------------------------------------------------------------------
add_library(packzero src/packzero.c)
add_library(packzero::packzero ALIAS packzero)

target_include_directories(packzero PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)

set_target_properties(packzero PROPERTIES
    C_STANDARD 90        # ANSI C89 == ISO C90 for this freestanding library
    C_STANDARD_REQUIRED ON
    C_EXTENSIONS OFF
    POSITION_INDEPENDENT_CODE ON)

target_compile_definitions(packzero PUBLIC
    PACKZERO_ENABLE_FLOAT=$<BOOL:${PACKZERO_ENABLE_FLOAT}>
    PACKZERO_ENABLE_FLOAT64=$<BOOL:${PACKZERO_ENABLE_FLOAT64}>
    PACKZERO_ENABLE_INT64=$<BOOL:${PACKZERO_ENABLE_INT64}>
    PACKZERO_ENABLE_EXT=$<BOOL:${PACKZERO_ENABLE_EXT}>
    PACKZERO_ENABLE_TIMESTAMP=$<BOOL:${PACKZERO_ENABLE_TIMESTAMP}>
    PACKZERO_ENABLE_ERROR_STRING=$<BOOL:${PACKZERO_ENABLE_ERROR_STRING}>
    PACKZERO_USE_LIBC_MEMCPY=$<BOOL:${PACKZERO_USE_LIBC_MEMCPY}>)

# ---------------------------------------------------------------------------
# Tests
# ---------------------------------------------------------------------------
if(PACKZERO_BUILD_TESTS)
    enable_testing()
    add_executable(test_packzero tests/test_packzero.c)
    target_link_libraries(test_packzero PRIVATE packzero)
    add_test(NAME packzero-tests COMMAND test_packzero)
endif()

# ---------------------------------------------------------------------------
# Examples
# ---------------------------------------------------------------------------
if(PACKZERO_BUILD_EXAMPLES)
    add_executable(telemetry_demo examples/telemetry_demo.c)
    target_link_libraries(telemetry_demo PRIVATE packzero)
    add_executable(simple examples/simple.c)
    target_link_libraries(simple PRIVATE packzero)
endif()

# ---------------------------------------------------------------------------
# Install
# ---------------------------------------------------------------------------
if(PACKZERO_ENABLE_INSTALL)
    install(TARGETS packzero
        EXPORT packzero-targets
        ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
        LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

    install(FILES include/packzero.h
        DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})

    install(EXPORT packzero-targets
        NAMESPACE packzero::
        DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/packzero)
endif()
