#pragma once

#include "IRGenerator/Quadruple.h"
#include "SemanticAnalyzer/SymbolTable.h"

#include <vector>

class Optimizer {
  public:
    explicit Optimizer(const SymbolTable &symbols) : table(symbols) {}

    // 保留原始四元式，便于对照优化前后的结果。
    std::vector<Quadruple> optimize(const std::vector<Quadruple> &input) const;

  private:
    const SymbolTable &table;
};
