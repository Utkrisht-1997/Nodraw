# SPDX-License-Identifier: GPL-3.0-or-later
cmake_minimum_required(VERSION 3.25)
project(nodraw VERSION 0.1.0 LANGUAGES C CXX)

# Empty for a full release.
set(NODRAW_STAGE "-alpha.1")
set(NODRAW_VERSION "${PROJECT_VERSION}${NODRAW_STAGE}")

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

# A graph takes about 3 MB, and Windows only gives a program 1 MB for its stack. 8 MB is usual on Linux.
if(MSVC)
  add_link_options(/STACK:33554432)
endif()

# Warnings and memory checks, shared by all our code.
add_library(options INTERFACE)

add_library(engine STATIC
  src/animation.c src/bend.c src/colors.c src/curve.c src/painting.c src/draw.c src/font.c src/graph.c src/image.c src/letters.c src/nodes.c src/noise.c src/panel.c src/part.c src/png.c
  src/point.c src/ramp.c src/read.c src/run.c src/seed.c src/sheet.c src/shade.c src/shape.c src/sign.c src/surface.c src/tileset.c src/token.c
  src/variation.c src/write.c
  src/history.c)
target_include_directories(engine PUBLIC src)
target_link_libraries(engine PUBLIC options)

add_executable(nodraw src/main.c)
target_link_libraries(nodraw PRIVATE engine)
target_compile_definitions(nodraw PRIVATE NODRAW_VERSION="${NODRAW_VERSION}")

if(MSVC)
  # Visual Studio's own runtime checks can't be combined with AddressSanitizer.
  string(REPLACE "/RTC1" "" CMAKE_C_FLAGS_DEBUG "${CMAKE_C_FLAGS_DEBUG}")
  string(REPLACE "/RTC1" "" CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG}")
  target_compile_options(options INTERFACE /W4 /WX $<$<CONFIG:Debug>:/fsanitize=address>)
  target_link_options(options INTERFACE $<$<CONFIG:Debug>:/INCREMENTAL:NO>)
  # More than on Linux, because the memory checks need more here. The usual 1 MB is too little for a graph.
  target_link_options(options INTERFACE /STACK:33554432)
  # Visual Studio warns about standard C functions such as fopen.
  target_compile_definitions(options INTERFACE _CRT_SECURE_NO_WARNINGS)

  # Without this DLL beside them, debug programs won't start.
  cmake_path(GET CMAKE_C_COMPILER PARENT_PATH compiler_dir)
  set(asan_dll "${compiler_dir}/clang_rt.asan_dynamic-x86_64.dll")
  add_custom_command(TARGET engine POST_BUILD COMMAND_EXPAND_LISTS VERBATIM
    COMMAND ${CMAKE_COMMAND} -E
      "$<IF:$<CONFIG:Debug>,copy_if_different;${asan_dll};$<TARGET_FILE_DIR:engine>,true>")
else()
  set(sanitizers -fsanitize=address,undefined -fno-sanitize-recover=all)
  target_compile_options(options INTERFACE -Wall -Wextra -Wpedantic -Werror
    # Fields we leave out are meant to be 0.
    -Wno-missing-field-initializers
    "$<$<CONFIG:Debug>:${sanitizers}>")
  target_link_options(options INTERFACE "$<$<CONFIG:Debug>:${sanitizers}>")
  # Outside Windows, the maths functions are a separate library.
  target_link_libraries(options INTERFACE m)
endif()

# Windows, mouse and keyboard. Only the parts we use are built.
include(FetchContent)
FetchContent_Declare(SDL3
  URL https://github.com/libsdl-org/SDL/releases/download/release-3.4.22/SDL3-3.4.22.tar.gz
  URL_HASH SHA256=60311d7eb782ba4db8dcf29c01c25e04071973a464a31dd96016dcdbe3ec9427)
set(SDL_SHARED OFF)
set(SDL_STATIC ON)
foreach(part AUDIO CAMERA GPU HAPTIC HIDAPI JOYSTICK SENSOR)
  set(SDL_${part} OFF)
endforeach()
FetchContent_MakeAvailable(SDL3)

# Buttons and sliders. third_party/dear_bindings lets us use this C++ library from C.
FetchContent_Declare(imgui
  URL https://github.com/ocornut/imgui/archive/refs/tags/v1.93.1-docking.tar.gz
  URL_HASH SHA256=055a0b9023905e7ad9c0852706a7b19ca4cc8a34e56f4b25732edb9d8efda961)
FetchContent_MakeAvailable(imgui)
set(bindings ${CMAKE_SOURCE_DIR}/third_party/dear_bindings)
add_library(imgui STATIC
  ${imgui_SOURCE_DIR}/imgui.cpp ${imgui_SOURCE_DIR}/imgui_demo.cpp ${imgui_SOURCE_DIR}/imgui_draw.cpp
  ${imgui_SOURCE_DIR}/imgui_tables.cpp ${imgui_SOURCE_DIR}/imgui_widgets.cpp
  ${imgui_SOURCE_DIR}/backends/imgui_impl_sdl3.cpp ${imgui_SOURCE_DIR}/backends/imgui_impl_sdlrenderer3.cpp
  ${bindings}/dcimgui.cpp ${bindings}/backends/dcimgui_impl_sdl3.cpp
  ${bindings}/backends/dcimgui_impl_sdlrenderer3.cpp)
# SYSTEM means that our strict warnings don't apply to these files.
target_include_directories(imgui SYSTEM PUBLIC ${bindings} ${imgui_SOURCE_DIR}
  PRIVATE ${imgui_SOURCE_DIR}/backends ${bindings}/backends)
target_compile_definitions(imgui PRIVATE IMGUI_DISABLE_DEMO_WINDOWS)
target_link_libraries(imgui PUBLIC SDL3::SDL3-static)

# The font becomes an array in a C file, so that Nodraw needs no font file beside it.
file(READ ${imgui_SOURCE_DIR}/misc/fonts/Roboto-Medium.ttf font_bytes HEX)
string(REGEX REPLACE "(................................)" "\\1\n" font_bytes "${font_bytes}")
string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," font_bytes "${font_bytes}")
file(CONFIGURE OUTPUT ${CMAKE_BINARY_DIR}/font.c CONTENT
"const unsigned char font_data[] = {
${font_bytes}};
const int font_size = sizeof(font_data);
")

# WIN32 means that no console window opens next to ours.
add_executable(nodraw-desktop WIN32
  src/desktop/editor.c src/desktop/export.c src/desktop/eyedropper.c src/desktop/help.c src/desktop/help_example.c
  src/desktop/help_window.c src/desktop/inspector.c src/desktop/interface.c
  src/desktop/layout.c src/desktop/library.c src/desktop/materials.c src/desktop/main.c src/desktop/menu.c src/desktop/number.c
  src/desktop/open.c src/desktop/paint.c
  src/desktop/palette.c src/desktop/picture.c src/desktop/pictures.c src/desktop/points.c src/desktop/previews.c
  src/desktop/recent.c
  src/desktop/settings.c src/desktop/shades.c src/desktop/timeline.c src/desktop/variations.c src/desktop/view.c src/desktop/windows.c
  ${CMAKE_BINARY_DIR}/font.c ${CMAKE_BINARY_DIR}/examples.c)
target_link_libraries(nodraw-desktop PRIVATE engine imgui)

# The files for Godot and the help become texts in the program. A change to one of them runs CMake again.
function(read_as_text name file)
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/${file})
  file(READ ${CMAKE_SOURCE_DIR}/${file} text)
  string(REPLACE "\r" "" text "${text}")
  string(REPLACE "\\" "\\\\" text "${text}")
  string(REPLACE "\"" "\\\"" text "${text}")
  string(REPLACE "\n" "\\n\" \\\n    \"" text "${text}")
  set(${name} "${text}" PARENT_SCOPE)
endfunction()
read_as_text(NODRAW_GODOT_SHADER godot/nodraw_light.gdshader)
read_as_text(NODRAW_GODOT_SHADOW godot/nodraw_shadow.gdshader)
read_as_text(NODRAW_GODOT_SCRIPT godot/nodraw_picture.gd)
read_as_text(NODRAW_HELP docs/help.md)
# One text for each line, because a compiler only takes short ones.
string(REPLACE "\\n\" \\\n    \"" "\",\n    \"" NODRAW_HELP "${NODRAW_HELP}")
string(REPLACE "\\n\" \\\n    \"" "\\n\",\n    \"" NODRAW_GODOT_SHADER "${NODRAW_GODOT_SHADER}")
# In the order of the menu. A line comes after the last one of a group.
foreach(example sword hammer axe random_sword| snowman ghost dragon walk| tree oak flower daisy sunflower|
    bricks island meadow hills sunset| title font button flag)
  string(REPLACE "|" "" file ${example})
  read_as_text(text examples/${file}.txt)
  string(REPLACE "_" " " name ${file})
  string(SUBSTRING ${name} 0 1 first)
  string(TOUPPER ${first} first)
  string(SUBSTRING ${name} 1 -1 rest)
  string(COMPARE NOTEQUAL ${example} ${file} line_after)
  string(APPEND NODRAW_EXAMPLES "    {\"${first}${rest}\", \"${text}\", ${line_after}},\n")
endforeach()
configure_file(src/desktop/examples.c.in ${CMAKE_BINARY_DIR}/examples.c @ONLY)
configure_file(src/desktop/help_text.h.in ${CMAKE_BINARY_DIR}/generated/help_text.h @ONLY)
configure_file(src/desktop/godot.h.in ${CMAKE_BINARY_DIR}/generated/godot.h @ONLY)
target_include_directories(nodraw-desktop PRIVATE src/desktop ${CMAKE_BINARY_DIR}/generated)
target_compile_definitions(nodraw-desktop PRIVATE NODRAW_VERSION="${NODRAW_VERSION}")

enable_testing()
add_test(NAME prints_version COMMAND nodraw)
set_tests_properties(prints_version PROPERTIES
  PASS_REGULAR_EXPRESSION "^Nodraw ${NODRAW_VERSION}\n")

add_test(NAME makes_sword COMMAND nodraw ${CMAKE_SOURCE_DIR}/examples/sword.txt ${CMAKE_BINARY_DIR}/sword.png)
add_test(NAME reports_mistake COMMAND nodraw ${CMAKE_SOURCE_DIR}/tests/mistake.txt mistake.png)
set_tests_properties(reports_mistake PROPERTIES
  PASS_REGULAR_EXPRESSION "mistake.txt, line 2: there is no kind of node called \"Rectangel\"")
add_test(NAME reports_missing_file COMMAND nodraw missing.txt missing.png)
set_tests_properties(reports_missing_file PROPERTIES PASS_REGULAR_EXPRESSION "missing.txt can't be opened")
add_test(NAME refuses_wrong_seed COMMAND nodraw missing.txt sword.png 1.5)
set_tests_properties(refuses_wrong_seed PROPERTIES PASS_REGULAR_EXPRESSION "The seed must be a whole number")
add_test(NAME makes_random_sword COMMAND nodraw
  ${CMAKE_SOURCE_DIR}/examples/random_sword.txt ${CMAKE_BINARY_DIR}/random_sword.png 7)
foreach(example axe bricks button daisy flower hammer dragon flag font ghost hills island meadow oak snowman sunflower sunset title tree walk)
  add_test(NAME makes_${example} COMMAND nodraw ${CMAKE_SOURCE_DIR}/examples/${example}.txt
    ${CMAKE_BINARY_DIR}/${example}.png)
endforeach()
add_test(NAME refuses_other_ending COMMAND nodraw missing.txt sword.txt)
set_tests_properties(refuses_other_ending PROPERTIES PASS_REGULAR_EXPRESSION "must end in .png")

add_executable(image_test tests/image_test.c)
target_link_libraries(image_test PRIVATE engine)
add_test(NAME image COMMAND image_test)

add_executable(png_test tests/png_test.c)
target_link_libraries(png_test PRIVATE engine)
target_compile_definitions(png_test PRIVATE OUTPUT_DIR="${CMAKE_BINARY_DIR}")
add_test(NAME png COMMAND png_test)

# Every example must look exactly like its picture in tests/pictures.
add_executable(pictures_test tests/pictures_test.c)
target_link_libraries(pictures_test PRIVATE engine)
target_compile_definitions(pictures_test PRIVATE SOURCE_DIR="${CMAKE_SOURCE_DIR}" OUTPUT_DIR="${CMAKE_BINARY_DIR}")
file(GLOB examples CONFIGURE_DEPENDS examples/*.txt)
foreach(path ${examples})
  get_filename_component(example ${path} NAME_WE)
  add_test(NAME looks_like_${example} COMMAND pictures_test ${example})
endforeach()

add_executable(point_test tests/point_test.c)
target_link_libraries(point_test PRIVATE engine)
add_test(NAME point COMMAND point_test)

add_executable(noise_test tests/noise_test.c)
target_link_libraries(noise_test PRIVATE engine)
add_test(NAME noise COMMAND noise_test)

add_executable(tile_test tests/tile_test.c)
target_link_libraries(tile_test PRIVATE engine)
add_test(NAME tile COMMAND tile_test)

add_executable(repeat_test tests/repeat_test.c)
target_link_libraries(repeat_test PRIVATE engine)
add_test(NAME repeat COMMAND repeat_test)

add_executable(curve_test tests/curve_test.c)
target_link_libraries(curve_test PRIVATE engine)
add_test(NAME curve COMMAND curve_test)

add_executable(gradient_test tests/gradient_test.c)
target_link_libraries(gradient_test PRIVATE engine)
add_test(NAME gradient COMMAND gradient_test)

add_executable(animation_test tests/animation_test.c)
target_link_libraries(animation_test PRIVATE engine)
add_test(NAME animation COMMAND animation_test)

add_executable(bend_test tests/bend_test.c)
target_link_libraries(bend_test PRIVATE engine)
add_test(NAME bend COMMAND bend_test)

add_executable(panel_test tests/panel_test.c)
target_link_libraries(panel_test PRIVATE engine)
add_test(NAME panel COMMAND panel_test)

add_executable(letters_test tests/letters_test.c)
target_link_libraries(letters_test PRIVATE engine)
add_test(NAME letters COMMAND letters_test)

add_executable(font_test tests/font_test.c)
target_link_libraries(font_test PRIVATE engine)
add_test(NAME font COMMAND font_test)

add_executable(variation_test tests/variation_test.c)
target_link_libraries(variation_test PRIVATE engine)
add_test(NAME variation COMMAND variation_test)

add_executable(colors_test tests/colors_test.c)
target_link_libraries(colors_test PRIVATE engine)
add_test(NAME colors COMMAND colors_test)

add_executable(painting_test tests/painting_test.c)
target_link_libraries(painting_test PRIVATE engine)
add_test(NAME painting COMMAND painting_test)

add_executable(sheet_test tests/sheet_test.c)
target_link_libraries(sheet_test PRIVATE engine)
add_test(NAME sheet COMMAND sheet_test)

add_executable(tileset_test tests/tileset_test.c)
target_link_libraries(tileset_test PRIVATE engine)
add_test(NAME tileset COMMAND tileset_test)

add_executable(shape_test tests/shape_test.c)
target_link_libraries(shape_test PRIVATE engine)
add_test(NAME shape COMMAND shape_test)

add_executable(draw_test tests/draw_test.c)
target_link_libraries(draw_test PRIVATE engine)
target_compile_definitions(draw_test PRIVATE OUTPUT_DIR="${CMAKE_BINARY_DIR}")
add_test(NAME draw COMMAND draw_test)

add_executable(surface_test tests/surface_test.c)
target_link_libraries(surface_test PRIVATE engine)
target_compile_definitions(surface_test PRIVATE OUTPUT_DIR="${CMAKE_BINARY_DIR}")
add_test(NAME surface COMMAND surface_test)

add_executable(shade_test tests/shade_test.c)
target_link_libraries(shade_test PRIVATE engine)
add_test(NAME shade COMMAND shade_test)

add_executable(part_test tests/part_test.c)
target_link_libraries(part_test PRIVATE engine)
add_test(NAME part COMMAND part_test)

add_executable(outline_test tests/outline_test.c)
target_link_libraries(outline_test PRIVATE engine)
add_test(NAME outline COMMAND outline_test)

add_executable(graph_test tests/graph_test.c)
target_link_libraries(graph_test PRIVATE engine)
add_test(NAME graph COMMAND graph_test)

add_executable(nodes_test tests/nodes_test.c)
target_link_libraries(nodes_test PRIVATE engine)
target_compile_definitions(nodes_test PRIVATE OUTPUT_DIR="${CMAKE_BINARY_DIR}")
add_test(NAME nodes COMMAND nodes_test)

add_executable(run_test tests/run_test.c)
target_link_libraries(run_test PRIVATE engine)
target_compile_definitions(run_test PRIVATE OUTPUT_DIR="${CMAKE_BINARY_DIR}")
add_test(NAME run COMMAND run_test)

add_executable(token_test tests/token_test.c)
target_link_libraries(token_test PRIVATE engine)
add_test(NAME token COMMAND token_test)

add_executable(read_test tests/read_test.c)
target_link_libraries(read_test PRIVATE engine)
target_compile_definitions(read_test PRIVATE OUTPUT_DIR="${CMAKE_BINARY_DIR}")
add_test(NAME read COMMAND read_test)

add_executable(write_test tests/write_test.c)
target_link_libraries(write_test PRIVATE engine)
target_compile_definitions(write_test PRIVATE EXAMPLES_DIR="${CMAKE_SOURCE_DIR}/examples")
add_test(NAME write COMMAND write_test)

add_executable(history_test tests/history_test.c)
target_link_libraries(history_test PRIVATE engine)
add_test(NAME history COMMAND history_test)

add_executable(ramp_test tests/ramp_test.c)
target_link_libraries(ramp_test PRIVATE engine)
add_test(NAME ramp COMMAND ramp_test)

add_executable(seed_test tests/seed_test.c)
target_link_libraries(seed_test PRIVATE engine)
add_test(NAME seed COMMAND seed_test)

add_executable(view_test tests/view_test.c src/desktop/view.c)
target_include_directories(view_test PRIVATE src/desktop)
target_link_libraries(view_test PRIVATE options)
add_test(NAME view COMMAND view_test)

add_executable(help_test tests/help_test.c src/desktop/help.c)
target_include_directories(help_test PRIVATE src/desktop ${CMAKE_BINARY_DIR}/generated)
target_link_libraries(help_test PRIVATE engine)
add_test(NAME help COMMAND help_test)

add_executable(layout_test tests/layout_test.c src/desktop/layout.c)
target_include_directories(layout_test PRIVATE src/desktop)
target_link_libraries(layout_test PRIVATE engine)
add_test(NAME layout COMMAND layout_test)
