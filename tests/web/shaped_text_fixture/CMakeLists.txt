cmake_minimum_required(VERSION 3.24)
project(cui_wasm_shaped_text_fixture LANGUAGES C CXX)

if(NOT CMAKE_SYSTEM_NAME STREQUAL "WASI")
  message(FATAL_ERROR "Configure with the WASI SDK 34 toolchain")
endif()

include("${CMAKE_CURRENT_LIST_DIR}/../../../web/shaped_gallery/font_provider.cmake")

add_executable(probe probe.c
  "${CUI_ROOT}/web/modules/cui_shaped_text_bridge.c"
  "${CUI_ROOT}/backends/software/cui_software.c"
  "${CUI_ROOT}/src/core/cui.c"
  "${CUI_ROOT}/src/core/cui_background.c"
  "${CUI_ROOT}/src/text/cui_bidi.c"
  "${CUI_ROOT}/src/text/cui_text.c")
set_target_properties(probe PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF
  LINKER_LANGUAGE CXX SUFFIX ".wasm")
target_include_directories(probe PRIVATE "${CUI_ROOT}/include" "${CUI_ROOT}/web/modules" "${CUI_ROOT}/third_party/clay"
  "${harfbuzz_SOURCE_DIR}/src" "${harfbuzz_BINARY_DIR}/src")
target_compile_definitions(probe PRIVATE CUI_TEXT_BIDI CUI_HAS_TEXT=1)
target_compile_options(probe PRIVATE ${WASM_SJLJ} -UNDEBUG -Wall -Wextra -Wpedantic -Werror)
target_link_libraries(probe PRIVATE sheenbidi harfbuzz freetype m setjmp)
target_link_options(probe PRIVATE -mexec-model=reactor -mexception-handling
  -Wl,-z,stack-size=8388608 -Wl,--strip-debug -Wl,--export=malloc -Wl,--export=free)
foreach(symbol probe_init probe_shaping probe_reject_tracking probe_render probe_rows probe_pixels probe_destroy
    probe_commands probe_command gallery_prepare_shaped_text gallery_shaped_text_field
    gallery_shaped_text_pixels gallery_shaped_text_key gallery_shaped_text_key_data)
  target_link_options(probe PRIVATE "-Wl,--export=${symbol}")
endforeach()
