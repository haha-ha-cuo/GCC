#include "IRGenerator/Quadruple.h"

#include <ostream>

std::ostream &operator<<(std::ostream &out, const Quadruple &quad) {
    return out << '(' << quad.op << ", " << quad.arg1 << ", " << quad.arg2 << ", " << quad.result
               << ')';
}
