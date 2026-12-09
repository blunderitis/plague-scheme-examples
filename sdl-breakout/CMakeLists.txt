cmake_minimum_required(VERSION 3.20)
project(sdl_breakout LANGUAGES C)
find_package(SDL3 3.4 CONFIG REQUIRED)
include("${CMAKE_CURRENT_LIST_DIR}/../cmake/PlagueScheme.cmake")
add_executable(sdl-breakout main.c)
target_link_libraries(sdl-breakout PRIVATE plague_scheme_embed SDL3::SDL3)
set_target_properties(sdl-breakout PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<CONFIG>")
# Keep resources current when only a Scheme script or sprite changes.
add_custom_target(breakout_resources ALL
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/assets" "$<TARGET_FILE_DIR:sdl-breakout>/assets"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/game.scm" "${CMAKE_CURRENT_SOURCE_DIR}/smoke.scm" "$<TARGET_FILE_DIR:sdl-breakout>"
    VERBATIM)
add_dependencies(sdl-breakout breakout_resources)
if(WIN32 AND TARGET SDL3::SDL3-shared)
    add_custom_command(TARGET sdl-breakout POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "$<TARGET_FILE:SDL3::SDL3-shared>" "$<TARGET_FILE_DIR:sdl-breakout>" VERBATIM)
endif()
include(CTest)
if(BUILD_TESTING)
    add_test(NAME breakout_game COMMAND sdl-breakout --smoke-test)
    set_tests_properties(breakout_game PROPERTIES ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy" TIMEOUT 30)
endif()
