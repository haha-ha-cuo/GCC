#include "SemanticAnalyzer/SymbolTable.h"

#include <algorithm>
#include <iomanip>
#include <ostream>
#include <utility>

void SymbolTable::enterScope(const std::string &name) {
    scopes.push_back({scopeNames.size(), {}});
    scopeNames.push_back(name);
}

void SymbolTable::exitScope() {
    if (scopes.size() > 1) {
        scopes.pop_back();
    }
}

const Symbol *SymbolTable::insert(const std::string &name, DataType type, SymbolKind kind, int line,
                                  std::vector<DataType> parameterTypes) {
    auto &scope = scopes.back();
    const auto id = entries.size();
    if (!scope.names.emplace(name, id).second) {
        return nullptr;
    }
    entries.push_back({id, name, type, kind, scope.id, line, std::move(parameterTypes)});
    return &entries.back();
}

const Symbol *SymbolTable::lookupCurrent(const std::string &name) const {
    const auto &names = scopes.back().names;
    const auto it = names.find(name);
    return it == names.end() ? nullptr : &entries[it->second];
}

const Symbol *SymbolTable::lookup(const std::string &name) const {
    for (auto scope = scopes.rbegin(); scope != scopes.rend(); ++scope) {
        const auto it = scope->names.find(name);
        if (it != scope->names.end()) {
            return &entries[it->second];
        }
    }
    return nullptr;
}

static const char *kindName(SymbolKind kind) {
    switch (kind) {
        case SymbolKind::Function:
            return "function";
        case SymbolKind::Parameter:
            return "parameter";
        case SymbolKind::Variable:
            return "variable";
    }
    return "unknown";
}

void SymbolTable::print(std::ostream &out) const {
    std::size_t nameWidth = 4;
    for (const auto &symbol : entries) {
        nameWidth = std::max(nameWidth, symbol.name.size());
    }
    const auto flags = out.flags();
    out << std::left << std::setw(6) << "ID" << std::setw(nameWidth + 2) << "Name" << std::setw(8)
        << "Type" << std::setw(12) << "Kind" << std::setw(8) << "Line" << "Scope\n";
    for (const auto &symbol : entries) {
        out << std::setw(6) << symbol.id << std::setw(nameWidth + 2) << symbol.name << std::setw(8)
            << typeName(symbol.type) << std::setw(12) << kindName(symbol.kind) << std::setw(8)
            << symbol.line << symbol.scopeId << ':' << scopeNames[symbol.scopeId] << '\n';
    }
    out.flags(flags);
}
