#pragma once

#include <iosfwd>
#include <string>

struct Quadruple {
    std::string op;
    std::string arg1;
    std::string arg2;
    std::string result;
};

std::ostream &operator<<(std::ostream &out, const Quadruple &quad);
