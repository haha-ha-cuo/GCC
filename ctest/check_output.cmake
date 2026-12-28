set(base "${CMAKE_CURRENT_LIST_DIR}/${SAMPLE}")
if(NOT DEFINED MODE)
    set(MODE --ir)
endif()
execute_process(COMMAND "${APP}" "${MODE}" "${base}.c"
    RESULT_VARIABLE status OUTPUT_VARIABLE output ERROR_VARIABLE diagnostics ENCODING UTF-8)

if(DEFINED EXPECT_ERROR)
    if(NOT "${status}" STREQUAL "1" OR NOT output STREQUAL "" OR
       NOT diagnostics MATCHES "${EXPECT_ERROR}")
        message(FATAL_ERROR "Expected ${EXPECT_ERROR} and no output, got:\n${diagnostics}${output}")
    endif()
else()
    file(READ "${base}.expected" expected)
    if(NOT "${status}" STREQUAL "0" OR NOT diagnostics STREQUAL "" OR NOT output STREQUAL expected)
        message(FATAL_ERROR "Expected:\n${expected}Actual:\n${diagnostics}${output}")
    endif()
endif()
