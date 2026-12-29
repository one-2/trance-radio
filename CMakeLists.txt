# SPDX-License-Identifier: GPL-3.0-or-later
# Native:  cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
# Browser: emcmake cmake -C engine/shell/web/cache.cmake -S . -B build-web
cmake_minimum_required(VERSION 3.22.1)
project(trance-radio LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# The generator needs no engine.
add_library(composer STATIC src/gen/composer.cpp)
target_compile_options(composer PRIVATE -Wall -Wextra -Werror)

add_executable(test-composer tests/test_composer.cpp)
target_link_libraries(test-composer PRIVATE composer)
target_compile_options(test-composer PRIVATE -Wall -Wextra -Werror)
enable_testing()
add_test(NAME composer COMMAND test-composer)

option(RADIO_ENGINE "Build the player (needs engine/, see engine.pin)" ON)
if(NOT RADIO_ENGINE)
    return()
endif()
if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/engine/native/CMakeLists.txt")
    message(FATAL_ERROR "engine/ is empty: run `sh tools/fetch-engine.sh`")
endif()
add_subdirectory(engine/native native EXCLUDE_FROM_ALL)

add_library(radiocore STATIC src/core/radio.cpp src/core/commands.cpp)
target_link_libraries(radiocore PUBLIC composer songcore)
# As songcore: these files compile the sequencer's headers.
target_compile_options(radiocore PUBLIC -fno-fast-math -ffp-contract=off)

if(EMSCRIPTEN)
    add_executable(trance src/web/web-main.cpp)
    target_link_libraries(trance PRIVATE radiocore)
    target_link_options(trance PRIVATE
            -sSTACK_SIZE=5MB
            -sINITIAL_MEMORY=256MB
            -sALLOW_MEMORY_GROWTH=1
            -sENVIRONMENT=worker
            -sEXPORTED_FUNCTIONS=_main,_radio_start,_radio_render,_radio_state
            -sEXPORTED_RUNTIME_METHODS=UTF8ToString,HEAPF32
            -sASSERTIONS=1)
else()
    add_executable(trance-radio src/player/main.cpp)
    target_link_libraries(trance-radio PRIVATE radiocore)
    target_compile_options(trance-radio PRIVATE -Wall -Wextra)
endif()
