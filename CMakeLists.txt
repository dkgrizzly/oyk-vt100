# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 KR4OYK - David Kuder

cmake_minimum_required(VERSION 3.16)
project(oyk_vt100 C CXX)

option(OYK_VT_WERROR "Treat compiler warnings as errors" OFF)
option(OYK_VT_SANITIZE "Enable Address/UndefinedBehavior sanitizers" OFF)
option(OYK_VT_BUILD_TESTS "Build oyk-vt100 unit and fuzz tests" ON)

set(OYK_VT_ENABLE_256COLOR "1" CACHE STRING "Enable 256-color SGR palette (0 or 1)")
set(OYK_VT_ENABLE_TRUECOLOR "0" CACHE STRING "Enable 24-bit per-cell RGB colors (0 or 1)")
set(OYK_VT_MAX_COLS "80" CACHE STRING "Maximum logical terminal columns")
set(OYK_VT_MAX_ROWS "48" CACHE STRING "Maximum logical terminal rows")

add_library(oyk_vt100 STATIC
    src/oyk_vt100.c
    src/oyk_vt_font.c
    src/vt_font_4x8.c
    src/vt_font_6x10.c
    src/oyk_vt_fb.c
)
target_include_directories(oyk_vt100 PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
)
set_target_properties(oyk_vt100 PROPERTIES
    C_STANDARD 99
    C_STANDARD_REQUIRED ON
    C_EXTENSIONS OFF
)
target_compile_definitions(oyk_vt100 PUBLIC
    OYK_VT_ENABLE_256COLOR=${OYK_VT_ENABLE_256COLOR}
    OYK_VT_ENABLE_TRUECOLOR=${OYK_VT_ENABLE_TRUECOLOR}
    OYK_VT_MAX_COLS=${OYK_VT_MAX_COLS}
    OYK_VT_MAX_ROWS=${OYK_VT_MAX_ROWS}
)
target_compile_options(oyk_vt100 PRIVATE -Wall -Wextra -Wpedantic)
if(OYK_VT_WERROR)
    target_compile_options(oyk_vt100 PRIVATE -Werror)
endif()
if(OYK_VT_SANITIZE)
    target_compile_options(oyk_vt100 PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer -g)
    target_link_options(oyk_vt100 INTERFACE -fsanitize=address,undefined)
endif()

if(OYK_VT_BUILD_TESTS AND CMAKE_PROJECT_NAME STREQUAL PROJECT_NAME)
    enable_testing()

    add_executable(oyk_vt100_tests tests/test_vt100.c)
    target_link_libraries(oyk_vt100_tests PRIVATE oyk_vt100)
    set_target_properties(oyk_vt100_tests PROPERTIES
        C_STANDARD 99
        C_STANDARD_REQUIRED ON
        C_EXTENSIONS OFF
    )
    target_compile_options(oyk_vt100_tests PRIVATE -Wall -Wextra -Wpedantic)
    if(OYK_VT_WERROR)
        target_compile_options(oyk_vt100_tests PRIVATE -Werror)
    endif()
    add_test(NAME oyk_vt100_tests COMMAND oyk_vt100_tests)

    add_executable(oyk_vt100_cpp98_tests tests/test_vt100_cpp98.cpp)
    target_link_libraries(oyk_vt100_cpp98_tests PRIVATE oyk_vt100)
    set_target_properties(oyk_vt100_cpp98_tests PROPERTIES
        CXX_STANDARD 98
        CXX_STANDARD_REQUIRED ON
        CXX_EXTENSIONS OFF
    )
    target_compile_options(oyk_vt100_cpp98_tests PRIVATE -fno-exceptions -fno-rtti -Wall -Wextra -Wpedantic)
    if(OYK_VT_WERROR)
        target_compile_options(oyk_vt100_cpp98_tests PRIVATE -Werror)
    endif()
    add_test(NAME oyk_vt100_cpp98_tests COMMAND oyk_vt100_cpp98_tests)

    add_executable(oyk_vt100_fuzz_tests tests/test_fuzz.c)
    target_link_libraries(oyk_vt100_fuzz_tests PRIVATE oyk_vt100)
    set_target_properties(oyk_vt100_fuzz_tests PROPERTIES
        C_STANDARD 99
        C_STANDARD_REQUIRED ON
        C_EXTENSIONS OFF
    )
    target_compile_options(oyk_vt100_fuzz_tests PRIVATE -Wall -Wextra -Wpedantic)
    if(OYK_VT_WERROR)
        target_compile_options(oyk_vt100_fuzz_tests PRIVATE -Werror)
    endif()
    add_test(NAME oyk_vt100_fuzz_tests COMMAND oyk_vt100_fuzz_tests)
endif()
