//
// Created by hh on 2026/12/24.
//

#ifndef GCC_SEMANTICANALYZER_H
#define GCC_SEMANTICANALYZER_H

#include "SemanticAnalyzer/SymbolTable.h"
#include "bison/ast.hpp"

class SemanticAnalyzer {
  public:
    // 调用方持有语法树，必须保证它在分析器使用期间有效。
    explicit SemanticAnalyzer(SyntaxTree &tree);
    bool analyze();
    const SymbolTable &symbolTable() const {
        return table;
    }

  private:
    SyntaxTree &syntaxTree;
    SymbolTable table;
    int errors = 0;
    const AstNode *currentFunction = nullptr;

    void visit(AstNode &node, const AstNode *parent = nullptr,
               DataType declaredType = DataType::Unknown, bool inLoop = false);
    void enterNode(AstNode &node, DataType declaredType);
    void exitNode(AstNode &node);
    void declare(AstNode &name, DataType type, SymbolKind kind,
                 std::vector<DataType> parameterTypes = {});

    DataType checkIdentifier(AstNode &node);
    DataType checkBinary(const AstNode &node);
    DataType checkUnary(const AstNode &node);
    DataType checkCall(const AstNode &node);
    DataType checkBuiltin(const AstNode &node);
    bool checkConversion(const AstNode &value, DataType expected, const std::string &context);
    DataType error(const AstNode &node, const std::string &message);
};

#endif // GCC_SEMANTICANALYZER_H
