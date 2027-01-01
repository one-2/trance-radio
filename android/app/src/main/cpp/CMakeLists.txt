# SPDX-License-Identifier: GPL-3.0-or-later
cmake_minimum_required(VERSION 3.22.1)
project(tranceradio LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# The engine without Oboe and SDL, as its tools/bench builds it for Android: the app has its own output.
# The compiler still defines __ANDROID__ (the engine logs to logcat) and the ARM flags stay.
set(ANDROID OFF)
set(ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../../../..")
add_subdirectory("${ROOT}" radio EXCLUDE_FROM_ALL)

add_library(tranceradio SHARED jni.cpp)
target_include_directories(tranceradio PRIVATE "${ROOT}/src/core")
target_link_libraries(tranceradio PRIVATE radiocore headunit)
target_compile_options(tranceradio PRIVATE -Wall -Wextra)
if(CMAKE_SYSTEM_NAME STREQUAL "Android")
    target_link_libraries(tranceradio PRIVATE log)
endif()
