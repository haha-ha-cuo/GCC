#include "ast.hpp"
#include "lexer.h"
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
    bool lexerOnly = false;
    for (int i = 1; i < argc; ++i) {
        std::string_view arg = argv[i];
        if (arg == "--lexer") {
            lexerOnly = true;
        } else if (arg == "--ast") {
            lexerOnly = false;
        } else if (arg == "--help" || path || arg.empty() || arg.front() == '-') {
            std::cerr << "Usage: " << argv[0] << " [--lexer | --ast] [input.c]\n";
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
    if (lexerOnly) {
        result = dumpTokens();
    } else {
        SyntaxTree tree;
        result = yyparse(&tree);
        if (result == 0 && errorCount == 0) {
            printTree(*tree.root);
        } else {
            result = 1;
        }
    }
    if (path) {
        std::fclose(yyin);
    }
    return result;
}
