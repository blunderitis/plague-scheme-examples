cmake_minimum_required(VERSION 3.20)
project(BrackenRelay LANGUAGES C CXX)
find_package(SDL3 CONFIG REQUIRED)
find_package(OpenGL REQUIRED)
set(PSCM_BUILD_COMPILER ON)
include(../cmake/PlagueScheme.cmake)
add_subdirectory(../bindings/sdl3 sdl3)
add_subdirectory(../bitgui bitgui)

function(compile_field source output)
    add_custom_command(OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/${output}"
        COMMAND pscm ${ARGN} -L "${CMAKE_CURRENT_SOURCE_DIR}/lib"
                -L "${CMAKE_CURRENT_SOURCE_DIR}/../bindings/sdl3/lib"
                "${CMAKE_CURRENT_SOURCE_DIR}/${source}" -o "${CMAKE_CURRENT_BINARY_DIR}/${output}"
        DEPENDS pscm "${source}" lib/bracken/mission.sld lib/bracken/combat.sld ../bindings/sdl3/lib/plague/sdl3.sld VERBATIM)
endfunction()

compile_field(game.scm game.c --host)
add_executable(bracken_relay game.c host.cpp scene.cpp)
target_link_libraries(bracken_relay PRIVATE plague_sdl3 bitgui::bitgui OpenGL::GL)
add_custom_command(TARGET bracken_relay POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_if_different
    "${CMAKE_CURRENT_SOURCE_DIR}/../bitgui/demo/7x13B.bdf" "$<TARGET_FILE_DIR:bracken_relay>/7x13B.bdf")

include(CTest)
if(BUILD_TESTING)
    compile_field(check-combat.scm combat-check.c)
    add_executable(check_combat combat-check.c)
    target_link_libraries(check_combat PRIVATE plague_scheme_embed)
    add_test(NAME bracken_combat COMMAND check_combat)
    add_executable(check_camera check-camera.cpp)
    target_compile_features(check_camera PRIVATE cxx_std_17)
    add_test(NAME bracken_camera COMMAND check_camera)
    compile_field(check.scm check.c)
    add_executable(check_mission check.c)
    target_link_libraries(check_mission PRIVATE plague_scheme_embed)
    add_test(NAME bracken_mission COMMAND check_mission)
endif()
