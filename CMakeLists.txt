# SPDX-License-Identifier: GPL-3.0-or-later
cmake_minimum_required(VERSION 3.25)
project(nodraw VERSION 0.1.0 LANGUAGES C)

# Empty for a full release.
set(NODRAW_STAGE "-alpha.1")
set(NODRAW_VERSION "${PROJECT_VERSION}${NODRAW_STAGE}")

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

add_executable(nodraw src/main.c)
target_compile_definitions(nodraw PRIVATE NODRAW_VERSION="${NODRAW_VERSION}")

if(MSVC)
  # Visual Studio's own runtime checks can't be combined with AddressSanitizer.
  string(REPLACE "/RTC1" "" CMAKE_C_FLAGS_DEBUG "${CMAKE_C_FLAGS_DEBUG}")
  target_compile_options(nodraw PRIVATE /W4 /WX $<$<CONFIG:Debug>:/fsanitize=address>)
  target_link_options(nodraw PRIVATE $<$<CONFIG:Debug>:/INCREMENTAL:NO>)

  # Without this DLL beside it, the debug program won't start.
  cmake_path(GET CMAKE_C_COMPILER PARENT_PATH compiler_dir)
  set(asan_dll "${compiler_dir}/clang_rt.asan_dynamic-x86_64.dll")
  add_custom_command(TARGET nodraw POST_BUILD COMMAND_EXPAND_LISTS VERBATIM
    COMMAND ${CMAKE_COMMAND} -E
      "$<IF:$<CONFIG:Debug>,copy_if_different;${asan_dll};$<TARGET_FILE_DIR:nodraw>,true>")
else()
  set(sanitizers -fsanitize=address,undefined -fno-sanitize-recover=all)
  target_compile_options(nodraw PRIVATE -Wall -Wextra -Wpedantic -Werror
    "$<$<CONFIG:Debug>:${sanitizers}>")
  target_link_options(nodraw PRIVATE "$<$<CONFIG:Debug>:${sanitizers}>")
endif()

enable_testing()
add_test(NAME prints_version COMMAND nodraw)
set_tests_properties(prints_version PROPERTIES
  PASS_REGULAR_EXPRESSION "^Nodraw ${NODRAW_VERSION}\n$")
