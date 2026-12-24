#include "IRGenerator/IRGenerator.h"

#include <iostream>
#include <stdexcept>

IRGenerator::IRGenerator(const SyntaxTree &tree, const SymbolTable &symbols)
    : tree(tree), table(symbols) {}

bool IRGenerator::generate() {
    code.clear();
    tempCount = 0;
    if (!tree.root) {
        return false;
    }
    try {
        visit(*tree.root);
        return true;
    } catch (const std::runtime_error &error) {
        // 不把失败前生成的片段当成完整程序交给后续阶段。
        code.clear();
        std::cerr << "IR error " << error.what() << '\n';
        return false;
    }
}

void IRGenerator::print(std::ostream &out) const {
    for (const auto &quad : code) {
        out << quad << '\n';
    }
}

void IRGenerator::emit(const std::string &op, const std::string &arg1, const std::string &arg2,
                       const std::string &result) {
    code.push_back({op, arg1, arg2, result});
}

std::string IRGenerator::newTemp() {
    return "t" + std::to_string(++tempCount);
}

std::string IRGenerator::symbolName(const AstNode &name) const {
    // 语义分析结束后局部作用域已弹出，按绑定的 ID 取符号，避免重新按名字查找。
    if (!name.symbolId || *name.symbolId >= table.symbols().size()) {
        throw std::runtime_error("at line " + std::to_string(name.line) + ": unbound identifier '" +
                                 name.value + "'");
    }
    const auto &symbol = table.symbols()[*name.symbolId];
    return symbol.name + "#" + std::to_string(symbol.id);
}

void IRGenerator::visit(const AstNode &node) {
    const auto &children = node.children;
    if (node.kind == "Program" || node.kind == "Block" || node.kind == "Declarators" ||
        node.kind == "Parameters") {
        for (const auto *child : children) {
            visit(*child);
        }
    } else if (node.kind == "Function") {
        const auto name = symbolName(*children[1]);
        emit("func", children[0]->value, "_", name);
        visit(*children[2]);
        visit(*children[3]);
        emit("end", "_", "_", name);
    } else if (node.kind == "Parameter") {
        emit("param", children[0]->value, "_", symbolName(*children[1]));
    } else if (node.kind == "Declaration") {
        visit(*children[1]);
    } else if (node.kind == "Variable") {
        const auto &name = *children[0];
        const auto target = symbolName(name);
        if (children.size() == 1) {
            emit("decl", typeName(name.inferredType), "_", target);
        } else {
            emit("=", generateAs(*children[1], name.inferredType), "_", target);
        }
    } else if (node.kind == "Return") {
        // 当前文法中只有 int 函数可以带返回值。
        const auto &value = *children[0];
        emit("return", value.kind == "Empty" ? "_" : generateAs(value, DataType::Int), "_", "_");
    } else if (node.kind != "Empty") {
        // 表达式语句保留副作用，丢弃最终的值。
        generateExpression(node);
    }
}

std::string IRGenerator::generateAs(const AstNode &node, DataType target) {
    const auto value = generateExpression(node);
    if (node.inferredType == target) {
        return value;
    }
    const auto temp = newTemp();
    emit("cast", value, typeName(target), temp);
    return temp;
}

// 后序生成，返回父表达式可以直接使用的常量、符号名或临时变量。
std::string IRGenerator::generateExpression(const AstNode &node) {
    const auto &children = node.children;
    const auto &op = node.value;
    if (node.kind == "Number") {
        return node.value;
    }
    if (node.kind == "Identifier") {
        return symbolName(node);
    }
    if (node.kind == "Assign") {
        const auto target = symbolName(*children[0]);
        emit("=", generateAs(*children[1], node.inferredType), "_", target);
        return target;
    }
    if (node.kind == "Binary" &&
        (op == "+" || op == "-" || op == "*" || op == "/" || op == "%" || op == "^" || op == "&")) {
        const auto left = generateAs(*children[0], node.inferredType);
        const auto right = generateAs(*children[1], node.inferredType);
        const auto temp = newTemp();
        emit(op, left, right, temp);
        return temp;
    }
    if (node.kind == "Unary" && (op == "+" || op == "-")) {
        const auto operand = generateExpression(*children[0]);
        if (op == "+") {
            return operand;
        }
        const auto temp = newTemp();
        emit("neg", operand, "_", temp);
        return temp;
    }
    if (node.kind == "Prefix" || node.kind == "Postfix") {
        const auto target = symbolName(*children[0]);
        auto value = target;
        if (node.kind == "Postfix") {
            // 后缀运算的结果是更新前的值。
            value = newTemp();
            emit("=", target, "_", value);
        }
        emit(op == "++" ? "+" : "-", target, "1", target);
        return value;
    }
    throw std::runtime_error("at line " + std::to_string(node.line) + ": unsupported " + node.kind +
                             (op.empty() ? "" : " '" + op + "'"));
}
