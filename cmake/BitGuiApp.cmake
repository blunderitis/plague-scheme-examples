find_package(SDL3 CONFIG REQUIRED)
find_package(OpenGL REQUIRED)
set(PSCM_BUILD_COMPILER ON)
include("${CMAKE_CURRENT_LIST_DIR}/PlagueScheme.cmake")
get_filename_component(examples "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
add_subdirectory("${examples}/bindings/sdl3" sdl3)
if(DEFINED BITGUI_GL_TARGET AND NOT BITGUI_GL_TARGET STREQUAL "33")
    message(FATAL_ERROR "These BitGUI examples require BITGUI_GL_TARGET=33.")
endif()
add_subdirectory("${examples}/bitgui" bitgui)
function(add_bitgui_app target program)
    set(sdl_lib "${examples}/bindings/sdl3/lib")
    set(ui "${examples}/bindings/bitgui")
    set(output "${CMAKE_CURRENT_BINARY_DIR}/${target}.c")
    if(PSCM_ENABLE_LINALG)
        set(linalg_lib "${PLAGUE_SCHEME_SOURCE_DIR}/lib")
        set(linalg_flags -L "${linalg_lib}")
        set(linalg_dependency "${linalg_lib}/plague/linalg.sld")
    endif()
    add_custom_command(OUTPUT "${output}"
        COMMAND pscm --host ${linalg_flags} -L "${sdl_lib}" -L "${ui}/lib" -L "${CMAKE_CURRENT_SOURCE_DIR}/lib"
                -o "${output}" "${CMAKE_CURRENT_SOURCE_DIR}/${program}"
        DEPENDS pscm "${program}" ${linalg_dependency} "${sdl_lib}/plague/sdl3.sld" "${ui}/lib/plague/bitgui.sld" ${ARGN}
        VERBATIM)
    add_executable(${target} "${output}" "${ui}/host.cpp")
    target_link_libraries(${target} PRIVATE plague_sdl3 bitgui::bitgui OpenGL::GL)
    if(PSCM_ENABLE_LINALG)
        target_compile_definitions(${target} PRIVATE PSCM_ENABLE_LINALG)
        target_link_libraries(${target} PRIVATE plague_scheme_linalg)
    endif()
    add_custom_target(${target}_font
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:${target}>"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${examples}/bitgui/demo/7x13B.bdf"
                "$<TARGET_FILE_DIR:${target}>/7x13B.bdf" VERBATIM)
    add_dependencies(${target} ${target}_font)
endfunction()
