#include "bison/ast.hpp"

#include <ostream>
#include <unordered_map>
#include <utility>

namespace {
using NodeId = std::size_t;
using Children = std::vector<NodeId>;

// 仅为展示合并文法辅助节点，保留语义分析和代码生成使用的原树。
struct DisplayNode {
    std::string label;
    std::string attribute;
    Children children;
};

class DisplayTree {
    std::vector<DisplayNode> nodes;
    std::unordered_map<std::string, NodeId> identifiers;

    NodeId add(std::string label, std::string attribute = {}, Children children = {}) {
        nodes.push_back({std::move(label), std::move(attribute), std::move(children)});
        return nodes.size() - 1;
    }

    Children visitChildren(const AstNode &node) {
        Children children;
        for (const auto *child : node.children)
            children.push_back(visit(*child));
        return children;
    }

    NodeId function(const AstNode &node) {
        const auto &parts = node.children;
        const bool isMain = parts[1]->value == "main";
        const auto type = visit(*parts[0]);
        Children declaration;
        if (isMain)
            declaration.push_back(type);
        else
            declaration.push_back(add("Var Declaration", {}, {type, visit(*parts[1])}));
        if (!parts[2]->children.empty())
            declaration.push_back(visit(*parts[2]));
        const auto header =
            add(isMain ? "Main Declaration" : "Function Declaration", {}, std::move(declaration));
        return add("Function Definition", {}, {header, visit(*parts[3])});
    }

    NodeId visit(const AstNode &node) {
        const auto &kind = node.kind;
        const auto &parts = node.children;
        if (kind == "Function")
            return function(node);
        if (kind == "Identifier") {
            // 同一拼写复用展示编号。不同作用域的符号仍由语义分析独立绑定。
            auto [entry, inserted] = identifiers.try_emplace(node.value, nodes.size());
            if (inserted)
                add("ID Declaration", node.value);
            return entry->second;
        }
        if (kind == "Type")
            return add("Type Specifier", node.value);
        if (kind == "Number" || kind == "String")
            return add("Const Declaration", node.value);
        if (kind == "Declaration") {
            Children items{visit(*parts[0])};
            for (const auto *variable : parts[1]->children)
                items.push_back(visit(*variable));
            return add("Var Declaration", {}, std::move(items));
        }
        if (kind == "Variable")
            return parts.size() == 1 ? visit(*parts[0]) : add("Expr", "op:=", visitChildren(node));
        if (kind == "Call") {
            const auto &name = parts[0]->value;
            const char *label = "Call expression";
            if (name == "printf" || name == "print")
                label = "WriteK statement";
            else if (name == "scanf" || name == "read")
                label = "ReadK statement";
            return add(label, name, visitChildren(*parts[1]));
        }

        auto children = visitChildren(node);
        if (kind == "Parameters")
            return add("Parameter Declaration", {}, std::move(children));
        if (kind == "Parameter")
            return add("Var Declaration", {}, std::move(children));
        if (kind == "Block")
            return add("CompoundK statement", {}, std::move(children));
        if (kind == "Assign" || kind == "Binary" || kind == "Unary")
            return add("Expr", "op:" + node.value, std::move(children));
        if (kind == "Prefix")
            return add("Expr", "op:" + node.value + "v", std::move(children));
        if (kind == "Postfix")
            return add("Expr", "op:v" + node.value, std::move(children));
        if (kind == "For" || kind == "While" || kind == "DoWhile") {
            const char *loop = kind == "For" ? "for" : kind == "While" ? "while" : "do-while";
            return add("RepeatK statement", loop, std::move(children));
        }
        if (kind == "If")
            return add("IfK statement", "if", std::move(children));
        if (kind == "Return")
            return add("Return statement", "return", std::move(children));
        if (kind == "Break")
            return add("Break statement", "break");
        if (kind == "Continue")
            return add("Continue statement", "continue");
        if (kind == "Empty")
            return add("Empty statement");
        return add(kind, node.value, std::move(children));
    }

    void draw(std::ostream &out, NodeId id, std::string &indent, bool last) const {
        const auto &node = nodes[id];
        out << indent << (last ? "└─" : "├─") << node.label << ':' << id;
        if (!node.attribute.empty())
            out << "  " << node.attribute;
        out << '\n';

        const auto width = indent.size();
        indent += last ? "   " : "│  ";
        for (std::size_t i = 0; i < node.children.size(); ++i)
            draw(out, node.children[i], indent, i + 1 == node.children.size());
        indent.resize(width);
    }

  public:
    void print(std::ostream &out, const AstNode &root) {
        std::string indent;
        draw(out, visit(root), indent, true);
    }
};
} // namespace

void printTree(std::ostream &out, const AstNode &root) {
    DisplayTree{}.print(out, root);
}
