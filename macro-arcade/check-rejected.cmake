execute_process(COMMAND "${driver}" "${source}" RESULT_VARIABLE status ERROR_VARIABLE message OUTPUT_QUIET)
if(NOT "${status}" STREQUAL "1" OR NOT message MATCHES "${diagnostic}")
    message(FATAL_ERROR "Expected a rejected rule in ${source}, got ${status}: ${message}")
endif()
