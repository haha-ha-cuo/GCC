#include "SemanticAnalyzer/SemanticAnalyzer.h"

#include <iostream>
#include <utility>

static DataType declaredTypeOf(const AstNode &declaration) {
    return declaration.children[0]->value == "void" ? DataType::Void : DataType::Int;
}

SemanticAnalyzer::SemanticAnalyzer(SyntaxTree &tree) : syntaxTree(tree) {}

bool SemanticAnalyzer::analyze() {
    table = SymbolTable{};
    currentFunction = nullptr;
    errors = 0;
    if (!syntaxTree.root) {
        return false;
    }
    visit(*syntaxTree.root);
    return errors == 0;
}

void SemanticAnalyzer::visit(AstNode &node, const AstNode *parent, DataType declaredType,
                             bool inLoop) {
    // 函数参数与最外层函数体共享作用域，只有嵌套块另开作用域。
    const bool functionBody = node.kind == "Block" && parent && parent->kind == "Function";
    node.inferredType = DataType::Unknown;
    if (node.kind == "Declaration") {
        declaredType = declaredTypeOf(node);
    }
    if (!functionBody) {
        enterNode(node, declaredType);
    }

    if (node.kind == "While" || node.kind == "DoWhile" || node.kind == "For") {
        inLoop = true;
    } else if (!inLoop && (node.kind == "Break" || node.kind == "Continue")) {
        const std::string keyword = node.kind == "Break" ? "break" : "continue";
        error(node, "'" + keyword + "' outside a loop");
    }

    for (std::size_t i = 0; i < node.children.size(); ++i) {
        // 声明的名字由 declare 处理，调用的函数名由 checkCall 处理。
        if ((i == 1 && (node.kind == "Function" || node.kind == "Parameter")) ||
            (i == 0 && (node.kind == "Variable" || node.kind == "Call"))) {
            continue;
        }
        visit(*node.children[i], &node, declaredType, inLoop);
    }

    // 子表达式的类型已经确定，可以检查当前节点。
    if (!functionBody) {
        exitNode(node);
    }
}

void SemanticAnalyzer::enterNode(AstNode &node, DataType declaredType) {
    if (node.kind == "Function") {
        auto &name = *node.children[1];
        // 在进入函数体之前登记完整签名，递归调用也可以查到形参类型。
        std::vector<DataType> parameters;
        for (const auto *parameter : node.children[2]->children) {
            const auto type = declaredTypeOf(*parameter);
            parameters.push_back(type == DataType::Void ? DataType::Error : type);
        }
        declare(name, declaredTypeOf(node), SymbolKind::Function, std::move(parameters));
        currentFunction = &node;
        table.enterScope(name.value);
    } else if (node.kind == "Parameter") {
        declare(*node.children[1], declaredTypeOf(node), SymbolKind::Parameter);
    } else if (node.kind == "Variable") {
        // 按声明顺序逐个登记，int a = 1, b = a; 中的 b 可以引用 a。
        declare(*node.children[0], declaredType, SymbolKind::Variable);
    } else if (node.kind == "Block") {
        table.enterScope("block");
    } else if (node.kind == "For") {
        table.enterScope("for");
    }
}

void SemanticAnalyzer::exitNode(AstNode &node) {
    const auto &children = node.children;
    if (node.kind == "Identifier") {
        node.inferredType = checkIdentifier(node);
    } else if (node.kind == "Number") {
        // 十六进制整数也可能含有 e/E。
        const bool hex = node.value.compare(0, 2, "0x") == 0 || node.value.compare(0, 2, "0X") == 0;
        node.inferredType = !hex && node.value.find_first_of(".eE") != std::string::npos
                                ? DataType::Double
                                : DataType::Int;
    } else if (node.kind == "String") {
        node.inferredType = DataType::String;
    } else if (node.kind == "Variable" && children.size() == 2) {
        checkConversion(*children[1], children[0]->inferredType,
                        "initialization of '" + children[0]->value + "'");
    } else if (node.kind == "Assign") {
        const auto &target = *children[0];
        const bool ok = checkConversion(*children[1], target.inferredType,
                                        "assignment to '" + target.value + "'");
        node.inferredType = ok ? target.inferredType : DataType::Error;
    } else if (node.kind == "Binary") {
        node.inferredType = checkBinary(node);
    } else if (node.kind == "Unary" || node.kind == "Prefix" || node.kind == "Postfix") {
        node.inferredType = checkUnary(node);
    } else if (node.kind == "Call") {
        node.inferredType = checkCall(node);
    } else if (node.kind == "If" || node.kind == "While" || node.kind == "DoWhile" ||
               node.kind == "For") {
        const auto &condition = *children[node.kind == "For" || node.kind == "DoWhile" ? 1 : 0];
        if (condition.kind != "Empty") {
            checkConversion(condition, DataType::Int, node.kind + " condition");
        }
    } else if (node.kind == "Return") {
        const auto &function = *currentFunction->children[1];
        const auto &value = *children[0];
        if (function.inferredType == DataType::Void) {
            if (value.kind != "Empty" && value.inferredType != DataType::Error) {
                error(node, "void function '" + function.value + "' cannot return a value");
            }
        } else if (value.kind == "Empty") {
            error(node, "function '" + function.value + "' must return a value");
        } else {
            checkConversion(value, function.inferredType, "return from '" + function.value + "'");
        }
    }

    if (node.kind == "Function") {
        currentFunction = nullptr;
    }
    if (node.kind == "Function" || node.kind == "Block" || node.kind == "For") {
        table.exitScope();
    }
}

void SemanticAnalyzer::declare(AstNode &name, DataType type, SymbolKind kind,
                               std::vector<DataType> parameterTypes) {
    if (kind != SymbolKind::Function && type == DataType::Void) {
        type = error(name, "'" + name.value + "' cannot have type void");
    }
    name.inferredType = type;
    const auto *symbol = table.insert(name.value, type, kind, name.line, std::move(parameterTypes));
    if (symbol) {
        name.symbolId = symbol->id;
    } else {
        name.symbolId.reset();
        const auto *previous = table.lookupCurrent(name.value);
        error(name, "duplicate declaration of '" + name.value + "' (first declared at line " +
                        std::to_string(previous->line) + ")");
    }
}

DataType SemanticAnalyzer::error(const AstNode &node, const std::string &message) {
    std::cerr << "Semantic error at line " << node.line << ": " << message << '\n';
    ++errors;
    return DataType::Error;
}
