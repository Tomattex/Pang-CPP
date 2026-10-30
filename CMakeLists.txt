cmake_minimum_required(VERSION 3.24)
project(PixPangPort LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
# Static CRT so the final executable needs no redistributable DLLs.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)  # used by tools/compile.bat

include(FetchContent)

set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
FetchContent_Declare(SDL3
    URL https://github.com/libsdl-org/SDL/releases/download/release-3.4.16/SDL3-3.4.16.tar.gz
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
FetchContent_MakeAvailable(SDL3)

# --- Fénix-compatible runtime ------------------------------------------------
add_library(fxrt STATIC
    src/engine/stb_impl.cpp
    src/engine/codecs_impl.c
    src/engine/audio.cpp
    src/engine/fileio.cpp
    src/engine/files.cpp
    src/engine/graphics.cpp
    src/engine/font.cpp
    src/engine/text.cpp
    src/engine/input.cpp
    src/engine/process.cpp
    src/engine/collision.cpp
    src/engine/crash.cpp
    src/engine/render.cpp
    src/engine/runtime.cpp
)
target_include_directories(fxrt PUBLIC src)
target_include_directories(fxrt SYSTEM PRIVATE third_party/stb third_party/jar_xm)
target_link_libraries(fxrt PUBLIC SDL3::SDL3-static)

# Third-party C decoders: build them quietly.
set_source_files_properties(src/engine/codecs_impl.c PROPERTIES COMPILE_OPTIONS "$<$<C_COMPILER_ID:MSVC>:/W0>")

if(MSVC)
    target_compile_options(fxrt PUBLIC "$<$<COMPILE_LANGUAGE:CXX>:/W4;/permissive-;/utf-8;/EHsc>")
else()
    target_compile_options(fxrt PUBLIC -Wall -Wextra)
endif()

# --- The game ----------------------------------------------------------------
add_subdirectory(src/game)

# --- Tools -------------------------------------------------------------------
add_executable(fxview src/tools/fxview.cpp)
target_link_libraries(fxview PRIVATE fxrt)

# --- Tests -------------------------------------------------------------------
enable_testing()
add_executable(fxtest src/tests/fxtest.cpp)
target_link_libraries(fxtest PRIVATE fxrt)
add_test(NAME fxtest COMMAND fxtest WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
