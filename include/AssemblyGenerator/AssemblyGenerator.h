#pragma once

#include "IRGenerator/Quadruple.h"
#include "SemanticAnalyzer/SymbolTable.h"

#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

// Windows x64，GNU 汇编器的 Intel 语法。输入为优化后保留类型转换的四元式。
class AssemblyGenerator {
  public:
    explicit AssemblyGenerator(const SymbolTable &symbols) : table(symbols) {}
    std::string generate(const std::vector<Quadruple> &code);

  private:
    struct Slot {
        std::string address;
        DataType type;
    };
    const SymbolTable &table;
    std::ostringstream out;
    std::unordered_map<std::string, Slot> globals, slots;
    std::unordered_map<std::string, std::string> strings;
    std::string exitLabel;

    void function(const std::string &name, const std::vector<Quadruple> &body);
    void instruction(const Quadruple &q);
    void arguments(const std::vector<std::string> &args);
    DataType typeOf(const std::string &value) const;
    const std::string &address(const std::string &value) const;
    void loadInt(const std::string &value, const std::string &reg);
    void loadWide(const std::string &value);
    void loadDouble(const std::string &value, const std::string &reg);
    void store(const std::string &result);
    void compare(const std::string &op, bool real);
};
