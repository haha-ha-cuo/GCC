#pragma once

#include <deque>
#include <initializer_list>
#include <string>
#include <vector>

struct AstNode {
    std::string kind;
    int line;
    std::string value;
    std::vector<AstNode *> children;

    AstNode *append(AstNode *child) {
        children.push_back(child);
        return this;
    }
};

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
