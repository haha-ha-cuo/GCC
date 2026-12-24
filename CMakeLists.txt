cmake_minimum_required(VERSION 3.16)
project(GCC LANGUAGES C CXX)

find_package(FLEX REQUIRED)
find_package(BISON REQUIRED)

# 生成文件只放在构建目录，Flex 和 Bison 共用 parser.h 中的 Token。
bison_target(Parser src/bison/parser.y "${CMAKE_CURRENT_BINARY_DIR}/parser.cpp"
    DEFINES_FILE "${CMAKE_CURRENT_BINARY_DIR}/parser.h")
flex_target(Lexer src/flex/lexer.l "${CMAKE_CURRENT_BINARY_DIR}/lexer.c")
add_flex_bison_dependency(Lexer Parser)

add_executable(GCC main.cpp ${BISON_Parser_OUTPUTS} ${FLEX_Lexer_OUTPUTS})
target_include_directories(GCC PRIVATE include "${CMAKE_CURRENT_BINARY_DIR}")
target_compile_definitions(GCC PRIVATE WITH_PARSER)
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
    set_tests_properties(lexer_only PROPERTIES PASS_REGULAR_EXPRESSION "WHILE, \"while\"")

    add_test(NAME parser_valid COMMAND GCC "${CMAKE_CURRENT_SOURCE_DIR}/ctest/parser.c")
    set_tests_properties(parser_valid PROPERTIES PASS_REGULAR_EXPRESSION "Binary &&")

    add_test(NAME parser_invalid COMMAND GCC "${CMAKE_CURRENT_SOURCE_DIR}/ctest/invalid.c")
    set_tests_properties(parser_invalid PROPERTIES WILL_FAIL TRUE)
endif()
