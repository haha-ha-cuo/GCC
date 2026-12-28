#include "IRGenerator/IRGenerator.h"

void IRGenerator::generateIf(const AstNode &node, const LoopTargets *loop) {
    const auto &children = node.children;
    const bool hasElse = children.size() == 3;
    const auto thenLabel = newLabel();
    const auto falseLabel = newLabel();
    const auto endLabel = hasElse ? newLabel() : falseLabel;

    generateCondition(*children[0], thenLabel, falseLabel);
    emit("label", "_", "_", thenLabel);
    visit(*children[1], loop);
    if (hasElse) {
        emit("jmp", "_", "_", endLabel);
        emit("label", "_", "_", falseLabel);
        visit(*children[2], loop);
    }
    emit("label", "_", "_", endLabel);
}

void IRGenerator::generateWhile(const AstNode &node) {
    const auto conditionLabel = newLabel();
    const auto bodyLabel = newLabel();
    const auto endLabel = newLabel();
    const LoopTargets targets{endLabel, conditionLabel};

    emit("label", "_", "_", conditionLabel);
    generateCondition(*node.children[0], bodyLabel, endLabel);
    emit("label", "_", "_", bodyLabel);
    visit(*node.children[1], &targets);
    emit("jmp", "_", "_", conditionLabel);
    emit("label", "_", "_", endLabel);
}

void IRGenerator::generateDoWhile(const AstNode &node) {
    const auto bodyLabel = newLabel();
    const auto conditionLabel = newLabel();
    const auto endLabel = newLabel();
    const LoopTargets targets{endLabel, conditionLabel};

    // 先执行一次循环体，continue 仍须检查尾部条件。
    emit("label", "_", "_", bodyLabel);
    visit(*node.children[0], &targets);
    emit("label", "_", "_", conditionLabel);
    generateCondition(*node.children[1], bodyLabel, endLabel);
    emit("label", "_", "_", endLabel);
}

void IRGenerator::generateFor(const AstNode &node) {
    const auto &children = node.children;
    const auto &condition = *children[1];
    const auto &step = *children[2];
    const auto conditionLabel = newLabel();
    const auto stepLabel = step.kind == "Empty" ? conditionLabel : newLabel();
    const auto endLabel = newLabel();
    const LoopTargets targets{endLabel, stepLabel};

    // 初始化只执行一次。省略条件时直接进入循环体。
    visit(*children[0]);
    emit("label", "_", "_", conditionLabel);
    if (condition.kind != "Empty") {
        const auto bodyLabel = newLabel();
        generateCondition(condition, bodyLabel, endLabel);
        emit("label", "_", "_", bodyLabel);
    }
    visit(*children[3], &targets);
    if (step.kind != "Empty") {
        emit("label", "_", "_", stepLabel);
        visit(step);
    }
    emit("jmp", "_", "_", conditionLabel);
    emit("label", "_", "_", endLabel);
}
