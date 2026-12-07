// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "DefinitionRegistrySnapshot.h"

#include "slang/syntax/AllSyntax.h"

namespace slang::serialization::detail {

nonstd::expected<DefinitionRegistrySnapshot, std::string> DefinitionRegistrySnapshotAccess::capture(
    const ast::Compilation& compilation) {
    if (compilation.finalized || compilation.finalizing)
        return nonstd::make_unexpected("finalized definition registry is outside RegisteredUnit"s);
    DefinitionRegistrySnapshot result;
    for (auto& definition : compilation.definitionMemory) {
        if (definition->getInstanceCount())
            return nonstd::make_unexpected("instantiated definition is outside RegisteredUnit"s);
        result.ownedDefinitions.push_back(definition.get());
    }
    auto savedScope = [&](const ast::Scope* scope) {
        return scope == compilation.root.get() ? nullptr : scope;
    };
    for (auto& [key, value] : compilation.definitionMap) {
        auto [name, scope] = key;
        result.names.push_back({std::string(name), savedScope(scope), value.first, value.second});
    }
    for (auto& [syntax, scopes] : compilation.definitionFromSyntax) {
        for (auto& [scope, definition] : scopes)
            result.syntax.push_back({syntax, savedScope(scope), definition});
    }
    return result;
}

nonstd::expected<void, std::string> DefinitionRegistrySnapshotAccess::restore(
    ast::Compilation& compilation, const DefinitionRegistrySnapshot& snapshot,
    std::vector<std::unique_ptr<ast::DefinitionSymbol>>& definitions) {
    auto fail = [](std::string message) { return nonstd::make_unexpected(std::move(message)); };
    if (compilation.isFrozen() || compilation.finalized || compilation.finalizing ||
        !compilation.definitionMemory.empty() || !compilation.definitionMap.empty() ||
        !compilation.definitionFromSyntax.empty())
        return fail("definition registry restore requires an empty mutable destination");
    if (snapshot.ownedDefinitions.size() != definitions.size())
        return fail("definition ownership count mismatch");

    flat_hash_set<const ast::DefinitionSymbol*> owned;
    for (size_t i = 0; i < definitions.size(); i++) {
        auto def = definitions[i].get();
        if (!def || snapshot.ownedDefinitions[i] != def || !owned.emplace(def).second ||
            !def->getParentScope() || &def->getParentScope()->getCompilation() != &compilation ||
            def->getInstanceCount())
            return fail("invalid definition ownership edge");
    }
    auto resolveScope = [&](const ast::Scope* scope) -> const ast::Scope* {
        return scope ? scope : compilation.root.get();
    };
    auto validScope = [&](const ast::Scope* scope) {
        return !scope || (&scope->getCompilation() == &compilation &&
                          scope->asSymbol().kind != ast::SymbolKind::CompilationUnit);
    };
    decltype(compilation.definitionMap) names;
    for (auto& entry : snapshot.names) {
        if (entry.name.empty() || !validScope(entry.scope))
            return fail("invalid definition name index scope");
        flat_hash_set<const ast::Symbol*> seen;
        for (auto symbol : entry.definitions) {
            if (!symbol || symbol->name != entry.name || !seen.emplace(symbol).second)
                return fail("invalid definition name index edge");
            if (symbol->kind == ast::SymbolKind::Definition) {
                if (!owned.contains(&symbol->as<ast::DefinitionSymbol>()))
                    return fail("unowned definition in name index");
            }
            else if (symbol->kind != ast::SymbolKind::Primitive)
                return fail("invalid symbol kind in definition index");
            auto parent = symbol->getParentScope();
            if (!parent || &parent->getCompilation() != &compilation)
                return fail("foreign definition parent");
            auto target = parent->asSymbol().kind == ast::SymbolKind::CompilationUnit
                              ? compilation.root.get()
                              : parent;
            if (target != resolveScope(entry.scope))
                return fail("definition name index parent mismatch");
        }
        if (!entry.scope && entry.definitions.empty() && !entry.hasNestedDefinition)
            return fail("empty definition index without nested definitions");
        if (entry.scope && (entry.definitions.size() != 1 || !entry.hasNestedDefinition))
            return fail("invalid nested definition index");
        // Temporary keys borrow snapshot strings until validation has completed.
        if (!names
                 .emplace(std::tuple{std::string_view(entry.name), resolveScope(entry.scope)},
                          std::pair{entry.definitions, entry.hasNestedDefinition})
                 .second)
            return fail("duplicate definition name index");
    }
    decltype(compilation.definitionFromSyntax) syntax;
    for (auto& entry : snapshot.syntax) {
        if (!entry.syntax || !validScope(entry.scope) || !owned.contains(entry.definition) ||
            entry.definition->getSyntax() != entry.syntax)
            return fail("invalid definition syntax index edge");
        auto parent = entry.definition->getParentScope();
        auto target = parent->asSymbol().kind == ast::SymbolKind::CompilationUnit
                          ? compilation.root.get()
                          : parent;
        if (target != resolveScope(entry.scope) ||
            !syntax[entry.syntax].emplace(target, entry.definition).second)
            return fail("invalid or duplicate definition syntax index scope");
    }

    decltype(compilation.definitionMap) ownedNames;
    for (auto& [key, value] : names) {
        auto [name, scope] = key;
        auto chars = compilation.copyFrom(std::span<const char>(name.data(), name.size()));
        ownedNames.emplace(std::tuple{std::string_view(chars.data(), chars.size()), scope},
                           std::move(value));
    }
    compilation.definitionMap = std::move(ownedNames);
    compilation.definitionFromSyntax = std::move(syntax);
    compilation.definitionMemory = std::move(definitions);
    return {};
}

} // namespace slang::serialization::detail
