#pragma once

#include "IRGenerator/Quadruple.h"

namespace ConstantFolding {
// 将可确定结果的运算改写为赋值，将常量条件改写为跳转或空指令。
void simplify(Quadruple &quad);
bool mayTrap(const Quadruple &quad);
} // namespace ConstantFolding
