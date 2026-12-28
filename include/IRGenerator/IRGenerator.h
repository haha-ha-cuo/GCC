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
    std::size_t labelCount = 0;

    // 将最近一层循环的目标传给循环体。退出递归时自动恢复外层目标。
    struct LoopTargets {
        std::string breakLabel;
        std::string continueLabel;
    };

    void visit(const AstNode &node, const LoopTargets *loop = nullptr);
    void generateIf(const AstNode &node, const LoopTargets *loop);
    void generateWhile(const AstNode &node);
    void generateDoWhile(const AstNode &node);
    void generateFor(const AstNode &node);
    std::string generateCall(const AstNode &node, bool useResult);
    static bool mayModifyVariables(const AstNode &node);
    std::string generateExpression(const AstNode &node);
    std::string generateAs(const AstNode &node, DataType target, bool preserveValue = false);
    void generateCondition(const AstNode &node, const std::string &trueLabel,
                           const std::string &falseLabel);
    std::string generateLogicalValue(const AstNode &node);
    std::string symbolName(const AstNode &name) const;
    std::string newTemp();
    std::string newLabel();
    void emit(const std::string &op, const std::string &arg1, const std::string &arg2,
              const std::string &result);
};
