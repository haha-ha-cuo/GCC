#include "IRGenerator/IRGenerator.h"

#include <iostream>
#include <stdexcept>

IRGenerator::IRGenerator(const SyntaxTree &tree, const SymbolTable &symbols)
    : tree(tree), table(symbols) {}

bool IRGenerator::generate() {
    code.clear();
    tempCount = 0;
    labelCount = 0;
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

std::string IRGenerator::newLabel() {
    return "L" + std::to_string(++labelCount);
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

void IRGenerator::visit(const AstNode &node, const LoopTargets *loop) {
    const auto &children = node.children;
    if (node.kind == "Program" || node.kind == "Block" || node.kind == "Declarators" ||
        node.kind == "Parameters") {
        for (const auto *child : children) {
            visit(*child, loop);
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
    } else if (node.kind == "If") {
        generateIf(node, loop);
    } else if (node.kind == "While") {
        generateWhile(node);
    } else if (node.kind == "DoWhile") {
        generateDoWhile(node);
    } else if (node.kind == "For") {
        generateFor(node);
    } else if (node.kind == "Break" || node.kind == "Continue") {
        if (!loop) {
            throw std::runtime_error("at line " + std::to_string(node.line) + ": " + node.kind +
                                     " outside a loop");
        }
        emit("jmp", "_", "_", node.kind == "Break" ? loop->breakLabel : loop->continueLabel);
    } else if (node.kind == "Call") {
        generateCall(node, false);
    } else if (node.kind == "Return") {
        // 当前文法中只有 int 函数可以带返回值。
        const auto &value = *children[0];
        emit("return", value.kind == "Empty" ? "_" : generateAs(value, DataType::Int), "_", "_");
    } else if (node.kind != "Empty") {
        // 表达式语句保留副作用，丢弃最终的值。
        generateExpression(node);
    }
}

bool IRGenerator::mayModifyVariables(const AstNode &node) {
    if (node.kind == "Call" || node.kind == "Assign" || node.kind == "Prefix" ||
        node.kind == "Postfix") {
        return true;
    }
    for (const auto *child : node.children) {
        if (mayModifyVariables(*child)) {
            return true;
        }
    }
    return false;
}

// 下列表达式直接返回变量的位置。后续调用可能改变该位置的值。
static bool yieldsVariable(const AstNode &node) {
    if (node.kind == "Unary" && node.value == "+") {
        return yieldsVariable(*node.children[0]);
    }
    return node.kind == "Identifier" || node.kind == "Assign" || node.kind == "Prefix";
}

std::string IRGenerator::generateAs(const AstNode &node, DataType target, bool preserveValue) {
    const auto value = generateExpression(node);
    if (node.inferredType != target) {
        const auto temp = newTemp();
        emit("cast", value, typeName(target), temp);
        return temp;
    }
    if (preserveValue && yieldsVariable(node)) {
        const auto temp = newTemp();
        emit("=", value, "_", temp);
        return temp;
    }
    return value;
}

// 条件上下文只需要两个跳转目标。嵌套的逻辑运算可以直接共享外层目标。
void IRGenerator::generateCondition(const AstNode &node, const std::string &trueLabel,
                                    const std::string &falseLabel) {
    const auto &children = node.children;
    if (node.kind == "Unary" && node.value == "!") {
        generateCondition(*children[0], falseLabel, trueLabel);
        return;
    }
    if (node.kind == "Binary" && (node.value == "&&" || node.value == "||")) {
        const auto rightLabel = newLabel();
        if (node.value == "&&") {
            // 左侧为假时直接跳过右侧。
            generateCondition(*children[0], rightLabel, falseLabel);
        } else {
            // 左侧为真时直接跳过右侧。
            generateCondition(*children[0], trueLabel, rightLabel);
        }
        emit("label", "_", "_", rightLabel);
        generateCondition(*children[1], trueLabel, falseLabel);
        return;
    }

    // 直接判断原值是否非零，避免把 0.5 等浮点数截断为 0。
    const auto value = generateExpression(node);
    emit("jnz", value, "_", trueLabel);
    emit("jmp", "_", "_", falseLabel);
}

// 赋值、算术和返回值需要实际的 int 结果，在两条分支上写入同一临时变量。
std::string IRGenerator::generateLogicalValue(const AstNode &node) {
    const auto trueLabel = newLabel();
    const auto falseLabel = newLabel();
    const auto endLabel = newLabel();
    generateCondition(node, trueLabel, falseLabel);

    const auto result = newTemp();
    emit("label", "_", "_", trueLabel);
    emit("=", "1", "_", result);
    emit("jmp", "_", "_", endLabel);
    emit("label", "_", "_", falseLabel);
    emit("=", "0", "_", result);
    emit("label", "_", "_", endLabel);
    return result;
}

// 返回父表达式可以直接使用的常量、符号名或临时变量。
std::string IRGenerator::generateExpression(const AstNode &node) {
    const auto &children = node.children;
    const auto &op = node.value;
    if (node.kind == "Number" || node.kind == "String") {
        return node.value;
    }
    if (node.kind == "Call") {
        return generateCall(node, true);
    }
    if (node.kind == "Identifier") {
        return symbolName(node);
    }
    if (node.kind == "Assign") {
        const auto target = symbolName(*children[0]);
        emit("=", generateAs(*children[1], node.inferredType), "_", target);
        return target;
    }
    if (node.kind == "Binary" && (op == "&&" || op == "||")) {
        return generateLogicalValue(node);
    }
    if (node.kind == "Binary") {
        // 比较的结果是 int，但两个操作数仍须按共同数值类型计算。
        const bool useDouble = children[0]->inferredType == DataType::Double ||
                               children[1]->inferredType == DataType::Double;
        const auto operandType = useDouble ? DataType::Double : DataType::Int;
        const auto left =
            generateAs(*children[0], operandType,
                       yieldsVariable(*children[0]) && mayModifyVariables(*children[1]));
        const auto right = generateAs(*children[1], operandType);
        const auto temp = newTemp();
        emit(op, left, right, temp);
        return temp;
    }
    if (node.kind == "Unary" && op == "&") {
        const auto address = newTemp();
        emit("addr", symbolName(*children[0]), "_", address);
        return address;
    }
    if (node.kind == "Unary" && (op == "+" || op == "-" || op == "!")) {
        const auto operand = generateExpression(*children[0]);
        if (op == "+") {
            return operand;
        }
        const auto temp = newTemp();
        emit(op == "!" ? "!" : "neg", operand, "_", temp);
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
