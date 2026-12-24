#include "SemanticAnalyzer/SemanticAnalyzer.h"

static bool isNumeric(DataType type) {
    return type == DataType::Int || type == DataType::Double;
}

DataType SemanticAnalyzer::checkIdentifier(AstNode &node) {
    node.symbolId.reset();
    const auto *symbol = table.lookup(node.value);
    if (!symbol) {
        return error(node, "undeclared variable '" + node.value + "'");
    }
    if (symbol->kind == SymbolKind::Function) {
        return error(node, "function '" + node.value + "' used as a variable");
    }
    node.symbolId = symbol->id;
    return symbol->type;
}

bool SemanticAnalyzer::checkConversion(const AstNode &value, DataType expected,
                                       const std::string &context) {
    const auto actual = value.inferredType;
    if (actual == DataType::Error || expected == DataType::Error) {
        return false;
    }
    // 普通赋值、传参和返回允许数值类型之间的隐式转换。
    if (actual == expected || (isNumeric(actual) && isNumeric(expected))) {
        return true;
    }
    error(value, context + ": expected " + typeName(expected) + ", got " + typeName(actual));
    return false;
}

DataType SemanticAnalyzer::checkBinary(const AstNode &node) {
    const auto left = node.children[0]->inferredType;
    const auto right = node.children[1]->inferredType;
    if (left == DataType::Error || right == DataType::Error) {
        return DataType::Error;
    }
    const auto &op = node.value;
    const bool integerOnly = op == "%" || op == "&" || op == "^";
    if (integerOnly ? (left != DataType::Int || right != DataType::Int)
                    : (!isNumeric(left) || !isNumeric(right))) {
        return error(node, "operator '" + op + "' requires " + (integerOnly ? "int" : "numeric") +
                               " operands, got " + typeName(left) + " and " + typeName(right));
    }
    if (op == "+" || op == "-" || op == "*" || op == "/") {
        return left == DataType::Double || right == DataType::Double ? DataType::Double
                                                                     : DataType::Int;
    }
    // 关系运算、逻辑运算以及整数运算均返回 int。
    return DataType::Int;
}

DataType SemanticAnalyzer::checkUnary(const AstNode &node) {
    const auto &operand = *node.children[0];
    const auto type = operand.inferredType;
    if (type == DataType::Error) {
        return DataType::Error;
    }
    const auto &op = node.value;
    if (op == "&" || op == "++" || op == "--") {
        if (operand.kind != "Identifier" || type != DataType::Int) {
            return error(node, "operator '" + op + "' requires an int variable");
        }
        return op == "&" ? DataType::IntPointer : type;
    }
    if (!isNumeric(type)) {
        return error(node,
                     "operator '" + op + "' requires a numeric operand, got " + typeName(type));
    }
    return op == "!" ? DataType::Int : type;
}

DataType SemanticAnalyzer::checkCall(const AstNode &node) {
    auto &name = *node.children[0];
    name.symbolId.reset();
    const auto *symbol = table.lookup(name.value);
    if (!symbol) {
        if (name.value == "printf" || name.value == "scanf") {
            name.inferredType = DataType::Int;
            return checkBuiltin(node);
        }
        name.inferredType = DataType::Error;
        return error(name, "undeclared function '" + name.value + "'");
    }
    name.symbolId = symbol->id;
    name.inferredType = symbol->type;
    if (symbol->kind != SymbolKind::Function) {
        return error(name, "'" + name.value + "' is not a function");
    }
    const auto &args = node.children[1]->children;
    const auto &params = symbol->parameterTypes;
    if (args.size() != params.size()) {
        return error(name, "'" + name.value + "' expects " + std::to_string(params.size()) +
                               " argument(s), got " + std::to_string(args.size()));
    }
    bool valid = true;
    for (std::size_t i = 0; i < args.size(); ++i) {
        if (!checkConversion(*args[i], params[i],
                             "argument " + std::to_string(i + 1) + " of '" + name.value + "'")) {
            valid = false;
        }
    }
    return valid ? symbol->type : DataType::Error;
}

DataType SemanticAnalyzer::checkBuiltin(const AstNode &node) {
    const auto &name = node.children[0]->value;
    const auto &args = node.children[1]->children;
    if (args.empty() || args[0]->inferredType != DataType::String) {
        if (!args.empty() && args[0]->inferredType == DataType::Error) {
            return DataType::Error;
        }
        return error(node, "'" + name + "' requires a format string");
    }

    // 只处理当前子集的简单格式符。可变参数须直接匹配格式，不能套用赋值转换。
    const auto &format = args[0]->value;
    std::size_t next = 1;
    bool valid = true;
    for (std::size_t i = 1; i + 1 < format.size(); ++i) {
        if (format[i] != '%') {
            continue;
        }
        const char spec = format[++i];
        if (spec == '%') {
            continue;
        }
        DataType expected;
        if (spec == 'd' || spec == 'i') {
            expected = name == "scanf" ? DataType::IntPointer : DataType::Int;
        } else if (name == "printf" && spec == 'f') {
            expected = DataType::Double;
        } else if (name == "printf" && spec == 's') {
            expected = DataType::String;
        } else if (name == "printf" && spec == 'c') {
            expected = DataType::Int;
        } else {
            return error(*args[0],
                         "unsupported format in '" + name + "' at " + format.substr(i - 1, 2));
        }
        if (next >= args.size()) {
            return error(node, "too few arguments for '" + name + "' format");
        }
        const auto &arg = *args[next++];
        if (arg.inferredType == DataType::Error) {
            valid = false;
        } else if (arg.inferredType != expected) {
            error(arg, name + " '%" + spec + "' expects " + typeName(expected) + ", got " +
                           typeName(arg.inferredType));
            valid = false;
        }
    }
    if (next != args.size()) {
        return error(node, "too many arguments for '" + name + "' format");
    }
    return valid ? DataType::Int : DataType::Error;
}
