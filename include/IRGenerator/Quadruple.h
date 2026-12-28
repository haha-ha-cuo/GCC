#pragma once

#include <iosfwd>
#include <string>

struct Quadruple {
    std::string op;
    std::string arg1;
    std::string arg2;
    std::string result;

    bool operator==(const Quadruple &other) const {
        return op == other.op && arg1 == other.arg1 && arg2 == other.arg2 && result == other.result;
    }
};

std::ostream &operator<<(std::ostream &out, const Quadruple &quad);
