cmake_minimum_required(VERSION 3.16)
project(GCC LANGUAGES C CXX)

find_package(FLEX REQUIRED)
find_package(BISON REQUIRED)

# 生成文件只放在构建目录，Flex 和 Bison 共用 parser.h 中的 Token。
bison_target(Parser src/bison/parser.y "${CMAKE_CURRENT_BINARY_DIR}/parser.cpp"
    DEFINES_FILE "${CMAKE_CURRENT_BINARY_DIR}/parser.h")
flex_target(Lexer src/flex/lexer.l "${CMAKE_CURRENT_BINARY_DIR}/lexer.c")
add_flex_bison_dependency(Lexer Parser)

add_executable(GCC main.cpp ${BISON_Parser_OUTPUTS} ${FLEX_Lexer_OUTPUTS}
    src/bison/AstPrinter.cpp
    src/SemanticAnalyzer/SemanticAnalyzer.cpp
    src/SemanticAnalyzer/TypeCheck.cpp
    src/SemanticAnalyzer/SymbolTable.cpp
    src/IRGenerator/IRGenerator.cpp
    src/IRGenerator/ControlFlow.cpp
    src/IRGenerator/FunctionCall.cpp
    src/IRGenerator/Quadruple.cpp
    src/Optimizer/Optimizer.cpp
    src/Optimizer/ConstantFolding.cpp
    src/AssemblyGenerator/AssemblyGenerator.cpp
    src/AssemblyGenerator/Instructions.cpp
    src/AssemblyGenerator/Output.cpp
    include/AssemblyGenerator/AssemblyGenerator.h
    include/AssemblyGenerator/Output.h
    include/Optimizer/Optimizer.h
    include/Optimizer/ConstantFolding.h
    include/flex/lexer.h
    include/bison/ast.hpp
    include/SemanticAnalyzer/DataType.h
    include/SemanticAnalyzer/SemanticAnalyzer.h
    include/SemanticAnalyzer/SymbolTable.h
    include/IRGenerator/IRGenerator.h
    include/IRGenerator/Quadruple.h)
target_include_directories(GCC PRIVATE include "${CMAKE_CURRENT_BINARY_DIR}")
target_compile_definitions(GCC PRIVATE WITH_PARSER ASSEMBLER_DRIVER="${CMAKE_C_COMPILER}")
target_compile_features(GCC PRIVATE cxx_std_17)

# 让生成的程序在未配置 CLion 工具链 PATH 的终端也能直接运行。
if(MINGW AND CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    target_link_options(GCC PRIVATE -static-libgcc -static-libstdc++)
    get_filename_component(mingw_bin "${CMAKE_CXX_COMPILER}" DIRECTORY)
    if(EXISTS "${mingw_bin}/libwinpthread-1.dll")
        add_custom_command(TARGET GCC POST_BUILD
            COMMAND "${CMAKE_COMMAND}" -E copy_if_different
                "${mingw_bin}/libwinpthread-1.dll" "$<TARGET_FILE_DIR:GCC>"
            VERBATIM)
    endif()
elseif(MINGW AND CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
    target_link_options(GCC PRIVATE -static)
endif()

# 手动格式化手写的 C/C++ 代码，跳过测试输入和 Flex/Bison 生成文件。
find_program(CLANG_FORMAT_EXECUTABLE NAMES clang-format)
if(CLANG_FORMAT_EXECUTABLE)
    file(GLOB_RECURSE format_files CONFIGURE_DEPENDS
        "include/*.h" "include/*.hpp"
        "src/*.h" "src/*.hpp" "src/*.c" "src/*.cc" "src/*.cpp")
    list(FILTER format_files EXCLUDE REGEX "/(lex[.]yy|[^/]+[.]tab)[.][^.]+$")
    list(APPEND format_files "${CMAKE_CURRENT_SOURCE_DIR}/main.cpp")

    add_custom_target(format
        COMMAND "${CLANG_FORMAT_EXECUTABLE}" --style=file -i ${format_files}
        COMMENT "Formatting C/C++ sources"
        VERBATIM)

    add_custom_target(format-check
        COMMAND "${CLANG_FORMAT_EXECUTABLE}" --style=file --dry-run --Werror ${format_files}
        COMMENT "Checking C/C++ formatting"
        VERBATIM)
else()
    message(STATUS "clang-format not found. Skipping format and format-check targets.")
endif()

include(CTest)
if(BUILD_TESTING)
    add_test(NAME lexer_only COMMAND GCC --lexer "${CMAKE_CURRENT_SOURCE_DIR}/ctest/test.p")
    set_tests_properties(lexer_only PROPERTIES PASS_REGULAR_EXPRESSION "WHILE +while")

    add_test(NAME parser_valid COMMAND GCC "${CMAKE_CURRENT_SOURCE_DIR}/ctest/parser.c")
    set_tests_properties(parser_valid PROPERTIES PASS_REGULAR_EXPRESSION "Expr:[0-9]+ +op:&&")

    add_test(NAME parser_invalid COMMAND GCC "${CMAKE_CURRENT_SOURCE_DIR}/ctest/invalid.c")
    set_tests_properties(parser_invalid PROPERTIES WILL_FAIL TRUE)

    add_test(NAME symbols_scopes COMMAND GCC --symbols "${CMAKE_CURRENT_SOURCE_DIR}/ctest/symbols.c")
    string(CONCAT expected_scopes
        "total +int +variable +1 +0:global.*"
        "limit +int +parameter +3 +1:accumulate.*"
        "limit +int +variable +6 +2:block.*"
        "i +int +variable +9 +3:for.*"
        "value +int +variable +10 +4:block.*"
        "i +int +variable +13 +1:accumulate")
    set_tests_properties(symbols_scopes PROPERTIES PASS_REGULAR_EXPRESSION "${expected_scopes}")

    add_test(NAME symbols_duplicate COMMAND GCC --symbols "${CMAKE_CURRENT_SOURCE_DIR}/ctest/duplicate.c")
    set_tests_properties(symbols_duplicate PROPERTIES WILL_FAIL TRUE)

    add_test(NAME semantic_valid COMMAND GCC --semantic "${CMAKE_CURRENT_SOURCE_DIR}/ctest/semantic.c")
    add_test(NAME semantic_io COMMAND GCC --semantic "${CMAKE_CURRENT_SOURCE_DIR}/ctest/parser.c")
    foreach(sample IN ITEMS undeclared type_errors loop_errors)
        add_test(NAME semantic_${sample} COMMAND "${CMAKE_COMMAND}"
            "-DAPP=$<TARGET_FILE:GCC>" "-DINPUT=${CMAKE_CURRENT_SOURCE_DIR}/ctest/${sample}.c"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/ctest/check_semantic.cmake")
    endforeach()

    function(add_output_test name sample)
        add_test(NAME ${name} COMMAND "${CMAKE_COMMAND}"
            "-DAPP=$<TARGET_FILE:GCC>" "-DSAMPLE=${sample}" ${ARGN}
            -P "${CMAKE_CURRENT_SOURCE_DIR}/ctest/check_output.cmake")
    endfunction()
    add_output_test(lexer_format lexer_format "-DMODE=--lexer")
    add_output_test(ast_format ast_format "-DMODE=--ast")
    add_output_test(ir_scopes ir)
    add_output_test(ir_arithmetic ir_arithmetic)
    add_output_test(ir_relations ir_relations)
    add_output_test(ir_logic ir_logic)
    add_output_test(ir_control ir_control)
    add_output_test(ir_nested ir_nested)
    add_output_test(ir_semantic_error undeclared "-DEXPECT_ERROR=Semantic error at line 2: undeclared variable")
    add_output_test(ir_calls ir_calls)
    add_output_test(ir_io ir_io)
    add_output_test(ir_program parser)
    add_output_test(ir_invalid_args type_errors "-DEXPECT_ERROR=scanf '%d' expects int[*], got int")
    foreach(sample IN ITEMS optimize opt_flow opt_effects opt_numbers)
        add_output_test(${sample} ${sample} "-DMODE=--opt")
    endforeach()
    add_output_test(opt_error undeclared "-DMODE=--opt" "-DEXPECT_ERROR=undeclared variable")

    if(MINGW AND CMAKE_SIZEOF_VOID_P EQUAL 8 AND NOT CMAKE_CROSSCOMPILING)
        set(native_dir "${CMAKE_CURRENT_SOURCE_DIR}/build/ctest/$<CONFIG>")
        function(add_native_test name sample exit_code)
            add_test(NAME ${name} COMMAND "${CMAKE_COMMAND}"
                "-DAPP=$<TARGET_FILE:GCC>" "-DCC=${CMAKE_C_COMPILER}"
                "-DOUTPUT_DIR=${native_dir}"
                "-DTEST_NAME=${name}" "-DSAMPLE=${sample}" "-DEXIT_CODE=${exit_code}" ${ARGN}
                -P "${CMAKE_CURRENT_SOURCE_DIR}/ctest/check_assembly.cmake")
        endfunction()
        add_native_test(asm_standalone assembly 0 "-DEMIT_FILE=ON")
        add_native_test(exe_calls assembly 0)
        add_native_test(exe_nested ir_nested 4)
        add_native_test(exe_expressions ir_calls 97 "-DEXPECTED=97")
        add_native_test(exe_io parser 0 "-DEXPECTED=15")
        add_native_test(exe_optimized optimize 15)
        add_test(NAME exe_no_main COMMAND GCC --exe "${CMAKE_CURRENT_SOURCE_DIR}/ctest/symbols.c"
            -o "${native_dir}/no_main.exe")
        set_tests_properties(exe_no_main PROPERTIES WILL_FAIL TRUE)
    endif()
endif()
