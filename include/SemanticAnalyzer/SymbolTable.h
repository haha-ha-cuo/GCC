#pragma once

#include "SemanticAnalyzer/DataType.h"

#include <cstddef>
#include <deque>
#include <iosfwd>
#include <string>
#include <unordered_map>
#include <vector>

enum class SymbolKind { Function, Parameter, Variable };

struct Symbol {
    std::size_t id;
    std::string name;
    DataType type;
    SymbolKind kind;
    std::size_t scopeId;
    int line;
    std::vector<DataType> parameterTypes;
};

class SymbolTable {
  public:
    void enterScope(const std::string &name);
    void exitScope();

    // 返回新登记的符号。重复声明时保留原符号并返回 nullptr。
    const Symbol *insert(const std::string &name, DataType type, SymbolKind kind, int line,
                         std::vector<DataType> parameterTypes = {});
    const Symbol *lookupCurrent(const std::string &name) const;
    const Symbol *lookup(const std::string &name) const;
    const std::deque<Symbol> &symbols() const {
        return entries;
    }
    void print(std::ostream &out) const;

  private:
    struct Scope {
        std::size_t id;
        std::unordered_map<std::string, std::size_t> names;
    };

    // 退出作用域时仅弹出名字索引，声明记录和作用域名称保留到分析结束。
    std::deque<Symbol> entries;
    std::vector<Scope> scopes{{0, {}}};
    std::vector<std::string> scopeNames{"global"};
};
