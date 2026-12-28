#include "IRGenerator/IRGenerator.h"

#include <stdexcept>

std::string IRGenerator::generateCall(const AstNode &node, bool useResult) {
    const auto &name = *node.children[0];
    const auto &args = node.children[1]->children;
    // 只有内置函数没有符号 ID。用户定义的同名函数仍按自身签名处理。
    const bool builtin = !name.symbolId && (name.value == "printf" || name.value == "scanf");
    const auto callee = builtin ? name.value : symbolName(name);
    const auto *function = builtin ? nullptr : &table.symbols()[*name.symbolId];
    if (function && function->parameterTypes.size() != args.size()) {
        throw std::runtime_error("at line " + std::to_string(node.line) +
                                 ": argument count mismatch for " + callee);
    }

    // 从左向右求值。如果后面的实参可能改写变量，先保存前面已经读到的值。
    std::size_t lastEffect = args.size();
    while (lastEffect > 0 && !mayModifyVariables(*args[lastEffect - 1])) {
        --lastEffect;
    }
    std::vector<std::string> values;
    values.reserve(args.size());
    for (std::size_t i = 0; i < args.size(); ++i) {
        const auto &arg = *args[i];
        const auto target = function ? function->parameterTypes[i] : arg.inferredType;
        values.push_back(generateAs(arg, target, i + 1 < lastEffect));
    }

    // 内层调用生成完毕后，连续发出本次调用的实参。序号从 1 开始。
    for (std::size_t i = 0; i < values.size(); ++i) {
        emit("arg", values[i], std::to_string(i + 1), "_");
    }
    const auto result = useResult && node.inferredType != DataType::Void ? newTemp() : "_";
    emit("call", callee, std::to_string(values.size()), result);
    return result;
}
