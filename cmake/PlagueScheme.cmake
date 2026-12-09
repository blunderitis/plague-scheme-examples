set(PLAGUE_SCHEME_SOURCE_DIR "${CMAKE_CURRENT_LIST_DIR}/../../plague-scheme"
    CACHE PATH "Path to the Plague Scheme source checkout")
if(NOT EXISTS "${PLAGUE_SCHEME_SOURCE_DIR}/src/embed/eval.h")
    message(FATAL_ERROR
        "Clone plague-scheme beside plague-scheme-examples or set PLAGUE_SCHEME_SOURCE_DIR to its source directory.")
endif()
add_subdirectory("${PLAGUE_SCHEME_SOURCE_DIR}" plague-scheme EXCLUDE_FROM_ALL)
