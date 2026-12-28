#pragma once

#include <string>

// 未指定目录时使用 build/。省略 -o 时，汇编也会打印到标准输出。
void writeAssembly(const std::string &assembly, const char *input, const char *output);
void buildExecutable(const std::string &assembly, const char *input, const char *output);
