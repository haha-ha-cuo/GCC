# GCC · C 语言子集编译器前端

编译原理课程设计，使用 Flex 识别词法单元（Token），用 GNU Bison 解析语法，并用 C++17 构建抽象语法树（AST）。输入一份 C 源文件，默认输出带源码行号的 AST。加上 `--lexer` 可以单独查看 Token 序列。

当前实现到语法分析阶段。程序不会执行输入代码，也暂未实现符号表、类型检查、中间代码生成、优化和汇编输出。

## 参考资料与实现说明

项目依据[课程设计要求](docs/编译原理2024大作业.docx)和两份实验指导书开发。下表列出指导书推荐的学习资料，以及项目在相应实验基础上增加的功能。

| 实验与参考资料 | 项目实现 |
| --- | --- |
| [LEX 实验](docs/2025编译原理实践课1-利用LEX实现词法分析.docx) · [词法规则示例](https://blog.csdn.net/wp1603710463/article/details/50365495) | 细分运算符和界符，区分字符串与注释，报告非法字符、未闭合注释和字符串所在行。 |
| [YACC 实验](docs/2025编译实践2-利用YACC实现语法分析-计科20级N%20.docx) · [语法规则示例](https://blog.csdn.net/wp1603710463/article/details/50365640) | 从声明和表达式扩展到函数、分支和循环，在 Bison 归约时构建 AST，保留每个节点的源码行号。 |

构建使用 CMake 的 [FindFLEX](https://cmake.org/cmake/help/latest/module/FindFLEX.html) 和 [FindBISON](https://cmake.org/cmake/help/latest/module/FindBISON.html)。修改 `.l` 或 `.y` 后重新构建即可，生成的源码和头文件都放在构建目录中。

## 在 CLion 中构建和运行

需要 CMake 3.16 或更高版本、C 编译器、支持 C++17 的 C++ 编译器、Flex 和 Bison。项目在 Windows 上使用 Ninja、Flex 2.5.4 和 Bison 2.4.1 验证过。使用 GnuWin32 压缩包时，还需安装 [Bison 配套依赖](https://gnuwin32.sourceforge.net/packages/bison.htm)，并确保 CLion 能找到 `flex`、`bison` 和 `m4`。

1. 在 CLion 中打开仓库根目录，等待 [CMakeLists.txt](CMakeLists.txt) 加载完成。
2. 在 **Settings → Build, Execution, Deployment → CMake** 中检查 [CMake 配置](https://www.jetbrains.com/help/clion/cmake-profile.html)。首次运行只需 Debug，发布时再添加 Release。
3. 在 **Run → Edit Configurations** 中选择 `GCC`，将 **Working directory** 设为项目根目录，**Program arguments** 填入 `--ast ctest/parser.c`。
4. 点击 **Run**。控制台应打印以 `Program` 开头的语法树。改用 `--lexer ctest/test.p` 可查看词法分析结果。

| 配置 | 构建目录 | 本项目验证过的工具链 |
| --- | --- | --- |
| Debug | `cmake-build-debug/` | CLion 自带 MinGW，运行时保留同目录的 `libwinpthread-1.dll` |
| Release | `cmake-build-release/` | LLVM-MinGW，使用 `clang` 和 `clang++`，生成的 EXE 可独立运行 |

CLion 的配置保存在本机。要复现上述 Release 构建，请先将 LLVM-MinGW 的 `bin` 目录加入 `PATH`，再在 Release 的 **CMake options** 中填写 `-DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++`。

## 命令行用法

以下 PowerShell 命令在项目根目录执行，使用已由 CLion 配置的 Debug 目录。重新构建后可以直接运行程序。

```powershell
cmake --build cmake-build-debug --target GCC
.\cmake-build-debug\GCC.exe --lexer .\ctest\test.p
.\cmake-build-debug\GCC.exe --ast .\ctest\parser.c
```

命令格式为 `GCC.exe [--lexer | --ast] [input.c]`。省略模式时默认使用 `--ast`，省略文件时从标准输入读取。直接运行后若控制台一直等待输入，请检查是否设置了文件参数。分析成功返回 `0`，文件打开失败、词法或语法错误返回 `1`。诊断信息写入标准错误流。

### 从 Token 到语法树

对同一行声明分别运行两种模式，就能看到表达式的优先级如何体现在树中。

```powershell
'int x = 2 + 3 * 4;' | .\cmake-build-debug\GCC.exe --lexer
```

```text
(INT, "int") (ID, "x") (ASSIGN, "=") (NUM, "2") (ADD, "+")
(NUM, "3") (MUL, "*") (NUM, "4") (SEMICOLON, ";")
```

```powershell
'int x = 2 + 3 * 4;' | .\cmake-build-debug\GCC.exe --ast
```

```text
Program  [line 1]
  Declaration  [line 1]
    Type int  [line 1]
    Declarators  [line 1]
      Variable  [line 1]
        Identifier x  [line 1]
        Binary +  [line 1]
          Number 2  [line 1]
          Binary *  [line 1]
            Number 3  [line 1]
            Number 4  [line 1]
```

`Binary *` 是 `Binary +` 的右子节点，因此解析结果对应 `2 + (3 * 4)`。每层缩进两个空格，方括号标注节点所在的源文件行号。

### 检查错误

[invalid.c](ctest/invalid.c) 第 3 行的 `a = a + ;` 缺少右操作数。执行下面的命令，程序会报告错误并返回 `1`。

```powershell
.\cmake-build-debug\GCC.exe .\ctest\invalid.c
```

```text
Line 3: syntax error, unexpected ;
```

## 支持的语法

| 类别 | 当前支持 |
| --- | --- |
| 声明和函数 | `int`、`void`、初始化、逗号分隔的变量声明、函数定义、形参和调用 |
| 控制流 | 语句块、空语句、`if / else`、`while`、`do / while`、`for`、`break`、`continue`、`return` |
| 表达式 | 赋值、算术、取余、关系比较、逻辑运算、按位与、按位异或 `^`、取地址、前后缀自增与自减 |
| 词法 | 标识符、十进制和十六进制数、小数、科学计数法、字符串、单行与多行注释 |

语法分析要求文件顶层是变量声明或函数定义。单独的赋值和循环请放进函数体。`printf` 和 `scanf` 按函数调用解析，无需向测试程序输入数据。暂不支持 `#include` 等预处理指令、数组、结构体和指针声明。语法通过也不会检查变量是否已经声明。

## 源码导航

| 文件 | 职责 |
| --- | --- |
| [main.cpp](main.cpp) | 选择运行模式、打开输入、调用解析器并打印 AST |
| [src/flex/lexer.l](src/flex/lexer.l) | 定义词法规则、处理注释、跟踪行号，提供独立的 Token 输出模式 |
| [include/lexer.h](include/lexer.h) | 声明 C 扫描器与 C++ 解析器共享的接口 |
| [src/bison/parser.y](src/bison/parser.y) | 定义文法和运算符优先级，在归约时创建 AST 节点 |
| [include/ast.hpp](include/ast.hpp) | 管理节点的生命周期，保存节点类型、值、行号和子节点 |

## 测试与格式化

```powershell
Push-Location .\cmake-build-debug
ctest --output-on-failure
Pop-Location
```

CTest 包含三个用例。[`test.p`](ctest/test.p) 是词法测试片段，只用于 `--lexer`。[`parser.c`](ctest/parser.c) 覆盖输入输出调用、循环和条件分支。[`invalid.c`](ctest/invalid.c) 验证解析器能拒绝错误输入，程序返回失败时该测试通过。

CMake 找到 `clang-format` 后会提供以下两个可选目标。它们使用 [.clang-format](.clang-format) 中的规则，只处理手写的 C/C++ 文件，跳过词法和文法规则、生成文件及测试输入。

```powershell
# 只检查，不写文件
cmake --build cmake-build-debug --target format-check

# 将格式化结果写回源码
cmake --build cmake-build-debug --target format
```
