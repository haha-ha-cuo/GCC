#pragma once

#include "IRGenerator/Quadruple.h"
#include "SemanticAnalyzer/SymbolTable.h"
#include "bison/ast.hpp"

#include <cstddef>
#include <iosfwd>
#include <string>
#include <vector>

class IRGenerator {
  public:
    // 语法树和符号表必须来自同一次成功的语义分析。
    IRGenerator(const SyntaxTree &tree, const SymbolTable &symbols);
    bool generate();
    const std::vector<Quadruple> &quadruples() const {
        return code;
    }
    void print(std::ostream &out) const;

  private:
    const SyntaxTree &tree;
    const SymbolTable &table;
    std::vector<Quadruple> code;
    std::size_t tempCount = 0;

    void visit(const AstNode &node);
    std::string generateExpression(const AstNode &node);
    std::string generateAs(const AstNode &node, DataType target);
    std::string symbolName(const AstNode &name) const;
    std::string newTemp();
    void emit(const std::string &op, const std::string &arg1, const std::string &arg2,
              const std::string &result);
};
