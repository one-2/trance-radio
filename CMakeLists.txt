# SPDX-License-Identifier: GPL-3.0-or-later
# Native:  cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
# Browser: emcmake cmake -C engine/shell/web/cache.cmake -S . -B build-web
cmake_minimum_required(VERSION 3.22.1)
project(trance-radio LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# The profiles' text goes into the program. The order is the order of the lists; the first is the default.
set(PROFILES radio eye-q harthouse logic shingo-nakamura tangerine-dream tdj
        kraftwerk orbital superstition oliver-lieb resistance-d klaus-schulze
        torsten-fenslau jam-and-spoon james-holden john-tejada capricorn)
set(PROFILE_DATA "// Generated from profiles/*.prof. Do not edit.\nstatic const char* const PROFILE_TEXTS[] = {\n")
foreach(profile IN LISTS PROFILES)
    set(file "${CMAKE_CURRENT_SOURCE_DIR}/profiles/${profile}.prof")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${file}")
    file(READ "${file}" text)
    string(APPEND PROFILE_DATA "R\"PROF(${text})PROF\",\n")
endforeach()
string(APPEND PROFILE_DATA "};\n")
file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/gen/profiles_data.h" CONTENT "${PROFILE_DATA}")

# The drum samples (CC0, sounds/README.md) go into the program too.
set(SAMPLES Kicks/bd_haus.flac Kicks/bd_klub.flac Kicks/bd_tek.flac Kicks/bd_fat.flac
        Claps/clap_group.wav Claps/clap_solo.wav Snares/sn_generic.flac
        Hats/drum_cymbal_closed.flac Hats/hat_cab.flac Hats/drum_cymbal_open.flac Hats/drum_cymbal_pedal.flac
        Cymbals/drum_cymbal_soft.flac Cymbals/drum_cymbal_hard.flac Cymbals/drum_splash_hard.flac)

# The generator needs no engine.
add_library(composer STATIC src/gen/composer.cpp src/gen/profile.cpp)
target_include_directories(composer PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/gen")
target_compile_options(composer PRIVATE -Wall -Wextra -Werror)

add_executable(test-composer tests/test_composer.cpp)
target_link_libraries(test-composer PRIVATE composer)
target_compile_options(test-composer PRIVATE -Wall -Wextra -Werror)
enable_testing()
add_test(NAME composer COMMAND test-composer)
add_executable(test-beat tests/test_beat.cpp)
target_compile_options(test-beat PRIVATE -Wall -Wextra -Werror)
add_test(NAME beat COMMAND test-beat)

option(RADIO_ENGINE "Build the player (needs engine/, see engine.pin)" ON)
if(NOT RADIO_ENGINE)
    return()
endif()
if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/engine/native/CMakeLists.txt")
    message(FATAL_ERROR "engine/ is empty: run `sh tools/fetch-engine.sh`")
endif()
# One change to the engine's source. It has 8 voices, and the radio plays on all 8 tracks: with none free, a
# new note took the slot of the note it had just begun to fade, which cut that note at a block edge, an
# audible click (tests/test_radio.cpp). 16 holds a sounding and a fading voice for every track.
set(voices_file "${CMAKE_CURRENT_SOURCE_DIR}/engine/native/audio-defs.h")
file(READ "${voices_file}" voices)
if(voices MATCHES "const int MAX_VOICES = 8;")
    string(REPLACE "const int MAX_VOICES = 8;" "const int MAX_VOICES = 16;" voices "${voices}")
    file(WRITE "${voices_file}" "${voices}")
elseif(NOT voices MATCHES "const int MAX_VOICES = 16;")
    message(FATAL_ERROR "engine/native/audio-defs.h: MAX_VOICES is not 8. Check this change against the new engine.")
endif()
add_subdirectory(engine/native native EXCLUDE_FROM_ALL)
# The engine builds with -ffast-math on ARM only. Here it does on x86 and WebAssembly too: the chords cost
# CPU, and this takes a few percent back. Its files that need IEEE rounding (MONO, the decoders) turn it
# off themselves. The sequencer (songcore) is not affected, so the notes are the same.
if(NOT MSVC)
    target_compile_options(pockettracker PRIVATE -ffast-math)
endif()

# Each sample as an array of bytes, after its SHA-256 matches sounds/SOURCES.tsv.
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/sounds/SOURCES.tsv" sources)
set(SAMPLE_DATA "// Generated from sounds/. Do not edit.\n")
set(SAMPLE_LIST "")
set(at 0)
foreach(sample IN LISTS SAMPLES)
    set(file "${CMAKE_CURRENT_SOURCE_DIR}/sounds/Samples/Factory/${sample}")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${file}")
    file(SHA256 "${file}" sha)
    set(listed OFF)
    foreach(line IN LISTS sources)
        if(line MATCHES "^Samples/Factory/${sample}\t${sha}\t")
            set(listed ON)
        endif()
    endforeach()
    if(NOT listed)
        message(FATAL_ERROR "sounds/Samples/Factory/${sample}: not in SOURCES.tsv with its SHA-256 ${sha}")
    endif()
    file(READ "${file}" hex HEX)
    string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," bytes "${hex}")
    string(APPEND SAMPLE_DATA "static const unsigned char SAMPLE_${at}[] = {${bytes}};\n")
    string(APPEND SAMPLE_LIST "    {\"${sample}\", SAMPLE_${at}, sizeof SAMPLE_${at}},\n")
    math(EXPR at "${at} + 1")
endforeach()
string(APPEND SAMPLE_DATA "static const struct { const char* name; const unsigned char* data; size_t size; } SAMPLES_DATA[] = {\n${SAMPLE_LIST}};\n")
file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/gen/samples_data.h" CONTENT "${SAMPLE_DATA}")

add_library(radiocore STATIC src/core/radio.cpp src/core/commands.cpp src/core/samples.cpp)
target_include_directories(radiocore PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/gen")
target_link_libraries(radiocore PUBLIC composer songcore)
# As songcore: these files compile the sequencer's headers.
target_compile_options(radiocore PUBLIC -fno-fast-math -ffp-contract=off)

# The tracker screen of web/tracker.html, drawn by the engine's UI. Natively only its test uses it.
add_library(radioscreen STATIC EXCLUDE_FROM_ALL src/web/screen.cpp)
target_include_directories(radioscreen PUBLIC src/core src/web)
target_link_libraries(radioscreen PUBLIC radiocore pt-ui)

# The car head unit that the web page and the Android app show: the tracker's canvas and font, no engine.
add_library(headunit STATIC EXCLUDE_FROM_ALL src/face/headunit.cpp engine/native/ui/canvas.cpp)
target_include_directories(headunit PUBLIC src/face engine/native)
set_source_files_properties(src/face/headunit.cpp PROPERTIES COMPILE_OPTIONS "-Wall;-Wextra;-Werror")

if(NOT EMSCRIPTEN)
    add_executable(test-headunit EXCLUDE_FROM_ALL tests/test_headunit.cpp)
    target_link_libraries(test-headunit PRIVATE headunit radiocore)
    target_include_directories(test-headunit PRIVATE src/core)
    target_compile_options(test-headunit PRIVATE -Wall -Wextra -Werror)

    add_executable(test-radio EXCLUDE_FROM_ALL tests/test_radio.cpp)
    target_link_libraries(test-radio PRIVATE radiocore)
    target_include_directories(test-radio PRIVATE src/core)
    target_compile_options(test-radio PRIVATE -Wall -Wextra -Werror)

    # For tools/mix_measure.py (docs/MIXING.md).
    add_executable(mix-render EXCLUDE_FROM_ALL tools/mix_render.cpp)
    target_link_libraries(mix-render PRIVATE radiocore)
    target_include_directories(mix-render PRIVATE src/core)
    target_compile_options(mix-render PRIVATE -Wall -Wextra -Werror)

    add_executable(test-screen EXCLUDE_FROM_ALL tests/test_screen.cpp)
    target_link_libraries(test-screen PRIVATE radioscreen)
    target_compile_options(test-screen PRIVATE -Wall -Wextra -Werror)
endif()

if(EMSCRIPTEN)
    add_executable(trance src/web/web-main.cpp)
    target_link_libraries(trance PRIVATE radioscreen)
    target_link_options(trance PRIVATE
            -sSTACK_SIZE=5MB
            -sINITIAL_MEMORY=256MB
            -sALLOW_MEMORY_GROWTH=1
            -sENVIRONMENT=worker
            -sEXPORTED_FUNCTIONS=_main,_radio_start,_radio_render,_radio_beats,_radio_state,_radio_profiles,_radio_screen
            -sEXPORTED_RUNTIME_METHODS=UTF8ToString,HEAPF32,HEAP32
            -sASSERTIONS=1)
    add_executable(face src/face/web.cpp)
    target_link_libraries(face PRIVATE headunit composer)   # composer: the profiles' links
    target_link_options(face PRIVATE
            -sMODULARIZE=1
            -sEXPORT_NAME=createFace
            -sENVIRONMENT=web
            -sEXPORTED_FUNCTIONS=_main,_face_layout,_face_samples,_face_draw,_face_link,_face_link_text
            -sEXPORTED_RUNTIME_METHODS=ccall,HEAPU8,HEAP32,HEAPF32
            -sASSERTIONS=1)
else()
    add_executable(trance-radio src/player/main.cpp)
    target_link_libraries(trance-radio PRIVATE radiocore)
    target_compile_options(trance-radio PRIVATE -Wall -Wextra)
endif()
