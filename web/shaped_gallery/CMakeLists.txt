cmake_minimum_required(VERSION 3.24)
project(cui_shaped_gallery LANGUAGES C CXX)

if(NOT CMAKE_SYSTEM_NAME STREQUAL "WASI" OR NOT CUI_GALLERY_SOURCES OR NOT CUI_GALLERY_EXPORTS)
  message(FATAL_ERROR "Configure the shaped gallery with scripts/build_web.py")
endif()

include(font_provider.cmake)
configure_file("${freetype_SOURCE_DIR}/docs/FTL.TXT" licenses/FreeType.txt COPYONLY)
configure_file("${harfbuzz_SOURCE_DIR}/COPYING" licenses/HarfBuzz.txt COPYONLY)
configure_file("${CUI_ROOT}/third_party/sheenbidi/LICENSE" licenses/SheenBidi.txt COPYONLY)
list(TRANSFORM CUI_GALLERY_SOURCES PREPEND "${CUI_ROOT}/")
add_executable(gallery
  ${CUI_GALLERY_SOURCES}
  "${CUI_ROOT}/src/text/cui_bidi.c"
  "${CUI_ROOT}/src/text/cui_text.c"
  "${CUI_ROOT}/web/modules/cui_shaped_text_bridge.c")
set_target_properties(gallery PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF
  LINKER_LANGUAGE CXX SUFFIX ".wasm")
target_include_directories(gallery PRIVATE "${CUI_ROOT}/include" "${CUI_ROOT}/third_party/clay"
  "${harfbuzz_SOURCE_DIR}/src" "${harfbuzz_BINARY_DIR}/src")
target_compile_definitions(gallery PRIVATE CUI_TEXT_BIDI CUI_HAS_TEXT=1 CUI_GALLERY_SHAPED_TEXT=1)
target_compile_options(gallery PRIVATE ${WASM_SJLJ} -Wall -Wextra -Wpedantic -Werror)
target_link_libraries(gallery PRIVATE sheenbidi harfbuzz freetype m setjmp)
if(CUI_GALLERY_REGEX_LIBRARY)
  set_property(SOURCE "${CUI_ROOT}/web/gallery.c" APPEND PROPERTY COMPILE_DEFINITIONS CUI_GALLERY_REGEX=1)
  target_link_libraries(gallery PRIVATE "${CUI_GALLERY_REGEX_LIBRARY}")
endif()
target_link_options(gallery PRIVATE -mexec-model=reactor -mexception-handling
  -Wl,-z,stack-size=8388608 -Wl,--strip-debug)
foreach(symbol IN LISTS CUI_GALLERY_EXPORTS)
  target_link_options(gallery PRIVATE "-Wl,--export=${symbol}")
endforeach()
