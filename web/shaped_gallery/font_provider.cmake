include(FetchContent)
set(CMAKE_POLICY_DEFAULT_CMP0077 NEW)
set(FT_DISABLE_ZLIB ON)
set(FT_DISABLE_BZIP2 ON)
set(FT_DISABLE_PNG ON)
set(FT_DISABLE_HARFBUZZ ON)
set(FT_DISABLE_BROTLI ON)
set(HB_BUILD_UTILS OFF)
set(HB_BUILD_SUBSET OFF)
set(HB_BUILD_RASTER OFF)
set(HB_BUILD_VECTOR OFF)
set(HB_BUILD_GPU OFF)
set(CMAKE_DISABLE_FIND_PACKAGE_Threads ON)
set(HAVE_MMAP OFF CACHE BOOL "WASI has no memory-mapped files")
set(HAVE_MPROTECT OFF CACHE BOOL "WASI has no mprotect")
FetchContent_Declare(freetype
  URL https://codeload.github.com/freetype/freetype/tar.gz/0a0221a1347e2f1e07c395263540026e9a0aa7c7
  URL_HASH SHA256=11cd478953fc1d382f20a233b8e2aed6c31b47cbf0568c4bdb3334bcc1550698)
FetchContent_Declare(harfbuzz
  URL https://codeload.github.com/harfbuzz/harfbuzz/tar.gz/35f656a1a2bab548ea7f54a6dd3fba2b09680d14
  URL_HASH SHA256=f4d39fc3216d82d01ba2a18ba03a05b69f60510585b764784224a5f51f372a38)
FetchContent_MakeAvailable(freetype harfbuzz)

# FreeType handles some font-table validation failures with setjmp/longjmp.
# Use the standardized WebAssembly exception instructions for these jumps.
set(WASM_SJLJ "SHELL:-mllvm -wasm-enable-sjlj" "SHELL:-mllvm -wasm-use-legacy-eh=false"
  -mexception-handling)
target_compile_options(freetype PRIVATE ${WASM_SJLJ})
target_compile_options(harfbuzz PRIVATE ${WASM_SJLJ})
target_compile_definitions(harfbuzz PRIVATE HB_NO_MT HB_NO_MMAP)

get_filename_component(CUI_ROOT "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)
add_library(sheenbidi STATIC "${CUI_ROOT}/third_party/sheenbidi/Source/SheenBidi.c")
target_include_directories(sheenbidi PUBLIC "${CUI_ROOT}/third_party/sheenbidi/Headers"
  PRIVATE "${CUI_ROOT}/third_party/sheenbidi/Source")
target_compile_definitions(sheenbidi PRIVATE SB_CONFIG_UNITY)
