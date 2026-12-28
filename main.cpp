#include "AssemblyGenerator/AssemblyGenerator.h"
#include "AssemblyGenerator/Output.h"
#include "IRGenerator/IRGenerator.h"
#include "Optimizer/Optimizer.h"
#include "SemanticAnalyzer/SemanticAnalyzer.h"
#include "bison/ast.hpp"
#include "flex/lexer.h"
#include "parser.h"

#include <cstdio>
#include <exception>
#include <iostream>
#include <string>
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

enum class Mode { Lexer, Ast, Symbols, Semantic, IR, Optimized, Assembly, Executable };

static int compile(Mode mode, const char *input, const char *output) {
    if (mode == Mode::Lexer)
        return dumpTokens();

    SyntaxTree tree;
    if (yyparse(&tree) != 0 || errorCount != 0)
        return 1;
    if (mode == Mode::Ast) {
        printTree(*tree.root);
        return 0;
    }

    SemanticAnalyzer analyzer(tree);
    if (!analyzer.analyze())
        return 1;
    const auto &table = analyzer.symbolTable();
    if (mode == Mode::Symbols) {
        table.print(std::cout);
        return 0;
    }
    if (mode == Mode::Semantic) {
        std::cout << "Semantic analysis passed.\n";
        return 0;
    }

    IRGenerator generator(tree, table);
    if (!generator.generate())
        return 1;
    if (mode == Mode::IR) {
        generator.print(std::cout);
        return 0;
    }

    const auto code = Optimizer(table).optimize(generator.quadruples());
    if (mode == Mode::Optimized) {
        for (const auto &quad : code)
            std::cout << quad << '\n';
        return 0;
    }
    if (mode == Mode::Executable) {
        const auto *entry = table.lookup("main");
        if (!entry || entry->kind != SymbolKind::Function) {
            std::cerr << "Assembly error: --exe requires a main function\n";
            return 1;
        }
    }
    try {
        const auto assembly = AssemblyGenerator(table).generate(code);
        if (mode == Mode::Assembly) {
            writeAssembly(assembly, input, output);
        } else {
            buildExecutable(assembly, input, output);
        }
    } catch (const std::exception &error) {
        std::cerr << "Assembly error: " << error.what() << '\n';
        return 1;
    }
    return 0;
}

int main(int argc, char **argv) {
    const char *path = nullptr;
    const char *output = nullptr;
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
        } else if (arg == "--asm") {
            mode = Mode::Assembly;
        } else if (arg == "--exe") {
            mode = Mode::Executable;
        } else if (arg == "-o" && !output && i + 1 < argc) {
            output = argv[++i];
        } else if (arg == "--help" || path || arg.empty() || arg.front() == '-') {
            std::cerr << "Usage: " << argv[0]
                      << " [--lexer | --ast | --symbols | --semantic | --ir | --opt] [input.c]\n"
                      << "       " << argv[0] << " --asm [input.c] [-o output.s]\n"
                      << "       " << argv[0] << " --exe [input.c] [-o output.exe]\n"
                      << "Default files: build/<input>.s and build/<input>.exe (a for stdin).\n"
                      << "Use -o with a directory to override build/.\n";
            return arg == "--help" ? 0 : 1;
        } else {
            path = argv[i];
        }
    }

    if (output && mode != Mode::Assembly && mode != Mode::Executable) {
        std::cerr << "-o requires --asm or --exe\n";
        return 1;
    }

    yyin = path ? std::fopen(path, "r") : stdin;
    if (!yyin) {
        std::perror(path);
        return 1;
    }

    const int result = compile(mode, path, output);
    if (path) {
        std::fclose(yyin);
    }
    return result;
}
