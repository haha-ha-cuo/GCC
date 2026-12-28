#include "AssemblyGenerator/AssemblyGenerator.h"

#include <algorithm>
#include <cctype>
#include <stdexcept>

namespace {
std::string symbolName(const Symbol &s) {
    return s.name + "#" + std::to_string(s.id);
}

// 隔离用户符号和运行库名字，例如用户定义的 printf 不会覆盖真正的 printf。
std::string functionName(std::string name) {
    const auto pos = name.find('#');
    if (pos == std::string::npos)
        return name;
    name[pos] = '_';
    return "fn_" + name;
}

// 字符串按字节输出，避免汇编器再次解释转义符。
std::string decodeString(const std::string &literal) {
    std::string bytes;
    for (std::size_t i = 1; i + 1 < literal.size(); ++i) {
        char c = literal[i];
        if (c != '\\') {
            bytes += c;
            continue;
        }
        c = literal[++i];
        const std::string escapes = "abfnrtv\\\"'?";
        const auto pos = escapes.find(c);
        if (pos != std::string::npos) {
            bytes += "\a\b\f\n\r\t\v\\\"'?"[pos];
        } else if (c == 'x' || (c >= '0' && c <= '7')) {
            const bool hex = c == 'x';
            unsigned value = 0, digits = 0;
            if (!hex)
                --i;
            while (i + 1 < literal.size()) {
                const unsigned char next = literal[i + 1];
                if (hex ? !std::isxdigit(next) : (digits == 3 || next < '0' || next > '7'))
                    break;
                const int digit = std::isdigit(next) ? next - '0' : std::tolower(next) - 'a' + 10;
                value = value * (hex ? 16 : 8) + digit;
                ++digits;
                ++i;
            }
            if (!digits)
                throw std::runtime_error("missing digits in hexadecimal escape");
            bytes += static_cast<char>(value);
        } else {
            throw std::runtime_error(std::string("unsupported string escape: \\") + c);
        }
    }
    return bytes;
}
} // namespace

std::string AssemblyGenerator::generate(const std::vector<Quadruple> &code) {
    out.str("");
    out.clear();
    globals.clear();
    strings.clear();
    out << ".intel_syntax noprefix\n.data\n";
    const Symbol *entry = nullptr;
    for (const auto &s : table.symbols()) {
        if (s.kind == SymbolKind::Function && s.name == "main")
            entry = &s;
        if (s.kind == SymbolKind::Variable && s.scopeId == 0) {
            const auto label = "global_" + std::to_string(s.id);
            globals[symbolName(s)] = {"[rip + " + label + "]", DataType::Int};
            out << label << ": .long 0\n";
        }
    }

    out << ".section .rdata,\"dr\"\n";
    for (const auto &q : code) {
        if (q.arg1.empty() || q.arg1[0] != '"' || strings.count(q.arg1))
            continue;
        const auto label = ".Lstr" + std::to_string(strings.size());
        strings.emplace(q.arg1, label);
        out << label << ": .byte ";
        for (unsigned char b : decodeString(q.arg1))
            out << static_cast<unsigned>(b) << ", ";
        out << "0\n";
    }

    out << ".text\n";
    std::vector<Quadruple> initializers, body;
    std::string current;
    for (const auto &q : code) {
        if (q.op == "func") {
            current = functionName(q.result);
        } else if (q.op == "end") {
            function(current, body);
            current.clear();
            body.clear();
        } else {
            (current.empty() ? initializers : body).push_back(q);
        }
    }

    // 运行库入口只执行一次全局初始化。用户递归调用 main 时直接进入用户函数。
    if (entry) {
        if (entry->parameterTypes.size() > 1) {
            throw std::runtime_error("main accepts at most one int parameter (argc)");
        }
        const bool argc = !entry->parameterTypes.empty();
        if (argc)
            body.push_back({"param", "int", "_", "argc#entry"});
        body.push_back({"call", "__main", "0", "_"});
        body.insert(body.end(), initializers.begin(), initializers.end());
        if (argc)
            body.push_back({"arg", "argc#entry", "1", "_"});
        const bool returnsInt = entry->type == DataType::Int;
        body.push_back({"call", symbolName(*entry), argc ? "1" : "0", returnsInt ? "tMain" : "_"});
        body.push_back({"return", returnsInt ? "tMain" : "0", "_", "_"});
        out << ".globl main\n";
        function("main", body);
    } else if (!initializers.empty()) {
        function("global_init", initializers);
    }
    return out.str();
}

void AssemblyGenerator::function(const std::string &name, const std::vector<Quadruple> &body) {
    slots = globals;
    exitLabel = ".Lexit_" + name;
    std::size_t localBytes = 0, callSlots = 4;
    auto reserve = [&](const std::string &value, DataType type) {
        if (slots.count(value))
            return;
        localBytes += 8;
        slots[value] = {"[rbp - " + std::to_string(localBytes) + "]", type};
    };
    // 每次调用独立分配变量和临时值。优化可能已经删掉没有初值的 decl。
    for (const auto &q : body) {
        if (q.op == "call") {
            callSlots = std::max(callSlots, static_cast<std::size_t>(std::stoul(q.arg2)));
        } else {
            for (const auto *arg : {&q.arg1, &q.arg2}) {
                if (!arg->empty() && arg->front() != '"' && arg->find('#') != std::string::npos) {
                    reserve(*arg, DataType::Int);
                }
            }
        }
        if (q.result == "_" || q.op == "label" || q.op == "jmp" || q.op == "jnz")
            continue;
        DataType type = DataType::Int;
        if (q.op == "addr")
            type = DataType::IntPointer;
        if (q.op == "cast" && q.arg2 == "double")
            type = DataType::Double;
        if (q.op == "=" || q.op == "neg" || q.op == "+" || q.op == "-" || q.op == "*" ||
            q.op == "/") {
            type = typeOf(q.arg1);
        }
        reserve(q.result, type);
    }

    // Windows x64 的调用者至少预留 32 字节，栈在 call 前保持 16 字节对齐。
    const auto frame = (localBytes + 8 * callSlots + 15) / 16 * 16;
    out << "\n"
        << name << ":\n.seh_proc " << name
        << "\n    push rbp\n    .seh_pushreg rbp\n    mov rbp, rsp\n";
    if (frame >= 4096) {
        out << "    mov eax, " << frame << "\n    call ___chkstk_ms\n    sub rsp, rax\n";
    } else {
        out << "    sub rsp, " << frame << '\n';
    }
    out << "    .seh_stackalloc " << frame << "\n    .seh_endprologue\n";

    static const char *regs[] = {"ecx", "edx", "r8d", "r9d"};
    std::size_t param = 0;
    std::vector<std::string> args;
    for (const auto &q : body) {
        out << "    # " << q << '\n';
        if (q.op == "param") {
            if (param < 4) {
                out << "    mov DWORD PTR " << address(q.result) << ", " << regs[param] << '\n';
            } else {
                out << "    mov eax, DWORD PTR [rbp + " << 16 + param * 8 << "]\n";
                store(q.result);
            }
            ++param;
        } else if (q.op == "arg") {
            args.push_back(q.arg1);
        } else if (q.op == "call") {
            if (args.size() != std::stoul(q.arg2))
                throw std::runtime_error("invalid argument count");
            arguments(args);
            args.clear();
            out << "    call " << functionName(q.arg1) << '\n';
            if (q.result != "_")
                store(q.result);
        } else {
            instruction(q);
        }
    }
    out << "    xor eax, eax\n"
        << exitLabel << ":\n    add rsp, " << frame << "\n    pop rbp\n    ret\n.seh_endproc\n";
}

void AssemblyGenerator::arguments(const std::vector<std::string> &args) {
    static const char *regs[] = {"rcx", "rdx", "r8", "r9"};
    for (std::size_t i = 0; i < args.size(); ++i) {
        const auto type = typeOf(args[i]);
        if (type == DataType::Int)
            loadInt(args[i], "eax");
        else
            loadWide(args[i]);
        if (i < 4) {
            out << "    mov " << regs[i] << ", rax\n";
            // printf 的浮点可变参数同时放进对应的通用寄存器和 XMM 寄存器。
            if (type == DataType::Double)
                out << "    movq xmm" << i << ", rax\n";
        } else {
            out << "    mov QWORD PTR [rsp + " << 8 * i << "], rax\n";
        }
    }
}
