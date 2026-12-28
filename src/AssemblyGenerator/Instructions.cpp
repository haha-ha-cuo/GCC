#include "AssemblyGenerator/AssemblyGenerator.h"

#include <cstdint>
#include <cstring>
#include <stdexcept>

DataType AssemblyGenerator::typeOf(const std::string &value) const {
    const auto slot = slots.find(value);
    if (slot != slots.end())
        return slot->second.type;
    if (value.front() == '"')
        return DataType::String;
    if (value.compare(0, 2, "0x") == 0 || value.compare(0, 2, "0X") == 0)
        return DataType::Int;
    return value.find_first_of(".eE") != std::string::npos ? DataType::Double : DataType::Int;
}

const std::string &AssemblyGenerator::address(const std::string &value) const {
    const auto it = slots.find(value);
    if (it == slots.end())
        throw std::runtime_error("missing storage for " + value);
    return it->second.address;
}

void AssemblyGenerator::loadInt(const std::string &value, const std::string &reg) {
    out << "    mov " << reg << ", ";
    if (slots.count(value)) {
        out << "DWORD PTR " << address(value);
    } else {
        const bool hex = value.compare(0, 2, "0x") == 0 || value.compare(0, 2, "0X") == 0;
        auto number = std::stoll(value, nullptr, hex ? 16 : 10);
        if (number > UINT32_MAX || number < INT32_MIN) {
            throw std::runtime_error("integer literal outside 32-bit range: " + value);
        }
        if (number > INT32_MAX)
            number -= 1LL << 32;
        out << number;
    }
    out << '\n';
}

// 指针和 double 的原始 64 位数据都经 RAX 传递。
void AssemblyGenerator::loadWide(const std::string &value) {
    if (slots.count(value)) {
        out << "    mov rax, QWORD PTR " << address(value) << '\n';
    } else if (value.front() == '"') {
        out << "    lea rax, [rip + " << strings.at(value) << "]\n";
    } else {
        const double number = std::stod(value);
        std::uint64_t bits;
        std::memcpy(&bits, &number, sizeof(bits));
        out << "    mov rax, 0x" << std::hex << bits << std::dec << '\n';
    }
}

void AssemblyGenerator::loadDouble(const std::string &value, const std::string &reg) {
    loadWide(value);
    out << "    movq " << reg << ", rax\n";
}

void AssemblyGenerator::store(const std::string &result) {
    if (typeOf(result) == DataType::Double) {
        out << "    movsd QWORD PTR " << address(result) << ", xmm0\n";
    } else if (typeOf(result) == DataType::IntPointer) {
        out << "    mov QWORD PTR " << address(result) << ", rax\n";
    } else {
        out << "    mov DWORD PTR " << address(result) << ", eax\n";
    }
}

void AssemblyGenerator::compare(const std::string &op, bool real) {
    static const std::unordered_map<std::string, std::string> signedCodes = {
        {"==", "e"}, {"!=", "ne"}, {"<", "l"}, {"<=", "le"}, {">", "g"}, {">=", "ge"}};
    static const std::unordered_map<std::string, std::string> floatCodes = {
        {"==", "e"}, {"!=", "ne"}, {"<", "b"}, {"<=", "be"}, {">", "a"}, {">=", "ae"}};
    out << (real ? "    ucomisd xmm0, xmm1\n" : "    cmp eax, r10d\n");
    out << "    set" << (real ? floatCodes : signedCodes).at(op) << " al\n";
    // 无序比较（NaN）只有 != 为真。
    if (real && op == "!=") {
        out << "    setp r10b\n    or al, r10b\n";
    } else if (real && (op == "==" || op == "<" || op == "<=")) {
        out << "    setnp r10b\n    and al, r10b\n";
    }
    out << "    movzx eax, al\n";
}

void AssemblyGenerator::instruction(const Quadruple &q) {
    const auto &op = q.op;
    const auto &a = q.arg1;
    const auto &b = q.arg2;
    const auto &dst = q.result;
    if (op == "decl")
        return;
    if (op == "label") {
        out << ".L" << dst << ":\n";
        return;
    }
    if (op == "jmp") {
        out << "    jmp .L" << dst << '\n';
        return;
    }
    if (op == "return") {
        loadInt(a == "_" ? "0" : a, "eax");
        out << "    jmp " << exitLabel << '\n';
        return;
    }
    const bool real = typeOf(a) == DataType::Double;
    if (op == "jnz") {
        if (real) {
            loadDouble(a, "xmm0");
            out << "    xorpd xmm1, xmm1\n    ucomisd xmm0, xmm1\n    jp .L" << dst << '\n';
        } else {
            loadInt(a, "eax");
            out << "    test eax, eax\n";
        }
        out << "    jne .L" << dst << '\n';
        return;
    }
    if (op == "addr") {
        out << "    lea rax, " << address(a) << '\n';
    } else if (op == "cast") {
        if (b == "int") {
            loadDouble(a, "xmm0");
            out << "    cvttsd2si eax, xmm0\n";
        } else {
            loadInt(a, "eax");
            out << "    cvtsi2sd xmm0, eax\n";
        }
    } else if (op == "=") {
        if (real)
            loadDouble(a, "xmm0");
        else
            loadInt(a, "eax");
    } else if (op == "neg") {
        if (real) {
            loadWide(a);
            out << "    btc rax, 63\n    movq xmm0, rax\n";
        } else {
            loadInt(a, "eax");
            out << "    neg eax\n";
        }
    } else if (real) {
        loadDouble(a, "xmm0");
        if (op == "!")
            out << "    xorpd xmm1, xmm1\n";
        else
            loadDouble(b, "xmm1");
        if (op == "+")
            out << "    addsd xmm0, xmm1\n";
        else if (op == "-")
            out << "    subsd xmm0, xmm1\n";
        else if (op == "*")
            out << "    mulsd xmm0, xmm1\n";
        else if (op == "/")
            out << "    divsd xmm0, xmm1\n";
        else
            compare(op == "!" ? "==" : op, true);
    } else {
        loadInt(a, "eax");
        loadInt(op == "!" ? "0" : b, "r10d");
        if (op == "+")
            out << "    add eax, r10d\n";
        else if (op == "-")
            out << "    sub eax, r10d\n";
        else if (op == "*")
            out << "    imul eax, r10d\n";
        else if (op == "&")
            out << "    and eax, r10d\n";
        else if (op == "^")
            out << "    xor eax, r10d\n";
        else if (op == "/" || op == "%") {
            out << "    cdq\n    idiv r10d\n";
            if (op == "%")
                out << "    mov eax, edx\n";
        } else
            compare(op == "!" ? "==" : op, false);
    }
    store(dst);
}
