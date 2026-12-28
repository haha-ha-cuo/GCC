#include "Optimizer/ConstantFolding.h"

#include <cerrno>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <iomanip>
#include <limits>
#include <optional>
#include <sstream>

namespace {
// int 按 32 位有符号整数处理。double 可以精确表示这一范围的所有整数。
struct Number {
    double value;
    bool real;
};

std::optional<Number> parse(const std::string &text) {
    if (text.empty() || text.find_first_of("-0123456789.") != 0) {
        return std::nullopt;
    }
    const bool hex = text.compare(0, 2, "0x") == 0 || text.compare(0, 2, "0X") == 0;
    const char *end = text.data() + text.size();
    if (hex || text.find_first_of(".eE") == std::string::npos) {
        std::int32_t value;
        const auto parsed = std::from_chars(text.data() + (hex ? 2 : 0), end, value, hex ? 16 : 10);
        if (parsed.ec == std::errc{} && parsed.ptr == end) {
            return Number{static_cast<double>(value), false};
        }
    } else {
        char *tail;
        errno = 0;
        const double value = std::strtod(text.c_str(), &tail);
        if (tail == end && errno == 0 && std::isfinite(value)) {
            return Number{value, true};
        }
    }
    return std::nullopt;
}

template <typename T> std::optional<std::string> integer(T value) {
    if (value < std::numeric_limits<std::int32_t>::min() ||
        value > std::numeric_limits<std::int32_t>::max()) {
        return std::nullopt;
    }
    return std::to_string(static_cast<std::int32_t>(value));
}

std::optional<std::string> floating(double value) {
    if (!std::isfinite(value)) {
        return std::nullopt;
    }
    std::ostringstream out;
    out << std::setprecision(std::numeric_limits<double>::max_digits10) << value;
    auto result = out.str();
    // 保留小数标记，后续除法和 printf 仍需区分 2.0 与 2。
    if (result.find_first_of(".eE") == std::string::npos) {
        result += ".0";
    }
    return result;
}

std::optional<std::string> evaluate(const std::string &op, Number a, Number b) {
    const double x = a.value, y = b.value;
    if (op == "==")
        return std::to_string(x == y);
    if (op == "!=")
        return std::to_string(x != y);
    if (op == "<")
        return std::to_string(x < y);
    if (op == "<=")
        return std::to_string(x <= y);
    if (op == ">")
        return std::to_string(x > y);
    if (op == ">=")
        return std::to_string(x >= y);
    if ((op == "/" || op == "%") && y == 0)
        return std::nullopt;
    if (a.real || b.real) {
        if (op == "+")
            return floating(x + y);
        if (op == "-")
            return floating(x - y);
        if (op == "*")
            return floating(x * y);
        if (op == "/")
            return floating(x / y);
        return std::nullopt;
    }
    // 用更宽的整数求值，结果溢出时保留原指令。
    const auto left = static_cast<std::int64_t>(x), right = static_cast<std::int64_t>(y);
    if (op == "+")
        return integer(left + right);
    if (op == "-")
        return integer(left - right);
    if (op == "*")
        return integer(left * right);
    if (op == "^")
        return integer(left ^ right);
    if (op == "&")
        return integer(left & right);
    if (left == std::numeric_limits<std::int32_t>::min() && right == -1)
        return std::nullopt;
    if (op == "/")
        return integer(left / right);
    if (op == "%")
        return integer(left % right);
    return std::nullopt;
}

// IR 生成器已显式插入数值转换。只用整数常量做恒等化简，避免改变浮点语义。
std::optional<std::string> identity(const Quadruple &q, const std::optional<Number> &a,
                                    const std::optional<Number> &b) {
    const auto &op = q.op;
    if (b && !b->real) {
        if (b->value == 0) {
            if (op == "+" || op == "-" || op == "^")
                return q.arg1;
            if (op == "*" || op == "&")
                return "0";
        }
        if (b->value == 1) {
            if (op == "*" || op == "/")
                return q.arg1;
            if (op == "%")
                return "0";
        }
    }
    if (a && !a->real) {
        if (a->value == 0) {
            if (op == "+" || op == "^")
                return q.arg2;
            if (op == "*" || op == "&")
                return "0";
        }
        if (a->value == 1 && op == "*")
            return q.arg2;
    }
    if (q.arg1 == q.arg2 && q.arg1.find('#') != std::string::npos) {
        if (op == "-" || op == "^")
            return "0";
        if (op == "&")
            return q.arg1;
    }
    return std::nullopt;
}
} // namespace

bool ConstantFolding::mayTrap(const Quadruple &q) {
    if (q.op != "/" && q.op != "%") {
        return false;
    }
    const auto divisor = parse(q.arg2);
    // INT_MIN / -1 和 INT_MIN % -1 也可能触发整数除法异常。
    return !divisor || divisor->value == 0 || (!divisor->real && divisor->value == -1);
}

void ConstantFolding::simplify(Quadruple &q) {
    const auto a = parse(q.arg1);
    std::optional<std::string> result;
    if (q.op == "jnz") {
        if (a) {
            q = {a->value != 0 ? "jmp" : "nop", "_", "_", q.result};
        }
        return;
    }
    if (q.op == "cast" && a) {
        result = q.arg2 == "int" ? integer(std::trunc(a->value)) : floating(a->value);
    } else if (q.op == "neg" && a) {
        result = a->real ? floating(-a->value) : integer(-a->value);
    } else if (q.op == "!" && a) {
        result = std::to_string(a->value == 0);
    } else if (q.arg2 != "_") {
        const auto b = parse(q.arg2);
        result = a && b ? evaluate(q.op, *a, *b) : identity(q, a, b);
    }
    if (result) {
        q = {"=", *result, "_", q.result};
    }
}
