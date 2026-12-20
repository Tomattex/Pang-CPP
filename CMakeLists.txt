cmake_minimum_required(VERSION 3.24)
project(PixPangPort LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
# Static CRT so the final executable needs no redistributable DLLs.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)  # used by tools/compile.bat

# --- Game server (online play) -------------------------------------------------
# The list of open games and the bridge between players. A small standalone
# program with no SDL, so it also builds on a Linux server:
#   cmake -S . -B build-server -DPIXPANG_SERVER_ONLY=ON -DCMAKE_BUILD_TYPE=Release
#   cmake --build build-server
option(PIXPANG_SERVER_ONLY "Build only the game server" OFF)
option(PIXPANG_SANITIZE "Build the game server with AddressSanitizer (testing)" OFF)
add_executable(pixpang-server src/tools/server.cpp src/engine/socket.cpp)
target_include_directories(pixpang-server PRIVATE src)
if(WIN32)
    target_link_libraries(pixpang-server PRIVATE ws2_32 iphlpapi)
endif()
if(MSVC)
    target_compile_options(pixpang-server PRIVATE /W4 /permissive- /utf-8 /EHsc)
else()
    target_compile_options(pixpang-server PRIVATE -Wall -Wextra)
endif()
if(PIXPANG_SANITIZE)
    if(MSVC)
        target_compile_options(pixpang-server PRIVATE /fsanitize=address /Zi)
        target_link_options(pixpang-server PRIVATE /INCREMENTAL:NO /DEBUG)
    else()
        target_compile_options(pixpang-server PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer -g)
        target_link_options(pixpang-server PRIVATE -fsanitize=address,undefined)
    endif()
endif()
if(PIXPANG_SERVER_ONLY)
    return()
endif()

# The game server the Online screen uses when online.cfg names none
# (address[:port]; the port defaults to 7778).
set(PIXPANG_DEFAULT_SERVER "pix-server.toms3.cc" CACHE STRING "Game server used when online.cfg names none")

include(FetchContent)

set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
FetchContent_Declare(SDL3
    URL https://github.com/libsdl-org/SDL/releases/download/release-3.4.16/SDL3-3.4.16.tar.gz
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
FetchContent_MakeAvailable(SDL3)

# Impulse Tracker music (.it), as SDL_mixer played it with MikMod: the older
# PiX Pangs use it. libxmp-lite (MIT) also reads MOD and S3M.
set(BUILD_STATIC ON CACHE BOOL "" FORCE)
set(BUILD_SHARED OFF CACHE BOOL "" FORCE)
FetchContent_Declare(libxmp_lite
    URL https://github.com/libxmp/libxmp/releases/download/libxmp-4.7.4/libxmp-lite-4.7.4.tar.gz
    URL_HASH SHA256=d4b6108b6e8c7ecc106403bc4bab28fb46686867a7b5247567371ad557634c12
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
FetchContent_MakeAvailable(libxmp_lite)

# JPEG pictures as the original decoded them: SDL_image 1.2 with the IJG's
# libjpeg 6b (the jpeg.dll next to it). Its decoder, compiled here with a
# jconfig.h of ours (third_party/ijg); src/engine/jpeg_decode.c uses it.
FetchContent_Declare(ijg_jpeg
    URL https://www.ijg.org/files/jpegsrc.v6b.tar.gz http://www.ijg.org/files/jpegsrc.v6b.tar.gz
    URL_HASH SHA256=75c3ec241e9996504fe02a9ed4d12f16b74ade713972f3db9e65ce95cd27e35d
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
FetchContent_MakeAvailable(ijg_jpeg)
set(IJG_SOURCES jcomapi jdapimin jdapistd jdcoefct jdcolor jddctmgr jdhuff jdinput jdmainct jdmarker jdmaster
    jdmerge jdphuff jdpostct jdsample jerror jidctflt jidctfst jidctint jidctred jmemmgr jmemnobs jquant1 jquant2 jutils)
list(TRANSFORM IJG_SOURCES PREPEND ${ijg_jpeg_SOURCE_DIR}/)
list(TRANSFORM IJG_SOURCES APPEND .c)
add_library(ijg_jpeg STATIC ${IJG_SOURCES})
target_include_directories(ijg_jpeg PUBLIC ${CMAKE_SOURCE_DIR}/third_party/ijg ${ijg_jpeg_SOURCE_DIR})
target_compile_options(ijg_jpeg PRIVATE $<IF:$<C_COMPILER_ID:MSVC>,/W0,-w>)

# --- Fénix-compatible runtime ------------------------------------------------
add_library(fxrt STATIC
    src/engine/stb_impl.cpp
    src/engine/codecs_impl.c
    src/engine/jpeg_decode.c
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
    src/engine/socket.cpp
    src/engine/journal.cpp
    src/engine/net.cpp
    src/engine/overlay.cpp
    src/engine/replay.cpp
    src/engine/ranking.cpp
    src/engine/flags.cpp
)
# The countries' flags (tools/make_flags.py) go into the programs as bytes:
# engine/banderas.inc includes banderas_png.inc.
file(READ ${CMAKE_SOURCE_DIR}/src/engine/banderas.png FLAGS_HEX HEX)
string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," FLAGS_HEX "${FLAGS_HEX}")
file(CONFIGURE OUTPUT ${CMAKE_BINARY_DIR}/generated/banderas_png.inc CONTENT "${FLAGS_HEX}\n")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS src/engine/banderas.png)
target_include_directories(fxrt PUBLIC src)
target_include_directories(fxrt SYSTEM PRIVATE third_party/stb third_party/jar_xm ${CMAKE_BINARY_DIR}/generated)
target_link_libraries(fxrt PUBLIC SDL3::SDL3-static PRIVATE xmp_lite_static ijg_jpeg)
if(WIN32)
    target_link_libraries(fxrt PUBLIC ws2_32 iphlpapi)
endif()

# Online play only connects builds of the same code: the git commit names it.
execute_process(COMMAND git rev-parse --short=12 HEAD WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
                OUTPUT_VARIABLE PIXPANG_BUILD_ID OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
if(NOT PIXPANG_BUILD_ID)
    set(PIXPANG_BUILD_ID "dev")
endif()
# Configure again when the commit changes, so the ID never falls behind.
if(EXISTS ${CMAKE_SOURCE_DIR}/.git/HEAD)
    file(READ ${CMAKE_SOURCE_DIR}/.git/HEAD PIXPANG_GIT_HEAD)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/.git/HEAD)
    if(PIXPANG_GIT_HEAD MATCHES "^ref: ([^\n]+)" AND EXISTS ${CMAKE_SOURCE_DIR}/.git/${CMAKE_MATCH_1})
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/.git/${CMAKE_MATCH_1})
    endif()
    if(EXISTS ${CMAKE_SOURCE_DIR}/.git/packed-refs)
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/.git/packed-refs)
    endif()
endif()
set_source_files_properties(src/engine/net.cpp PROPERTIES COMPILE_DEFINITIONS "PIXPANG_BUILD_ID=\"${PIXPANG_BUILD_ID}\"")

# Third-party C decoders: build them quietly.
set_source_files_properties(src/engine/codecs_impl.c PROPERTIES COMPILE_OPTIONS "$<$<C_COMPILER_ID:MSVC>:/W0>")

if(MSVC)
    target_compile_options(fxrt PUBLIC "$<$<COMPILE_LANGUAGE:CXX>:/W4;/permissive-;/utf-8;/EHsc>")
else()
    target_compile_options(fxrt PUBLIC -Wall -Wextra)
endif()

# --- The game ----------------------------------------------------------------
add_subdirectory(src/game)

# --- Launcher ----------------------------------------------------------------
# What a player opens: starts the game and changes a few settings.
add_executable(pixpang-launcher WIN32 src/launcher/launcher.cpp src/launcher/settings.cpp)
target_link_libraries(pixpang-launcher PRIVATE fxrt)
set_source_files_properties(src/launcher/settings.cpp PROPERTIES COMPILE_DEFINITIONS "PIXPANG_DEFAULT_SERVER=\"${PIXPANG_DEFAULT_SERVER}\"")
if(WIN32)
    target_sources(pixpang-launcher PRIVATE src/launcher/launcher.rc)
endif()

# --- Fénix interpreter -------------------------------------------------------
# Runs the compiled programs (.dcb) of the versions that are not translated.
add_executable(pixpang-fxi WIN32 src/fxi/main.cpp src/fxi/dcb.cpp src/fxi/vm.cpp src/fxi/sysprocs.cpp)
target_link_libraries(pixpang-fxi PRIVATE fxrt)
if(MSVC)
    target_link_options(pixpang-fxi PRIVATE /MAP)  # for tools/resolve_crash.py
endif()

# --- Tools -------------------------------------------------------------------
add_executable(fxview src/tools/fxview.cpp)
target_link_libraries(fxview PRIVATE fxrt)

# --- Tests -------------------------------------------------------------------
enable_testing()
add_executable(fxtest src/tests/fxtest.cpp)
target_link_libraries(fxtest PRIVATE fxrt)
add_test(NAME fxtest COMMAND fxtest WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
