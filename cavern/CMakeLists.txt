cmake_minimum_required(VERSION 3.20)
project(cavern LANGUAGES C CXX)
if(POLICY CMP0135)
    cmake_policy(SET CMP0135 NEW)
endif()
find_package(SDL3 3.4 CONFIG REQUIRED)
find_package(Python3 REQUIRED COMPONENTS Interpreter)
find_program(FFMPEG ffmpeg REQUIRED)
set(CAVERN_UPSTREAM "" CACHE PATH "Existing Challacade Cavern source checkout")
if(NOT CAVERN_UPSTREAM)
    include(FetchContent)
    FetchContent_Declare(cavern_media GIT_REPOSITORY https://github.com/challacade/cavern.git
        GIT_TAG e2465a2e31753612579d39a778e8548e7d7af7dd)
    FetchContent_MakeAvailable(cavern_media)
    set(CAVERN_UPSTREAM "${cavern_media_SOURCE_DIR}")
endif()
include("${CMAKE_CURRENT_LIST_DIR}/../cmake/PlagueScheme.cmake")
include(FetchContent)
FetchContent_Declare(stb_font
    URL https://raw.githubusercontent.com/nothings/stb/6b5799bae8a1fe3792691ef4b72ae26434c3e799/stb_truetype.h
    URL_HASH SHA256=428cfe93520f2aed5e413a220b0db5bba5b17e2ebe5a64e4a8efa9eeeb67ec5f
    DOWNLOAD_NO_EXTRACT TRUE)
FetchContent_MakeAvailable(stb_font)
# Use the solver shipped with LÖVE 11.5. Only the standalone physics sources are built.
FetchContent_Declare(love_physics URL https://codeload.github.com/love2d/love/tar.gz/6eb8d546736d5915a8b5af30b2cf33456dfdcb1a
    URL_HASH SHA256=508334a4b118199415bd34f64709d04797e1a4f86caa9be5dba07f90cfa37abb SOURCE_SUBDIR src/libraries/Box2D)
FetchContent_MakeAvailable(love_physics)
set(love_src "${love_physics_SOURCE_DIR}/src")
file(GLOB_RECURSE box_sources CONFIGURE_DEPENDS "${love_src}/libraries/Box2D/*.cpp")
add_library(cavern_physics STATIC physics.cpp ${box_sources} "${love_src}/common/Exception.cpp")
target_compile_features(cavern_physics PRIVATE cxx_std_11)
target_include_directories(cavern_physics PRIVATE "${love_src}" "${love_src}/libraries")
add_executable(cavern main.c font.c)
target_include_directories(cavern PRIVATE "${stb_font_SOURCE_DIR}")
target_link_libraries(cavern PRIVATE cavern_physics plague_scheme_embed SDL3::SDL3)
set_target_properties(cavern PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<CONFIG>")
set(data "${CMAKE_BINARY_DIR}/bin/$<CONFIG>/data")
add_custom_command(OUTPUT "${data}/ready"
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/prepare.py" "${CAVERN_UPSTREAM}" "${data}" "${FFMPEG}"
    COMMAND ${CMAKE_COMMAND} -E touch "${data}/ready" DEPENDS prepare.py tiled.py VERBATIM)
add_custom_target(cavern_data DEPENDS "${data}/ready"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/game.scm" "${CMAKE_CURRENT_SOURCE_DIR}/smoke.scm" "${CMAKE_CURRENT_SOURCE_DIR}/web-replay.scm" "${CMAKE_CURRENT_SOURCE_DIR}/boss-fight.scm" "${CMAKE_CURRENT_SOURCE_DIR}/sequence.scm" "${CMAKE_CURRENT_SOURCE_DIR}/encounters.scm" "${CMAKE_CURRENT_SOURCE_DIR}/effects.scm" "${data}" VERBATIM)
add_dependencies(cavern cavern_data)
if(WIN32 AND TARGET SDL3::SDL3-shared)
    add_custom_command(TARGET cavern POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "$<TARGET_FILE:SDL3::SDL3-shared>" "$<TARGET_FILE_DIR:cavern>" VERBATIM)
endif()
include(CTest)
if(BUILD_TESTING)
    add_test(NAME cavern_game COMMAND cavern --smoke-test)
    add_test(NAME cavern_web_replay COMMAND cavern --web-replay)
    add_test(NAME cavern_boss_fight COMMAND cavern --boss-fight)
    set_tests_properties(cavern_game cavern_web_replay cavern_boss_fight PROPERTIES ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy" TIMEOUT 300)
endif()
