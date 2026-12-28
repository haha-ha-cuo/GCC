# GCC · C 语言子集编译器

编译原理课程设计，使用 Flex 识别词法单元（Token），用 GNU Bison 解析语法，并用 C++17 构建抽象语法树（AST）。输入一份 C 源文件，默认输出带节点编号的树形图。加上 `--lexer` 可以单独查看单词、词素和属性。

使用 `--semantic` 检查重复声明、未声明引用、类型错误和循环外的跳转。通过语义检查后，`--symbols` 打印符号表，`--ir` 输出原始四元式，`--opt` 输出优化后的四元式。使用 `--asm` 将优化结果转换为 Windows x64 汇编，或使用 `--exe` 直接生成可执行文件。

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
4. 点击 **Run**。控制台应打印以 `└─Program` 开头的语法树。改用 `--lexer ctest/lexer_format.c` 可查看上机示例的词法分析结果。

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
.\cmake-build-debug\GCC.exe --symbols .\ctest\symbols.c
.\cmake-build-debug\GCC.exe --semantic .\ctest\semantic.c
.\cmake-build-debug\GCC.exe --ir .\ctest\ir.c
.\cmake-build-debug\GCC.exe --ir .\ctest\ir_control.c
.\cmake-build-debug\GCC.exe --ir .\ctest\ir_calls.c
.\cmake-build-debug\GCC.exe --ir .\ctest\ir_io.c
.\cmake-build-debug\GCC.exe --opt .\ctest\optimize.c
```

命令格式为 `GCC.exe [模式] [input.c] [-o 输出文件]`，使用 `--help` 查看模式。`-o` 用于 `--asm` 和 `--exe`。省略模式时默认使用 `--ast`，省略文件时从标准输入读取。编译成功返回 `0`，打开文件失败或当前模式检测到错误时返回 `1`。诊断信息写入标准错误流。

### 输出目录

CLion 使用 `cmake-build-debug/` 和 `cmake-build-release/` 构建编译器本身。编译器生成的文件默认放在工作目录的 `build/` 下，该目录会自动创建，已加入 Git 忽略规则。建议将工作目录设为项目根目录。从 CLion 的 `cmake-build-*` 目录启动时，默认输出也会放到上一级的 `build/`。

| 命令参数 | 产物 |
| --- | --- |
| `--asm ctest/assembly.c` | 保存 `build/assembly.s`，同时在控制台显示汇编 |
| `--exe ctest/assembly.c` | 生成 `build/assembly.exe` |
| `--exe ctest/assembly.c -o demo.exe` | 生成 `build/demo.exe` |
| `--asm ctest/assembly.c -o build/examples/demo.s` | 按指定路径保存，仅写文件 |

省略 `-o` 时使用源文件名，标准输入对应 `a.s` 或 `a.exe`。同名源文件会使用同一输出路径，可用 `-o` 区分。只给文件名时仍放入 `build/`，显式给出目录时按指定路径写入。词法、语法、语义和四元式模式仍输出到控制台。

### 快速生成并运行 EXE

在 CLion 中将工作目录设为项目根目录，**Program arguments** 填入 `--exe ctest/assembly.c`，点击 **Run** 即可生成程序。也可以在项目根目录用 PowerShell 完成编译和运行。

```powershell
.\cmake-build-debug\GCC.exe --exe .\ctest\assembly.c
5 | .\build\assembly.exe
```

[示例程序](ctest/assembly.c) 读入一个 0 到 12 之间的整数。输入 `5` 时，输出如下。

```text
n=5 factorial=120 calls=5 sum=25 half=2.500000
```

编译器只生成文件。上面的第二条命令运行生成的程序，程序中的 `scanf` 和 `printf` 在这时执行。

### 从 Token 到语法树

`--lexer` 按[词法分析器上机要求](docs/词法分析器上机要求.pdf)每行输出一个词。标识符按首次出现顺序从 1 编号，重复出现时沿用原编号。数字的词素保留原写法，属性显示数值，例如 `0x10` 的属性为 `16`。其他单词的属性留空。

```powershell
'int x = 2 + 3 * 4;' | .\cmake-build-debug\GCC.exe --lexer
```

```text
单词            词素            属性
TYPE            int
ID              x               1
ASSIGN          =
NUMBER          2               2
ADD             +
NUMBER          3               3
MUL             *
NUMBER          4               4
SEMICOLON       ;
```

`--ast` 使用[语法分析器要求](docs/语法分析器要求.pdf)第二页的树形图。对同一行声明运行语法分析，可以看到运算符优先级。

```powershell
'int x = 2 + 3 * 4;' | .\cmake-build-debug\GCC.exe --ast
```

```text
└─Program:9
   └─Var Declaration:8
      ├─Type Specifier:0  int
      └─Expr:7  op:=
         ├─ID Declaration:1  x
         └─Expr:6  op:+
            ├─Const Declaration:2  2
            └─Expr:5  op:*
               ├─Const Declaration:3  3
               └─Const Declaration:4  4
```

`Expr:5  op:*` 是加法的右子节点，因此解析结果对应 `2 + (3 * 4)`。节点按后序从 0 编号，同名标识符共用一个展示编号。要区分不同作用域的同名变量，请查看 `--symbols`。若中文或树形分支显示异常，请将控制台编码设为 UTF-8。

### 查看符号表

对 [symbols.c](ctest/symbols.c) 使用 `--symbols`，可以看到按声明顺序编号的函数、形参和变量。函数的 Type 列表示返回类型，Line 对应名称出现的行号，Scope 由作用域编号和名称组成。

```text
ID    Name        Type    Kind        Line    Scope
0     total       int     variable    1       0:global
1     accumulate  int     function    3       0:global
2     limit       int     parameter   3       1:accumulate
3     sum         int     variable    4       1:accumulate
4     step        int     variable    4       1:accumulate
5     limit       int     variable    6       2:block
6     i           int     variable    9       3:for
7     value       int     variable    10      4:block
8     i           int     variable    13      1:accumulate
```

第 6 行的 `limit` 只在内层块中遮蔽同名形参。第 9 行的 `i` 在退出 `for` 时离开作用域，因此第 13 行可以再次声明 `i`。退出作用域后，符号仍保留在表中供查看。

当前子集要求同一作用域中的名字只能声明一次。形参与函数体最外层共享作用域，因此对 [duplicate.c](ctest/duplicate.c) 运行 `--symbols` 会报告重复声明，并指出两次声明的行号。默认的 `--ast` 只检查词法和语法。

### 语义检查

在 CLion 的 **Program arguments** 中填入 `--semantic ctest/semantic.c`，通过时会看到 `Semantic analysis passed.`。也可以在 PowerShell 中试一行错误代码。

```powershell
'int main() { int a = "abc"; b = a + 1; return 0; }' | .\cmake-build-debug\GCC.exe --semantic
```

```text
Semantic error at line 1: initialization of 'a': expected int, got string
Semantic error at line 1: undeclared variable 'b'
```

`SemanticAnalyzer::visit` 进入节点时登记声明，离开节点时根据子表达式推导类型。分析后可以在调试器中查看表达式节点的 `inferredType`。子表达式出错时标为 `Error`，父表达式跳过依赖该类型的检查，其他语句继续分析。

- **名字和作用域**。按源码顺序从内向外查找变量和函数。支持递归调用，其他自定义函数须先定义再调用。离开代码块或 `for` 循环后，内部声明的名字不再可见。
- **表达式**。变量和具名形参只能声明为 `int`。小数和科学计数法常量按 `double` 推导，初始化、赋值、普通传参和返回允许数值隐式转换。条件和一般运算要求数值，`%`、按位与和异或要求整数。自增、自减、取地址要求操作数是整数变量。
- **函数**。检查实参数量、类型及每条 `return` 的返回值。`void` 函数可以单独调用，不能把结果赋给变量。暂不分析变量是否已初始化或所有执行路径是否都返回。
- **内置输入输出**。`scanf` 支持 `%d`、`%i`，要求传入整数地址，如 `scanf("%d", &x)`。`printf` 支持 `%d`、`%i`、`%c`、`%f`、`%s`。两者都支持 `%%`，暂不支持宽度、精度等格式修饰。

### 生成四元式

在 CLion 的 **Program arguments** 中填入 `--ir ctest/ir.c`，可以查看[示例程序](ctest/ir.c)的[完整输出](ctest/ir.expected)。也可以在 PowerShell 中直接测试表达式。

```powershell
'int a = 2; int b = 3; int c = a + b * 4;' | .\cmake-build-debug\GCC.exe --ir
```

```text
(=, 2, _, a#0)
(=, 3, _, b#1)
(*, b#1, 4, t1)
(+, a#0, t1, t2)
(=, t2, _, c#2)
```

每行依次表示 `(操作符, 操作数1, 操作数2, 结果)`，`_` 表示空位。生成器先计算乘法，把结果放进临时变量 `t1`，再计算加法并把 `t2` 赋给 `c#2`。名字后的编号对应 `--symbols` 的 ID 列。语义分析把编号写入标识符节点的 `symbolId`，即使离开作用域，生成器也能区分同名变量。

- 有初值的声明直接生成赋值，无初值的声明生成 `decl`。支持连续赋值、算术运算、按位与和异或、一元正负号及前后缀自增自减。数值转换用 `cast` 表示。
- `func` 和 `end` 标记函数边界，`param` 标记形参，`return` 记录返回值。可以通过 `IRGenerator::quadruples()` 读取生成的四元式序列。
- 如果语义检查失败，`--ir` 会报告错误并返回 `1`，不会打印部分结果。

### 关系运算与短路求值

在 CLion 中用 `--ir ctest/ir_relations.c` 查看 `==`、`!=`、`<`、`<=`、`>`、`>=` 和 `!` 的四元式。比较和逻辑表达式的结果为整数 `0` 或 `1`。整数和浮点数比较时，先把整数提升为 `double`，再比较两个值。

用 `--ir ctest/ir_logic.c` 查看[短路示例](ctest/ir_logic.c)的[完整输出](ctest/ir_logic.expected)。其中 `int a = 0 && i++;` 的前几条指令为

```text
(jnz, 0, _, L4)
(jmp, _, _, L2)
(label, _, _, L4)
(=, i#1, _, t1)
(+, i#1, 1, i#1)
```

`label` 标记跳转位置，`jnz` 在操作数非零时跳转，`jmp` 无条件跳转。这里左侧是 `0`，第一条跳转不会发生，第二条会跳到假分支 `L2`，跳过 `L4` 处的自增。对于 `1 || i++`，左侧已为真，直接跳到真分支。两次短路后 `i` 仍为 `0`。

`generateCondition` 为每个条件接收真、假两个跳转目标，遇到 `!` 时交换目标。`generateLogicalValue` 把短路表达式的真假结果写入同一个临时变量，供赋值、算术运算或返回语句使用。

### 分支和循环

在 CLion 中将 **Program arguments** 设为 `--ir ctest/ir_control.c`。对照[源码](ctest/ir_control.c)和[四元式](ctest/ir_control.expected)，可以看到 `if/else`、`for`、`while` 和 `do/while` 如何共用条件跳转。按这些指令执行，`sum` 在三个循环结束后依次为 `9`、`4`、`5`。程序本身只打印四元式。

| 语句 | 执行顺序 | `continue` 的目标 |
| --- | --- | --- |
| `if/else` | 条件成立时执行真分支并跳过假分支。省略 `else` 时，条件为假直接跳到结束位置 | 使用所在循环的目标 |
| `while` | 先判断条件，成立时执行循环体 | 循环头的条件判断 |
| `do/while` | 先执行循环体，再判断条件 | 循环尾的条件判断 |
| `for` | 初始化一次，随后重复判断条件、执行循环体、执行步进表达式 | 步进表达式，省略步进时直接判断条件 |

用 `--ir ctest/ir_nested.c` 查看[嵌套循环](ctest/ir_nested.c)。内层 `for (;;)` 省略了条件，默认一直执行，直到 `break` 跳出内层循环。每一层循环都有自己的跳转目标，退出内层后，外层的 `break` 和 `continue` 仍指向外层目标。语义分析会拒绝[循环外的跳转](ctest/loop_errors.c)。

### 函数调用和输入输出

在 CLion 的 **Program arguments** 中填入 `--ir ctest/ir_calls.c`，对照[源码](ctest/ir_calls.c)和[四元式](ctest/ir_calls.expected)查看递归、嵌套调用和实参类型转换。形参按定义顺序登记，实参序号从 1 开始。

| 四元式 | 含义 |
| --- | --- |
| `(param, int, _, a#1)` | 函数定义中声明一个整数形参 |
| `(addr, x#4, _, t2)` | 取变量的地址，保存到临时变量 |
| `(arg, t2, 2, _)` | 将 `t2` 的值作为第 2 个实参 |
| `(call, add#0, 2, t6)` | 调用用户函数，接收 2 个实参，返回值写入 `t6` |
| `(call, printf, 3, _)` | 调用内置函数，实参数量包含格式串，丢弃返回值 |

本项目选择从左到右计算实参。以 `pair(x, change())` 为例，生成器先保存 `x` 的值，再调用可能修改 `x` 的 `change()`，最后连续生成属于 `pair` 的两条 `arg` 和一条 `call`。普通函数按形参类型生成必要的 `cast`。返回值参与计算时用临时变量接收，单独的调用语句和 `void` 调用用 `_` 表示无需接收返回值。

用 `--ir ctest/ir_io.c` 查看[输入输出示例](ctest/ir_io.c)。其中 `if (scanf("%d %i", &x, &y) != 2) return 1;` 会先传入格式串和两个变量的地址，再判断成功读入的项数。

```text
(addr, x#4, _, t2)
(addr, y#5, _, t3)
(arg, "%d %i", 1, _)
(arg, t2, 2, _)
(arg, t3, 3, _)
(call, scanf, 3, t4)
(!=, t4, 2, t5)
```

`printf` 和 `scanf` 使用与普通函数相同的调用形式。内置函数直接使用名字，用户定义的同名函数带符号 ID。字符串保留源码中的引号和转义字符。使用 `--ir ctest/parser.c` 可以查看包含输入、循环、分支和输出的[完整四元式](ctest/parser.expected)，生成时无需向 `scanf` 输入数据。

### 优化四元式

在 CLion 的 **Program arguments** 中分别填写 `--ir ctest/optimize.c` 和 `--opt ctest/optimize.c`，对比[同一份源码](ctest/optimize.c)的两次输出。也可以在项目根目录运行以下命令。

```powershell
.\cmake-build-debug\GCC.exe --ir  .\ctest\optimize.c
.\cmake-build-debug\GCC.exe --opt .\ctest\optimize.c
```

示例中 `simplify` 的函数体最后只需一次加法和一条返回指令。保留原来的临时变量编号，方便与优化前的输出对应。

```text
(func, int, _, simplify#0)
(param, int, _, x#1)
(+, x#1, 10, t7)
(return, t7, _, _)
(end, _, _, simplify#0)
```

| 优化 | 示例中的变化 |
| --- | --- |
| 常量折叠 | 先计算 `3 * 4`，再把 `2 + 12` 折叠为 `14` |
| 常量传播 | 将 `a` 的已知值传给 `b = a - 4`，再将 `b` 的值 `10` 传给返回表达式 |
| 代数化简 | 将 `(x + 0) * 1` 化简为 `x`，将整数运算 `x * 0` 化简为 `0` |
| 删除无用代码 | 删除没有被读取的局部赋值、计算它们的临时指令，以及 `if (0)` 中不可达的输出语句 |

优化器按标签和跳转划分基本块。在分支汇合处，只传播各条到达路径上一致的值。循环需要反复检查回边，直到基本块入口的已知值稳定。随后从后往前分析哪些值还会被读取，清理无用指令和多余跳转。重复上述步骤，直到四元式不再变化。

整数按 32 位有符号数处理。除零、整数溢出或不确定安全的除法保留原运算。优化器不会删除可达的函数调用和全局写入。调用后会清除全局变量以及取过地址的变量的已知值，以免沿用 `scanf` 等调用之前的旧值。当前按函数分别分析，不执行函数内联。

### 从优化后的四元式到汇编

用同一份源码分别查看优化结果、打印汇编和保存汇编。

```powershell
.\cmake-build-debug\GCC.exe --opt .\ctest\assembly.c
.\cmake-build-debug\GCC.exe --asm .\ctest\assembly.c
.\cmake-build-debug\GCC.exe --asm .\ctest\assembly.c -o demo.s
```

后端直接读取 `Optimizer::optimize()` 返回的四元式，生成 GNU 汇编器支持的 Intel 语法。每条四元式会作为 `#` 注释出现在对应指令之前。下表列出常用的翻译规则。

| 四元式或数据 | 汇编处理 |
| --- | --- |
| 全局变量、字符串 | 全局整数放在 `.data`，字符串按字节放在 `.rdata`，程序入口先执行全局初始化 |
| 局部变量、临时值 | 按符号 ID 区分变量，每次函数调用分配独立栈帧 |
| 整数运算 | 使用 32 位寄存器，`cdq` 和 `idiv` 计算有符号商与余数 |
| 比较、条件和循环 | 使用 `cmp`、`setcc`、条件跳转和标签，保留短路求值 |
| 浮点表达式、类型转换 | 用 SSE2 双精度指令完成运算和整数转换 |
| 传参和调用 | 遵循 Windows x64 调用约定，前四个整数或指针参数通过寄存器传递，后续参数放在栈上。调用者预留至少 32 字节并保持栈对齐 |
| 输入输出 | `addr` 用 `lea` 取得变量地址，调用 C 运行库的 `scanf` 和 `printf` |

`--exe` 使用临时汇编文件，并调用构建本项目时由 CMake 选定的 MinGW GCC 或 LLVM-MinGW Clang 完成汇编和链接。工具链接收的是生成的汇编文件。移动工具链后需重新配置并构建项目。生成 EXE 需要定义 `main`，支持无参数或一个整数参数 `argc`。没有 `main` 的源文件仍可用 `--asm` 查看汇编。

如果已将 LLVM-MinGW 加入 `PATH`，可以单独把保存的汇编文件链接成程序。

```powershell
clang -x assembler .\build\demo.s -o .\build\from-asm.exe
5 | .\build\from-asm.exe
```

当前汇编目标为 Windows x64。项目名 `GCC.exe` 与 Windows 下的 `gcc.exe` 同名，手动链接时请使用工具链的绝对路径或上面的 `clang` 命令。

### 语法错误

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

语法分析要求文件顶层是变量声明或函数定义。单独的赋值和循环请放进函数体。`printf` 和 `scanf` 按函数调用解析，无需向测试程序输入数据。暂不支持 `#include` 等预处理指令、数组、结构体和指针声明。

## 源码导航

`include/` 下的头文件和 `src/` 下的实现按模块对应。引用手写头文件时从模块目录写起，例如 `#include "IRGenerator/IRGenerator.h"`。Bison 生成的 `parser.h` 位于构建目录。

| 文件 | 职责 |
| --- | --- |
| [main.cpp](main.cpp) | 解析命令行参数，按所选模式依次调用分析、优化和代码生成阶段 |
| [src/flex/lexer.l](src/flex/lexer.l) | 定义词法规则、处理注释、跟踪行号，提供独立的 Token 输出模式 |
| [include/flex/lexer.h](include/flex/lexer.h) | 声明 C 扫描器与 C++ 解析器共享的接口 |
| [src/bison/parser.y](src/bison/parser.y) | 定义文法和运算符优先级，在归约时创建 AST 节点 |
| [src/bison/AstPrinter.cpp](src/bison/AstPrinter.cpp) | 合并展示时的辅助节点，分配编号并打印树形图 |
| [include/bison/ast.hpp](include/bison/ast.hpp) | 管理节点的生命周期，保存节点类型、值、行号、子节点和符号绑定 |
| [SemanticAnalyzer.h](include/SemanticAnalyzer/SemanticAnalyzer.h) 和 [SemanticAnalyzer.cpp](src/SemanticAnalyzer/SemanticAnalyzer.cpp) | 深度优先遍历 AST，登记声明、检查语句并维护作用域 |
| [DataType.h](include/SemanticAnalyzer/DataType.h) 和 [TypeCheck.cpp](src/SemanticAnalyzer/TypeCheck.cpp) | 定义类型，解析标识符，检查运算、类型转换和函数调用 |
| [SymbolTable.h](include/SemanticAnalyzer/SymbolTable.h) 和 [SymbolTable.cpp](src/SemanticAnalyzer/SymbolTable.cpp) | 用作用域栈管理当前可见的名称，按声明顺序保留所有符号 |
| [Quadruple.h](include/IRGenerator/Quadruple.h) 和 [Quadruple.cpp](src/IRGenerator/Quadruple.cpp) | 定义四元式及其打印格式 |
| [IRGenerator.h](include/IRGenerator/IRGenerator.h) 和 [IRGenerator.cpp](src/IRGenerator/IRGenerator.cpp) | 按源码顺序处理语句，生成表达式四元式和短路跳转 |
| [ControlFlow.cpp](src/IRGenerator/ControlFlow.cpp) | 为分支和循环生成标签与跳转，向循环体传递 `break` 和 `continue` 的目标 |
| [FunctionCall.cpp](src/IRGenerator/FunctionCall.cpp) | 计算实参，生成参数传递、普通函数调用及内置输入输出调用 |
| [Optimizer.h](include/Optimizer/Optimizer.h) 和 [Optimizer.cpp](src/Optimizer/Optimizer.cpp) | 构建基本块，传播已知值，分析变量活跃性，删除不可达代码和无用赋值 |
| [ConstantFolding.cpp](src/Optimizer/ConstantFolding.cpp) | 折叠常量运算、类型转换和条件跳转，化简整数表达式 |
| [AssemblyGenerator.cpp](src/AssemblyGenerator/AssemblyGenerator.cpp) | 布局全局数据、字符串与函数栈帧，生成入口和调用序列 |
| [Instructions.cpp](src/AssemblyGenerator/Instructions.cpp) | 把优化后的四元式翻译为 Windows x64 指令 |
| [Output.cpp](src/AssemblyGenerator/Output.cpp) | 输出汇编或调用本机工具链汇编、链接 |

## 测试与格式化

```powershell
Push-Location .\cmake-build-debug
ctest --output-on-failure
Pop-Location
```

CTest 包含 28 个前端和优化用例，Windows x64 MinGW 本机构建还会运行 7 个后端用例，共 35 个。[词法表格](ctest/lexer_format.expected)和[语法树](ctest/ast_format.expected)测试逐行核对两种输出。[semantic.c](ctest/semantic.c) 和 [parser.c](ctest/parser.c) 验证递归调用、表达式和输入输出。[undeclared.c](ctest/undeclared.c)、[type_errors.c](ctest/type_errors.c) 和 [loop_errors.c](ctest/loop_errors.c) 用行尾注释标明预期错误，测试会逐行核对诊断并检查退出码。

四元式测试将 `ctest/ir*.c` 和 [parser.c](ctest/parser.c) 的输出与同名 `.expected` 文件逐行比对，覆盖运算、控制流、嵌套调用、参数转换、取地址和格式化输入输出。另外两个用例确认未声明引用和实参类型错误不会产生部分四元式。

优化测试覆盖[四种基本优化](ctest/optimize.c)、[分支与循环](ctest/opt_flow.c)、[函数副作用和输入输出](ctest/opt_effects.c)、[数值边界](ctest/opt_numbers.c)，并检查语义错误能否阻止优化输出。

[后端测试](ctest/check_assembly.cmake) 分别验证保存 `.s` 后单独链接和通过 `--exe` 一键生成程序的流程。测试产物按配置存放在 `build/ctest/Debug/` 和 `build/ctest/Release/`。测试会运行生成的 EXE 并检查输出及退出码，覆盖递归、栈上传参、全局变量、循环和输入输出。

CMake 找到 `clang-format` 后会提供以下两个可选目标。它们使用 [.clang-format](.clang-format) 中的规则，只处理手写的 C/C++ 文件，跳过词法和文法规则、生成文件及测试输入。

```powershell
# 只检查，不写文件
cmake --build cmake-build-debug --target format-check

# 将格式化结果写回源码
cmake --build cmake-build-debug --target format
```
