# The game: the translated Fénix processes.

if(MSVC)
    # MSVC 2019 (14.29) miscompiles exception handling in large C++20 coroutines
    # when optimising: the exception the runtime throws to stop a process that
    # was just killed (fx::ProcessKilled) escapes the coroutine and ends the
    # program (it happened in tour_mode() when inicio() kills it). The game
    # logic is light, so it is built without optimisations; the runtime keeps them.
    foreach(config RELEASE RELWITHDEBINFO MINSIZEREL)
        string(REGEX REPLACE "/O[12xs]" "/Od" CMAKE_CXX_FLAGS_${config} "${CMAKE_CXX_FLAGS_${config}}")
        string(REGEX REPLACE "/Ob[12]" "/Ob0" CMAKE_CXX_FLAGS_${config} "${CMAKE_CXX_FLAGS_${config}}")
    endforeach()
endif()

file(GLOB_RECURSE GAME_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/*.cpp)
add_executable(pixpang WIN32 ${GAME_SOURCES})
target_link_libraries(pixpang PRIVATE fxrt)

# The flags of the Online screen (tools/make_flags.py) go into the program as
# bytes: banderas.inc includes banderas_png.inc.
file(READ ${CMAKE_CURRENT_SOURCE_DIR}/banderas.png FLAGS_HEX HEX)
string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," FLAGS_HEX "${FLAGS_HEX}")
file(CONFIGURE OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/banderas_png.inc CONTENT "${FLAGS_HEX}\n")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS banderas.png)
target_include_directories(pixpang PRIVATE ${CMAKE_CURRENT_BINARY_DIR})
set_source_files_properties(online.cpp PROPERTIES COMPILE_DEFINITIONS "PIXPANG_DEFAULT_SERVER=\"${PIXPANG_DEFAULT_SERVER}\"")
if(MSVC)
    # Processes are big coroutines with many locals. The translated code keeps
    # Fénix's idioms on purpose (constant conditions, locals shadowing globals,
    # implicit int -> byte truncation, bool/int mixes, code after an
    # IF(classic==0) RETURN), so those warnings are off.
    target_compile_options(pixpang PRIVATE /bigobj
        /wd4127 /wd4244 /wd4245 /wd4267 /wd4389 /wd4018 /wd4456 /wd4457 /wd4458 /wd4459 /wd4702 /wd4805 /wd4706)
    # The map file turns the offsets printed after a crash into function names
    # (tools/resolve_crash.py).
    target_link_options(pixpang PRIVATE /MAP)
endif()
