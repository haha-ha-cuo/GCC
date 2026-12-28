#include "IRGenerator/IRGenerator.h"
#include "Optimizer/Optimizer.h"
#include "SemanticAnalyzer/SemanticAnalyzer.h"
#include "bison/ast.hpp"
#include "flex/lexer.h"
#include "parser.h"

#include <cstdio>
#include <iostream>
#include <string_view>

static void printTree(const AstNode &node, int depth = 0) {
    std::cout << std::string(depth * 2, ' ') << node.kind;
    if (!node.value.empty()) {
        std::cout << ' ' << node.value;
    }
    std::cout << "  [line " << node.line << "]\n";
    for (const auto *child : node.children) {
        printTree(*child, depth + 1);
    }
}

int main(int argc, char **argv) {
    const char *path = nullptr;
    enum class Mode { Lexer, Ast, Symbols, Semantic, IR, Optimized };
    Mode mode = Mode::Ast;
    for (int i = 1; i < argc; ++i) {
        std::string_view arg = argv[i];
        if (arg == "--lexer") {
            mode = Mode::Lexer;
        } else if (arg == "--ast") {
            mode = Mode::Ast;
        } else if (arg == "--symbols") { // 符号表
            mode = Mode::Symbols;
        } else if (arg == "--semantic") { // 语义检查
            mode = Mode::Semantic;
        } else if (arg == "--ir") {
            mode = Mode::IR;
        } else if (arg == "--opt") {
            mode = Mode::Optimized;
        } else if (arg == "--help" || path || arg.empty() || arg.front() == '-') {
            std::cerr << "Usage: " << argv[0]
                      << " [--lexer | --ast | --symbols | --semantic | --ir | --opt] [input.c]\n";
            return arg == "--help" ? 0 : 1;
        } else {
            path = argv[i];
        }
    }

    yyin = path ? std::fopen(path, "r") : stdin;
    if (!yyin) {
        std::perror(path);
        return 1;
    }

    int result;
    if (mode == Mode::Lexer) {
        result = dumpTokens();
    } else {
        SyntaxTree tree;
        result = yyparse(&tree);
        if (result != 0 || errorCount != 0) {
            result = 1;
        } else if (mode == Mode::Ast) {
            printTree(*tree.root);
        } else {
            SemanticAnalyzer analyzer(tree);
            if (!analyzer.analyze()) {
                result = 1;
            } else if (mode == Mode::Symbols) {
                analyzer.symbolTable().print(std::cout);
            } else if (mode == Mode::IR || mode == Mode::Optimized) {
                IRGenerator generator(tree, analyzer.symbolTable());
                if (!generator.generate()) {
                    result = 1;
                } else if (mode == Mode::Optimized) {
                    Optimizer optimizer(analyzer.symbolTable());
                    for (const auto &quad : optimizer.optimize(generator.quadruples())) {
                        std::cout << quad << '\n';
                    }
                } else {
                    generator.print(std::cout);
                }
            } else {
                std::cout << "Semantic analysis passed.\n";
            }
        }
    }
    if (path) {
        std::fclose(yyin);
    }
    return result;
}
