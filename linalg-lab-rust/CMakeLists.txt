cmake_minimum_required(VERSION 3.20)
project(RustLinalgLab LANGUAGES C CXX)
find_program(RUSTC rustc HINTS "$ENV{HOME}/.cargo/bin" REQUIRED)
find_package(SDL3 CONFIG REQUIRED)
find_package(OpenGL REQUIRED)
find_package(Threads REQUIRED)
add_subdirectory(../bitgui bitgui)
find_path(CBLAS_INCLUDE_DIR cblas.h PATH_SUFFIXES openblas REQUIRED)
find_path(LAPACKE_INCLUDE_DIR lapacke.h PATH_SUFFIXES openblas REQUIRED)
find_library(CBLAS_LIBRARY NAMES cblas openblas blas REQUIRED)
find_library(LAPACKE_LIBRARY NAMES lapacke openblas REQUIRED)
set(archive "${CMAKE_CURRENT_BINARY_DIR}/$<CONFIG>/${CMAKE_STATIC_LIBRARY_PREFIX}lab_rust${CMAKE_STATIC_LIBRARY_SUFFIX}")
add_custom_command(OUTPUT "${archive}"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/$<CONFIG>"
    COMMAND "${RUSTC}" --edition=2021 --crate-name lab_rust --crate-type staticlib
        -C opt-level=$<IF:$<CONFIG:Debug>,0,3> -C panic=abort
        "${CMAKE_CURRENT_SOURCE_DIR}/src/lib.rs" -o "${archive}"
    DEPENDS src/lib.rs src/models.rs src/art.rs src/draw.rs VERBATIM)
add_custom_target(rust_archive DEPENDS "${archive}")
add_executable(linalg_lab_rust host.cpp)
add_dependencies(linalg_lab_rust rust_archive)
target_include_directories(linalg_lab_rust PRIVATE ../bindings/bitgui "${CBLAS_INCLUDE_DIR}" "${LAPACKE_INCLUDE_DIR}")
target_link_libraries(linalg_lab_rust PRIVATE "${archive}" bitgui::bitgui SDL3::SDL3 OpenGL::GL
    "${LAPACKE_LIBRARY}" "${CBLAS_LIBRARY}" Threads::Threads ${CMAKE_DL_LIBS})
if(WIN32)
    target_link_libraries(linalg_lab_rust PRIVATE ws2_32 userenv bcrypt ntdll)
endif()
add_custom_command(TARGET linalg_lab_rust POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_if_different
    "${CMAKE_CURRENT_SOURCE_DIR}/../bitgui/demo/7x13B.bdf" "$<TARGET_FILE_DIR:linalg_lab_rust>/7x13B.bdf")
include(CTest)
if(BUILD_TESTING)
    add_test(NAME rust_models COMMAND linalg_lab_rust --check)
endif()
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    add_library(lab_replay MODULE EXCLUDE_FROM_ALL bench/replay.c)
    target_link_libraries(lab_replay PRIVATE SDL3::SDL3 OpenGL::GL ${CMAKE_DL_LIBS})
endif()
