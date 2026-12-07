// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "ScopeSnapshot.h"

#include <algorithm>

#include "slang/ast/ASTVisitor.h"
#include "slang/ast/Compilation.h"
#include "slang/ast/symbols/MemberSymbols.h"

namespace slang::serialization::detail {
namespace {
struct MutableScopeVisitor {
    ast::Symbol& owner;
    template<typename T>
    ast::Scope* visit(const T&) {
        if constexpr (std::is_base_of_v<ast::Scope, T>)
            return &owner.as<T>();
        else
            return nullptr;
    }
};
} // namespace

ast::Scope* ScopeSnapshotAccess::getScope(ast::Symbol& symbol) {
    MutableScopeVisitor visitor{symbol};
    return symbol.visit(visitor);
}

ScopeSnapshot::Names captureSymbolNames(const ast::SymbolMap& map) {
    ScopeSnapshot::Names result;
    result.reserve(map.size());
    for (auto [name, symbol] : map)
        result.emplace_back(name, symbol);
    std::ranges::sort(result, {}, &ScopeSnapshot::Names::value_type::first);
    return result;
}

bool validateSymbolNames(const ScopeSnapshot::Names& names) {
    std::string_view previous;
    bool first = true;
    for (auto& [name, symbol] : names) {
        if (!symbol || (!first && previous >= name))
            return false;
        first = false;
        previous = name;
    }
    return true;
}

void restoreSymbolNames(ast::Compilation& compilation, const ScopeSnapshot::Names& names,
                        ast::SymbolMap& map) {
    for (auto& [name, symbol] : names) {
        auto copy = compilation.copyFrom(std::span<const char>(name.data(), name.size()));
        map.emplace(std::string_view(copy.data(), copy.size()), symbol);
    }
}

ScopeSnapshot ScopeSnapshotAccess::capture(const ast::Scope& scope) {
    ScopeSnapshot result;
    for (auto member = scope.firstMember; member; member = member->nextInScope)
        result.members.push_back({member, uint32_t(member->getIndex())});
    result.names = captureSymbolNames(*scope.nameMap);
    if (scope.importData) {
        result.imports = ScopeSnapshot::Imports{};
        result.imports->directives = scope.importData->wildcardImports;
        result.imports->importedSymbols = captureSymbolNames(scope.importData->importedSymbols);
        result.imports->hasForceElaborated = scope.importData->hasForceElaborated;
    }
    result.needsElaboration = scope.needsElaboration;
    result.needsPrepass = scope.needsPrepass;
    result.isUncacheable = scope.isUncacheable;
    result.hasModportExports = scope.hasModportExports;
    return result;
}

nonstd::expected<void, std::string> ScopeSnapshotAccess::restore(ast::Scope& scope,
                                                                 const ScopeSnapshot& snapshot) {
    auto fail = [](std::string message) { return nonstd::make_unexpected(std::move(message)); };
    if (scope.compilation.isFrozen() || scope.firstMember || scope.lastMember ||
        !scope.nameMap->empty() || scope.importData)
        return fail("scope is not an empty mutable restore target");
    uint32_t previous = 0;
    flat_hash_set<const ast::Symbol*> members;
    for (auto member : snapshot.members) {
        if (!member.symbol || member.symbol->parentScope || member.symbol->nextInScope ||
            member.index < previous || !members.insert(member.symbol).second)
            return fail("invalid restored scope member order or ownership");
        previous = member.index;
    }
    if (!validateSymbolNames(snapshot.names))
        return fail("invalid restored scope name map");
    if (snapshot.imports) {
        if (!validateSymbolNames(snapshot.imports->importedSymbols))
            return fail("invalid restored scope imported names");
        for (auto symbol : snapshot.imports->directives) {
            if (!symbol || symbol->kind != ast::SymbolKind::WildcardImport)
                return fail("invalid restored wildcard import");
        }
    }
    auto nameMap = scope.compilation.allocSymbolMap();
    restoreSymbolNames(scope.compilation, snapshot.names, *nameMap);
    ast::Scope::WildcardImportData* imports = nullptr;
    if (snapshot.imports) {
        imports = scope.compilation.allocWildcardImportData();
        imports->wildcardImports = snapshot.imports->directives;
        restoreSymbolNames(scope.compilation, snapshot.imports->importedSymbols,
                           imports->importedSymbols);
        imports->hasForceElaborated = snapshot.imports->hasForceElaborated;
    }
    // Bypass normal insertion: it renumbers indices and performs semantic checks.
    const ast::Symbol* last = nullptr;
    for (auto member : snapshot.members) {
        member.symbol->parentScope = &scope;
        member.symbol->indexInScope = ast::SymbolIndex(member.index);
        if (last)
            last->nextInScope = member.symbol;
        last = member.symbol;
    }
    scope.firstMember = snapshot.members.empty() ? nullptr : snapshot.members.front().symbol;
    scope.lastMember = last;
    scope.nameMap = nameMap;
    scope.importData = imports;
    scope.needsElaboration = snapshot.needsElaboration;
    scope.needsPrepass = snapshot.needsPrepass;
    scope.isUncacheable = snapshot.isUncacheable;
    scope.hasModportExports = snapshot.hasModportExports;
    return {};
}

SymbolScopeSnapshot captureSymbolScope(const ast::Symbol& symbol) {
    return {symbol.getParentScope(), uint32_t(symbol.getIndex())};
}

nonstd::expected<void, std::string> restoreSymbolScopes(ast::Compilation& compilation,
                                                        std::span<const SymbolScopeRestore> fixups,
                                                        uint64_t maxEntries, uint64_t maxDepth) {
    if (compilation.isFrozen() || fixups.size() > maxEntries)
        return nonstd::make_unexpected("invalid symbol scope restore target or limit"s);
    maxEntries -= fixups.size();
    flat_hash_set<const ast::Symbol*> symbols;
    flat_hash_map<const ast::Scope*, const ast::Scope*> proposed;
    for (auto& fixup : fixups) {
        auto symbol = fixup.symbol;
        auto parent = fixup.state.parent;
        if (!symbol || !symbols.insert(symbol).second ||
            (parent && &parent->getCompilation() != &compilation))
            return nonstd::make_unexpected("invalid or foreign symbol scope attachment"s);
        if (auto existing = symbol->getParentScope()) {
            if (existing != parent || uint32_t(symbol->getIndex()) != fixup.state.index)
                return nonstd::make_unexpected(
                    "symbol scope attachment conflicts with restored state"s);
        }
        else if (symbol->getNextSibling())
            return nonstd::make_unexpected("unparented symbol has a sibling"s);
        if (auto scope = symbol->as_if<ast::Scope>()) {
            if (&scope->getCompilation() != &compilation)
                return nonstd::make_unexpected("foreign symbol scope owner"s);
            proposed.emplace(scope, parent);
        }
    }
    struct Visit {
        uint8_t state = 0;
        uint64_t depth = 0;
    };
    flat_hash_map<const ast::Scope*, Visit> visited;
    std::vector<const ast::Scope*> path;
    for (auto& fixup : fixups) {
        auto current = fixup.symbol->as_if<ast::Scope>();
        const ast::Scope* scope = current ? current : fixup.state.parent;
        uint64_t depth = 0;
        while (scope) {
            auto it = visited.find(scope);
            if (it == visited.end()) {
                if (!maxEntries)
                    return nonstd::make_unexpected("symbol scope ancestor limit exceeded"s);
                maxEntries--;
                it = visited.emplace(scope, Visit{}).first;
            }
            if (it->second.state == 2) {
                depth = it->second.depth;
                break;
            }
            if (it->second.state == 1)
                return nonstd::make_unexpected("cycle in symbol scope attachments"s);
            if (path.size() >= maxDepth || &scope->getCompilation() != &compilation)
                return nonstd::make_unexpected("foreign or excessive symbol scope ancestry"s);
            it->second.state = 1;
            path.push_back(scope);
            auto parent = proposed.find(scope);
            scope = parent == proposed.end() ? scope->asSymbol().getParentScope() : parent->second;
        }
        for (auto it = path.rbegin(); it != path.rend(); ++it) {
            if (depth >= maxDepth)
                return nonstd::make_unexpected("symbol scope depth limit exceeded"s);
            auto& visit = visited.find(*it)->second;
            visit.depth = ++depth;
            visit.state = 2;
        }
        path.clear();
    }
    for (auto& fixup : fixups) {
        if (fixup.state.parent)
            fixup.symbol->setParent(*fixup.state.parent, ast::SymbolIndex(fixup.state.index));
        else
            fixup.symbol->setIndex(ast::SymbolIndex(fixup.state.index));
    }
    return {};
}

} // namespace slang::serialization::detail
