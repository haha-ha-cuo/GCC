#pragma once

#include "SemanticAnalyzer/DataType.h"

#include <cstddef>
#include <deque>
#include <initializer_list>
#include <iosfwd>
#include <optional>
#include <string>
#include <vector>

struct AstNode {
    std::string kind;
    int line;
    std::string value;
    std::vector<AstNode *> children;
    DataType inferredType = DataType::Unknown;
    // 语义分析绑定声明及其引用。作用域退出后仍可通过 ID 访问对应符号。
    std::optional<std::size_t> symbolId = std::nullopt;

    AstNode *append(AstNode *child) {
        children.push_back(child);
        return this;
    }
};

void printTree(std::ostream &out, const AstNode &root);

// 语法树统一持有节点。deque 尾部插入不会使 Bison 栈中已有的节点指针失效。
struct SyntaxTree {
    std::deque<AstNode> nodes;
    AstNode *root = nullptr;

    AstNode *make(const char *kind, int line, const char *value = "",
                  std::initializer_list<AstNode *> children = {}) {
        nodes.push_back({kind, line, value, children});
        return &nodes.back();
    }
};
