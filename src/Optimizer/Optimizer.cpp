#include "Optimizer/Optimizer.h"
#include "Optimizer/ConstantFolding.h"

#include <deque>
#include <optional>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace {
using Code = std::vector<Quadruple>;
using Names = std::unordered_set<std::string>;
using Facts = std::unordered_map<std::string, std::string>;

struct Block {
    std::size_t begin, end;
    std::vector<std::size_t> successors;
};

bool isJump(const Quadruple &q) {
    return q.op == "jmp" || q.op == "jnz";
}

bool isVariable(const std::string &s) {
    return !s.empty() && s.front() != '"' && s.find('#') != std::string::npos;
}

bool isValueName(const std::string &s) {
    return isVariable(s) || (s.size() > 1 && s[0] == 't' && s[1] >= '0' && s[1] <= '9');
}

// 每个函数和函数外的初始化代码分别分析，不把一个函数的出口连到另一个入口。
std::vector<Block> buildBlocks(const Code &code) {
    std::vector<Block> blocks;
    std::unordered_map<std::string, std::size_t> labels;
    for (std::size_t i = 0; i < code.size(); ++i) {
        const auto &q = code[i];
        if (i == 0 || q.op == "func" || q.op == "end" || q.op == "label" || isJump(code[i - 1]) ||
            code[i - 1].op == "return") {
            blocks.push_back({i, i, {}});
        }
        if (q.op == "label") {
            labels[q.result] = blocks.size() - 1;
        }
        blocks.back().end = i + 1;
    }
    for (std::size_t i = 0; i < blocks.size(); ++i) {
        auto &block = blocks[i];
        const auto &last = code[block.end - 1];
        if (isJump(last)) {
            block.successors.push_back(labels.at(last.result));
        }
        if (last.op != "jmp" && last.op != "return" && block.end < code.size() &&
            code[block.end].op != "func" && code[block.end].op != "end") {
            block.successors.push_back(i + 1);
        }
    }
    return blocks;
}

// 仅替换读操作数。取地址需要原变量，调用名称、参数序号和标签都不是值。
void transfer(Quadruple &q, Facts &facts, const Names &exposed) {
    if (q.op == "call") {
        // 调用可能写全局变量，scanf 也可能通过指针写局部变量。
        for (auto it = facts.begin(); it != facts.end();) {
            if (exposed.count(it->first) || exposed.count(it->second)) {
                it = facts.erase(it);
            } else {
                ++it;
            }
        }
    } else if (q.op != "addr") {
        for (auto *operand : {&q.arg1, &q.arg2}) {
            const auto it = facts.find(*operand);
            if (it != facts.end()) {
                *operand = it->second;
            }
        }
        if (q.op == "jnz" || (isValueName(q.result) && q.op != "=")) {
            ConstantFolding::simplify(q);
        }
    }

    if (!isValueName(q.result))
        return;
    if (q.op == "=" && q.arg1 == q.result) {
        q.op = "nop";
        return;
    }
    facts.erase(q.result);
    if (isVariable(q.result)) {
        // 已保存的临时值不能随着原变量的下一次赋值而改变。
        for (auto it = facts.begin(); it != facts.end();) {
            if (it->second == q.result) {
                it = facts.erase(it);
            } else {
                ++it;
            }
        }
    }
    // 除常量外，也可以传播化简得到的临时副本，例如 t2 = t1 + 0。
    if (q.op == "=" && (!isValueName(q.arg1) || !isVariable(q.result))) {
        facts[q.result] = q.arg1;
    }
}

// 首次到达时复制事实。汇合时只保留所有已知入口路径上完全相同的值。
bool merge(std::optional<Facts> &entry, const Facts &incoming) {
    if (!entry) {
        entry = incoming;
        return true;
    }
    const auto size = entry->size();
    for (auto it = entry->begin(); it != entry->end();) {
        const auto other = incoming.find(it->first);
        if (other == incoming.end() || other->second != it->second) {
            it = entry->erase(it);
        } else {
            ++it;
        }
    }
    return entry->size() != size;
}

Code propagate(const Code &code, const Names &exposed) {
    const auto blocks = buildBlocks(code);
    std::vector<std::optional<Facts>> entries(blocks.size());
    std::deque<std::size_t> pending;
    for (std::size_t i = 0; i < blocks.size(); ++i) {
        const auto &op = code[blocks[i].begin].op;
        if (i == 0 || op == "func" || op == "end") {
            entries[i].emplace();
            pending.push_back(i);
        }
    }
    // 先在副本上求解。循环回边可能推翻第一次到达时的常量，不能提前改写原指令。
    while (!pending.empty()) {
        const auto index = pending.front();
        pending.pop_front();
        const auto &block = blocks[index];
        auto facts = *entries[index];
        for (auto i = block.begin; i < block.end; ++i) {
            auto q = code[i];
            transfer(q, facts, exposed);
        }
        for (auto next : block.successors) {
            if (merge(entries[next], facts))
                pending.push_back(next);
        }
    }

    Code result;
    for (std::size_t i = 0; i < blocks.size(); ++i) {
        if (!entries[i])
            continue; // 无可达前驱
        for (auto j = blocks[i].begin; j < blocks[i].end; ++j) {
            auto q = code[j];
            transfer(q, *entries[i], exposed);
            if (q.op != "nop")
                result.push_back(std::move(q));
        }
    }
    return result;
}

// 分支内的指令被删完后，合并连续标签并绕过只含前向跳转的空块。
void simplifyJumps(Code &code) {
    std::unordered_map<std::string, std::string> targets;
    for (auto i = code.size(); i-- > 0;) {
        const auto &q = code[i];
        if (q.op != "label")
            continue;
        auto target = q.result;
        if (i + 1 < code.size() && (code[i + 1].op == "label" || code[i + 1].op == "jmp")) {
            const auto next = targets.find(code[i + 1].result);
            if (next != targets.end())
                target = next->second;
        }
        targets[q.result] = target;
    }
    for (auto &q : code) {
        if (isJump(q))
            q.result = targets.at(q.result);
    }
}

// 反向检查结果是否会被读取。调用本身、实参、全局写入和可能出错的除法都需保留。
bool needed(const Quadruple &q, Names &live, const Names &globals) {
    if (q.op == "func" || q.op == "end")
        return true;
    if (isValueName(q.result)) {
        const bool used = live.erase(q.result) != 0;
        if (!used && !globals.count(q.result) && q.op != "param" && !ConstantFolding::mayTrap(q)) {
            return false;
        }
    }
    if (q.op != "call" && isValueName(q.arg1))
        live.insert(q.arg1);
    if (isValueName(q.arg2))
        live.insert(q.arg2);
    return true;
}

Code removeDeadCode(Code code, const Names &globals) {
    simplifyJumps(code);
    const auto blocks = buildBlocks(code);
    std::vector<Names> in(blocks.size());
    std::vector<bool> keep(code.size());
    bool changed;
    do {
        changed = false;
        for (auto i = blocks.size(); i-- > 0;) {
            const auto &block = blocks[i];
            Names live;
            for (auto next : block.successors) {
                live.insert(in[next].begin(), in[next].end());
            }
            for (auto j = block.end; j-- > block.begin;) {
                keep[j] = needed(code[j], live, globals);
            }
            if (in[i] != live) {
                in[i] = std::move(live);
                changed = true;
            }
        }
    } while (changed);

    // 跳到紧随其后的标签等价于顺序执行，此时标签也可能不再被引用。
    Names targets;
    for (std::size_t i = 0; i < code.size(); ++i) {
        if (!isJump(code[i]))
            continue;
        if (i + 1 < code.size() && code[i + 1].result == code[i].result &&
            (code[i + 1].op == "label" || code[i + 1].op == "jmp")) {
            keep[i] = false;
        } else {
            targets.insert(code[i].result);
        }
    }
    Code result;
    for (std::size_t i = 0; i < code.size(); ++i) {
        if (!keep[i] && code[i].op == "call") {
            // 返回值无人使用仍需调用函数，因为它可能有副作用。
            result.push_back({"call", code[i].arg1, code[i].arg2, "_"});
        } else if (keep[i] && (code[i].op != "label" || targets.count(code[i].result))) {
            result.push_back(code[i]);
        }
    }
    return result;
}
} // namespace

std::vector<Quadruple> Optimizer::optimize(const Code &input) const {
    Names globals;
    for (const auto &symbol : table.symbols()) {
        if (symbol.scopeId == 0 && symbol.kind == SymbolKind::Variable) {
            globals.insert(symbol.name + "#" + std::to_string(symbol.id));
        }
    }
    Names exposed = globals;
    for (const auto &q : input) {
        if (q.op == "addr")
            exposed.insert(q.arg1);
    }

    Code code = input;
    // 折叠条件后会出现不可达块，删除后还可能发现新的常量。
    for (;;) {
        auto next = removeDeadCode(propagate(code, exposed), globals);
        if (next == code)
            return next;
        code = std::move(next);
    }
}
