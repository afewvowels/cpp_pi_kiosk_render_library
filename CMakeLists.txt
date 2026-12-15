cmake_minimum_required(VERSION 3.16)
project(cpp_pi_kiosk_render_library VERSION 0.1.0 LANGUAGES C CXX)

# A small C++ library for full-screen, always-on pictures on a Raspberry Pi (and a desktop for
# working on them): SDL2 + OpenGL ES 3. See README.md.

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

# Examples and tests only when this is the top project (not when a game pulls the library in).
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  set(PK_TOP ON)
else()
  set(PK_TOP OFF)
endif()
option(PK_BUILD_EXAMPLES "Build the examples" ${PK_TOP})
option(PK_BUILD_TESTS "Build the tests" ${PK_TOP})
option(PK_FETCH_SDL2 "Download and build SDL2 if it isn't installed (Windows)" ON)

# ---- SDL2: installed (Raspberry Pi OS / Linux: sudo apt install libsdl2-dev), or downloaded
find_package(SDL2 CONFIG QUIET)
if(NOT TARGET SDL2::SDL2 AND NOT TARGET SDL2::SDL2-static)
  if(PK_FETCH_SDL2)
    message(STATUS "pk: SDL2 not installed, downloading it (release-2.30.10)")
    include(FetchContent)
    set(SDL_SHARED OFF CACHE BOOL "" FORCE)
    set(SDL_STATIC ON CACHE BOOL "" FORCE)
    set(SDL_TEST OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(SDL2 GIT_REPOSITORY https://github.com/libsdl-org/SDL.git GIT_TAG release-2.30.10
                         GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(SDL2)
  else()
    message(FATAL_ERROR "SDL2 not found. On the Pi: sudo apt install libsdl2-dev")
  endif()
endif()
if(TARGET SDL2::SDL2)
  set(PK_SDL SDL2::SDL2)
else()
  set(PK_SDL SDL2::SDL2-static)
endif()

# ---- the library
add_library(pk STATIC
  src/app.cpp src/batch.cpp src/camera.cpp src/draw3d.cpp src/config.cpp src/gl.cpp src/layer.cpp
  src/math.cpp src/mlp.cpp src/shader.cpp src/stb_impl.cpp src/text.cpp)
add_library(pk::pk ALIAS pk)
target_include_directories(pk
  PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include ${CMAKE_CURRENT_SOURCE_DIR}/third_party/khronos
  PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/third_party/stb)
target_link_libraries(pk PUBLIC ${PK_SDL})
target_compile_definitions(pk PRIVATE PK_SOURCE_ASSETS="${CMAKE_CURRENT_SOURCE_DIR}/assets/")
if(MSVC)
  target_compile_options(pk PRIVATE /W4 /wd4244 /wd4267 /wd4996)
else()
  target_compile_options(pk PRIVATE -Wall -Wextra -Wno-missing-field-initializers)
endif()
# the third-party stb code: its warnings aren't ours to fix (GCC on the Pi flags a false
# "may be used uninitialized" in stb_image's 16-bit PNG path)
if(NOT MSVC)
  set_source_files_properties(src/stb_impl.cpp PROPERTIES COMPILE_OPTIONS "-w")
endif()
# 32-bit Raspberry Pi OS needs NEON switched on by hand (64-bit always has it)
if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(arm|armv7)" AND NOT CMAKE_SYSTEM_PROCESSOR MATCHES "aarch64|arm64")
  target_compile_options(pk PUBLIC -mfpu=neon-vfpv4 -mfloat-abi=hard)
endif()

# pk_add_app(target sources...): a program built on the library, with the fonts copied next to it
# so the build folder can be copied to another machine as is.
set(PK_ASSETS_DIR ${CMAKE_CURRENT_SOURCE_DIR}/assets CACHE INTERNAL "")
function(pk_add_app target)
  add_executable(${target} ${ARGN})
  target_link_libraries(${target} PRIVATE pk::pk)
  add_custom_command(TARGET ${target} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${PK_ASSETS_DIR} $<TARGET_FILE_DIR:${target}>/assets)
endfunction()

# pk_add_config(target file): copy a settings file next to the program, once (later edits to that
# copy are kept; the one in the source tree is the default).
set(PK_CMAKE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/cmake CACHE INTERNAL "")
function(pk_add_config target file)
  get_filename_component(name ${file} NAME)
  add_custom_command(TARGET ${target} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -DSRC=${file} -DDST=$<TARGET_FILE_DIR:${target}>/${name} -P ${PK_CMAKE_DIR}/copy_once.cmake)
endfunction()

if(PK_BUILD_EXAMPLES)
  add_subdirectory(examples/hello_kiosk)
endif()

if(PK_BUILD_TESTS)
  enable_testing()
  add_executable(pk_tests tests/test_core.cpp)
  target_link_libraries(pk_tests PRIVATE pk::pk)
  add_test(NAME core COMMAND pk_tests WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
endif()
