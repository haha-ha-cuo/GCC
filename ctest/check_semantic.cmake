execute_process(COMMAND "${APP}" --semantic "${INPUT}"
    RESULT_VARIABLE status ERROR_VARIABLE diagnostics)
if(NOT "${status}" STREQUAL "1")
    message(FATAL_ERROR "Expected exit code 1, got ${status}")
endif()

# 根据测试源码中的行尾注释核对错误位置和内容，也能发现重复报错。
file(STRINGS "${INPUT}" lines)
set(line_number 0)
set(expected "")
foreach(line IN LISTS lines)
    math(EXPR line_number "${line_number} + 1")
    if(line MATCHES "// error: (.*)$")
        string(APPEND expected "Semantic error at line ${line_number}: ${CMAKE_MATCH_1}\n")
    endif()
endforeach()
if(NOT diagnostics STREQUAL expected OR expected STREQUAL "")
    message(FATAL_ERROR "Expected:\n${expected}Actual:\n${diagnostics}")
endif()
