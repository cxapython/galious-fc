cmake_minimum_required(VERSION 3.20)
set(CMAKE_OSX_ARCHITECTURES "arm64" CACHE STRING "Target macOS architectures")
set(CMAKE_OSX_DEPLOYMENT_TARGET "15.0" CACHE STRING "Minimum macOS version")
project(GaliousFC VERSION 0.3.0 LANGUAGES C CXX)

if(NOT CMAKE_SYSTEM_NAME STREQUAL "Darwin" OR NOT CMAKE_OSX_ARCHITECTURES STREQUAL "arm64")
    message(FATAL_ERROR "GaliousFC currently targets arm64 macOS only")
endif()

option(GALIOUS_USE_SYSTEM_SDL2 "Use an installed SDL2 even if sources are staged" OFF)
set(GALIOUS_SDL2_SOURCE_DIR "" CACHE PATH "Path to an SDL2 source checkout; empty selects vendored-if-present, then installed SDL2")
if(NOT GALIOUS_USE_SYSTEM_SDL2 AND NOT GALIOUS_SDL2_SOURCE_DIR AND EXISTS "${PROJECT_SOURCE_DIR}/third_party/SDL2/CMakeLists.txt")
    set(GALIOUS_SDL2_SOURCE_DIR "${PROJECT_SOURCE_DIR}/third_party/SDL2")
endif()

if(NOT GALIOUS_USE_SYSTEM_SDL2 AND GALIOUS_SDL2_SOURCE_DIR)
    set(SDL_SHARED OFF)
    set(SDL_STATIC ON)
    set(SDL_TEST OFF)
    set(SDL_TESTS OFF)
    set(SDL_INSTALL OFF)
    add_subdirectory("${GALIOUS_SDL2_SOURCE_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/sdl2" EXCLUDE_FROM_ALL)
    set(galious_sdl2_target SDL2::SDL2-static)
    set(galious_sdl2_is_vendored TRUE)
    message(STATUS "GaliousFC SDL2: vendored static (${GALIOUS_SDL2_SOURCE_DIR})")
else()
    find_package(SDL2 2.0.18 CONFIG REQUIRED)
    if(TARGET SDL2::SDL2-static)
        set(galious_sdl2_target SDL2::SDL2-static)
    else()
        set(galious_sdl2_target SDL2::SDL2)
    endif()
    message(STATUS "GaliousFC SDL2: installed (${galious_sdl2_target})")
endif()

add_library(galious_core STATIC src/game.cpp src/world.cpp src/save.cpp)
target_compile_features(galious_core PUBLIC cxx_std_17)
target_include_directories(galious_core PUBLIC src)
set_target_properties(galious_core PROPERTIES CXX_EXTENSIONS OFF)

add_executable(GaliousFC MACOSX_BUNDLE src/main.cpp src/art.cpp src/sound.cpp)
if(galious_sdl2_is_vendored)
    set(sdl2_notice "${GALIOUS_SDL2_SOURCE_DIR}/LICENSE.txt")
    set_source_files_properties("${sdl2_notice}" PROPERTIES MACOSX_PACKAGE_LOCATION "Resources/Notices/SDL2")
    set(hidapi_notice "${GALIOUS_SDL2_SOURCE_DIR}/src/hidapi/LICENSE-bsd.txt")
    set_source_files_properties("${hidapi_notice}" PROPERTIES MACOSX_PACKAGE_LOCATION "Resources/Notices/SDL2/HIDAPI")
    set(yuv_notice "${GALIOUS_SDL2_SOURCE_DIR}/src/video/yuv2rgb/LICENSE")
    set_source_files_properties("${yuv_notice}" PROPERTIES MACOSX_PACKAGE_LOCATION "Resources/Notices/SDL2/yuv2rgb")
    target_sources(GaliousFC PRIVATE "${sdl2_notice}" "${hidapi_notice}" "${yuv_notice}")
endif()
target_compile_features(GaliousFC PRIVATE cxx_std_17)
set_target_properties(GaliousFC PROPERTIES
    CXX_EXTENSIONS OFF
    MACOSX_BUNDLE_BUNDLE_NAME "Galious FC"
    MACOSX_BUNDLE_GUI_IDENTIFIER "local.galiousfc.macos"
    MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
    MACOSX_BUNDLE_BUNDLE_VERSION "4"
)
target_link_libraries(GaliousFC PRIVATE galious_core ${galious_sdl2_target})

# Local ad-hoc bundle signature only; distribution signing is a separate step.
find_program(GALIOUS_CODESIGN codesign REQUIRED)
add_custom_command(TARGET GaliousFC POST_BUILD
    COMMAND "${GALIOUS_CODESIGN}" --force --sign - "$<TARGET_BUNDLE_DIR:GaliousFC>"
    VERBATIM
)

include(CTest)
if(BUILD_TESTING)
    add_executable(galious_replay_test tests/replay.cpp src/art.cpp)
    target_link_libraries(galious_replay_test PRIVATE galious_core)
    add_test(NAME deterministic_replay COMMAND galious_replay_test)
    add_executable(galious_campaign_test tests/campaign.cpp src/art.cpp)
    target_link_libraries(galious_campaign_test PRIVATE galious_core)
    add_test(NAME complete_campaign_replay COMMAND galious_campaign_test)
    add_test(NAME sdl_input COMMAND GaliousFC --verify-input)
    set_tests_properties(sdl_input PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=dummy")
    add_test(NAME sdl_audio COMMAND GaliousFC --verify-audio)
    set_tests_properties(sdl_audio PROPERTIES ENVIRONMENT "SDL_AUDIODRIVER=dummy")
    find_package(Python3 3.9 QUIET COMPONENTS Interpreter)
    if(Python3_Interpreter_FOUND)
        add_test(NAME inspect_rom_unit COMMAND "${Python3_EXECUTABLE}" "${PROJECT_SOURCE_DIR}/tests/test_inspect_rom.py")
        add_test(NAME probe_room_unit COMMAND "${Python3_EXECUTABLE}" "${PROJECT_SOURCE_DIR}/tests/test_probe_room.py")
    else()
        message(STATUS "Python 3.9+ not found; skipping offline ROM-tool tests")
    endif()
endif()
