cmake_minimum_required(VERSION 3.20)
set(CMAKE_OSX_ARCHITECTURES "arm64" CACHE STRING "Target Apple architectures")
if(CMAKE_SYSTEM_NAME STREQUAL "iOS")
    set(CMAKE_OSX_DEPLOYMENT_TARGET "16.0" CACHE STRING "Minimum iOS version")
else()
    set(CMAKE_OSX_DEPLOYMENT_TARGET "15.0" CACHE STRING "Minimum macOS version")
endif()
project(GaliousFC VERSION 0.5.0 LANGUAGES C CXX)

if(NOT CMAKE_SYSTEM_NAME MATCHES "^(Darwin|iOS)$" OR NOT CMAKE_OSX_ARCHITECTURES STREQUAL "arm64")
    message(FATAL_ERROR "GaliousFC targets arm64 macOS and iOS only")
endif()
if(CMAKE_SYSTEM_NAME STREQUAL "iOS")
    set(galious_ios TRUE)
    enable_language(OBJCXX)
    set(SDL_VULKAN OFF)
endif()

option(GALIOUS_USE_SYSTEM_SDL2 "Use an installed SDL2 even if sources are staged" OFF)
set(GALIOUS_SDL2_SOURCE_DIR "" CACHE PATH "Path to an SDL2 source checkout; empty selects vendored-if-present, then installed SDL2")
if(NOT GALIOUS_USE_SYSTEM_SDL2 AND NOT GALIOUS_SDL2_SOURCE_DIR AND EXISTS "${PROJECT_SOURCE_DIR}/third_party/SDL2/CMakeLists.txt")
    set(GALIOUS_SDL2_SOURCE_DIR "${PROJECT_SOURCE_DIR}/third_party/SDL2")
endif()

if(galious_ios AND (GALIOUS_USE_SYSTEM_SDL2 OR NOT GALIOUS_SDL2_SOURCE_DIR))
    message(FATAL_ERROR "The iOS target requires vendored SDL2")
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

add_library(galious_rom STATIC src/rom_assets.cpp src/rom_sound.cpp src/rom_import.cpp src/fc_map.cpp src/fc_map_cache.cpp src/fc_game.cpp src/fc_save.cpp)
target_include_directories(galious_rom PUBLIC src)
target_compile_features(galious_rom PUBLIC cxx_std_17)
if(NOT galious_ios)
    add_executable(galious_extract_art tools/extract_art.cpp)
    target_link_libraries(galious_extract_art PRIVATE galious_rom)
    add_executable(galious_extract_score tools/extract_score.cpp)
    target_link_libraries(galious_extract_score PRIVATE galious_rom)
    add_executable(galious_render_fc_map tools/render_fc_map.cpp)
    target_link_libraries(galious_render_fc_map PRIVATE galious_rom)
endif()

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
    MACOSX_BUNDLE_BUNDLE_VERSION "5"
)
target_link_libraries(GaliousFC PRIVATE galious_core galious_rom ${galious_sdl2_target})

# Private iOS variant only. Neither normal packaging script sets this path.
set(GALIOUS_IOS_BUNDLED_MEDIA "" CACHE FILEPATH "Optional local original-media.cache for a private iOS build")
if(GALIOUS_IOS_BUNDLED_MEDIA)
    get_filename_component(media_name "${GALIOUS_IOS_BUNDLED_MEDIA}" NAME)
    if(NOT galious_ios OR NOT IS_ABSOLUTE "${GALIOUS_IOS_BUNDLED_MEDIA}"
       OR NOT media_name STREQUAL "original-media.cache"
       OR NOT EXISTS "${GALIOUS_IOS_BUNDLED_MEDIA}" OR IS_DIRECTORY "${GALIOUS_IOS_BUNDLED_MEDIA}")
        message(FATAL_ERROR "Private iOS media requires an absolute path to an existing original-media.cache")
    endif()
    set_source_files_properties("${GALIOUS_IOS_BUNDLED_MEDIA}" PROPERTIES
        MACOSX_PACKAGE_LOCATION "Resources/BundledMedia")
    target_sources(GaliousFC PRIVATE "${GALIOUS_IOS_BUNDLED_MEDIA}")
    target_compile_definitions(GaliousFC PRIVATE GALIOUS_IOS_BUNDLED_MEDIA=1)
endif()

if(galious_ios)
    target_sources(GaliousFC PRIVATE src/mobile_controls.cpp src/ios_platform.mm)
    target_compile_definitions(GaliousFC PRIVATE GALIOUS_IOS=1)
    set_source_files_properties(src/ios_platform.mm PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
    target_link_libraries(GaliousFC PRIVATE SDL2::SDL2main "-framework UIKit" "-framework UniformTypeIdentifiers")
    if(CMAKE_OSX_SYSROOT MATCHES "[Ii][Pp]hone[Oo][Ss]")
        target_link_options(GaliousFC PRIVATE "LINKER:-no_adhoc_codesign")
    endif()
    set_target_properties(GaliousFC PROPERTIES
        OBJCXX_STANDARD 17
        MACOSX_BUNDLE_GUI_IDENTIFIER "local.galiousfc"
        MACOSX_BUNDLE_INFO_PLIST "${PROJECT_SOURCE_DIR}/ios/Info.plist.in"
        XCODE_ATTRIBUTE_PRODUCT_BUNDLE_IDENTIFIER "local.galiousfc"
        XCODE_ATTRIBUTE_TARGETED_DEVICE_FAMILY "1,2"
        XCODE_ATTRIBUTE_CODE_SIGN_IDENTITY ""
        XCODE_ATTRIBUTE_CODE_SIGNING_ALLOWED "NO"
        XCODE_ATTRIBUTE_CODE_SIGNING_REQUIRED "NO"
    )
else()
    # Local ad-hoc bundle signature only; distribution signing is a separate step.
    find_program(GALIOUS_CODESIGN codesign REQUIRED)
    add_custom_command(TARGET GaliousFC POST_BUILD
        COMMAND "${GALIOUS_CODESIGN}" --force --sign - "$<TARGET_BUNDLE_DIR:GaliousFC>"
        VERBATIM
    )
endif()

include(CTest)
if(BUILD_TESTING AND NOT galious_ios)
    add_executable(galious_rom_test tests/rom_assets.cpp)
    target_link_libraries(galious_rom_test PRIVATE galious_rom)
    add_test(NAME rom_assets_unit COMMAND galious_rom_test)
    add_executable(galious_fc_map_test tests/fc_map.cpp)
    target_link_libraries(galious_fc_map_test PRIVATE galious_rom)
    add_test(NAME native_fc_map_unit COMMAND galious_fc_map_test)
    add_executable(galious_fc_play_test tests/fc_play.cpp)
    target_include_directories(galious_fc_play_test PRIVATE tools)
    target_link_libraries(galious_fc_play_test PRIVATE galious_rom)
    foreach(native_test ladder doors actors arena save cache)
        add_test(NAME native_fc_${native_test} COMMAND galious_fc_play_test ${native_test})
    endforeach()
    add_executable(galious_fc_route_solver tools/fc_route_solver.cpp)
    target_include_directories(galious_fc_route_solver PRIVATE tests)
    target_link_libraries(galious_fc_route_solver PRIVATE galious_rom)
    set(GALIOUS_TEST_ROM "" CACHE FILEPATH "Optional external pinned [f1] ROM for local native gameplay verification")
    if(GALIOUS_TEST_ROM)
        add_test(NAME native_fc_opening COMMAND galious_fc_play_test opening "${GALIOUS_TEST_ROM}")
        add_test(NAME native_fc_release_prefix COMMAND galious_fc_play_test release-prefix "${GALIOUS_TEST_ROM}")
        add_test(NAME native_fc_stage_probes COMMAND galious_fc_play_test stage-probes "${GALIOUS_TEST_ROM}")
        add_test(NAME native_fc_two_worlds COMMAND galious_fc_play_test two-worlds "${GALIOUS_TEST_ROM}"
            "${PROJECT_SOURCE_DIR}/tests/fc_w2_return.inputs")
        add_test(NAME native_fc_w3_mine_route COMMAND galious_fc_play_test w3-mine "${GALIOUS_TEST_ROM}"
            "${PROJECT_SOURCE_DIR}/tests/fc_w3_mine.inputs")
        add_test(NAME native_fc_lift COMMAND galious_fc_play_test lift "${GALIOUS_TEST_ROM}")
        add_test(NAME native_fc_special_gate COMMAND galious_fc_play_test special-gate "${GALIOUS_TEST_ROM}")
        add_test(NAME native_fc_rescue_path COMMAND galious_fc_play_test rescue-path "${GALIOUS_TEST_ROM}"
            "${PROJECT_SOURCE_DIR}/tests/fc_rescue_staged.inputs")
        add_test(NAME native_fc_mine COMMAND galious_fc_play_test mine "${GALIOUS_TEST_ROM}")
        add_test(NAME native_fc_balloon COMMAND galious_fc_play_test balloon "${GALIOUS_TEST_ROM}")
        add_test(NAME native_fc_campaign COMMAND galious_fc_play_test native-campaign "${GALIOUS_TEST_ROM}"
            "${PROJECT_SOURCE_DIR}/tests/fc_native_campaign.inputs")
        add_test(NAME native_fc_boss_entries COMMAND galious_fc_play_test boss-entries "${GALIOUS_TEST_ROM}")
    endif()
    add_executable(galious_replay_test tests/replay.cpp src/art.cpp)
    target_link_libraries(galious_replay_test PRIVATE galious_core galious_rom)
    add_test(NAME deterministic_replay COMMAND galious_replay_test)
    add_executable(galious_campaign_test tests/campaign.cpp src/art.cpp)
    target_link_libraries(galious_campaign_test PRIVATE galious_core galious_rom)
    add_test(NAME complete_campaign_replay COMMAND galious_campaign_test)
    add_executable(galious_mobile_test tests/mobile_controls.cpp src/mobile_controls.cpp)
    target_link_libraries(galious_mobile_test PRIVATE galious_core)
    add_test(NAME mobile_controls COMMAND galious_mobile_test)
    add_test(NAME sdl_input COMMAND GaliousFC --verify-input)
    set_tests_properties(sdl_input PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=dummy")
    add_test(NAME sdl_audio COMMAND GaliousFC --verify-audio)
    set_tests_properties(sdl_audio PROPERTIES ENVIRONMENT "SDL_AUDIODRIVER=dummy")
    find_package(Python3 3.9 QUIET COMPONENTS Interpreter)
    if(Python3_Interpreter_FOUND)
        add_test(NAME inspect_rom_unit COMMAND "${Python3_EXECUTABLE}" "${PROJECT_SOURCE_DIR}/tests/test_inspect_rom.py")
        add_test(NAME probe_room_unit COMMAND "${Python3_EXECUTABLE}" "${PROJECT_SOURCE_DIR}/tests/test_probe_room.py")
        add_test(NAME fc_map_decoder_unit COMMAND "${Python3_EXECUTABLE}" "${PROJECT_SOURCE_DIR}/tests/test_fc_map_decoder.py")
    else()
        message(STATUS "Python 3.9+ not found; skipping offline ROM-tool tests")
    endif()
endif()
