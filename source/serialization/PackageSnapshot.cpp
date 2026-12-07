// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "PackageSnapshot.h"

#include "TimeScaleIO.h"

#include "slang/ast/types/NetType.h"
#include "slang/syntax/AllSyntax.h"

namespace slang::serialization::detail {
namespace {
bool take(uint64_t& budget, size_t count) {
    if (count > budget)
        return false;
    budget -= count;
    return true;
}

bool validTargets(const ast::Compilation& compilation, const ScopeSnapshot::Names& names,
                  bool packagesOnly) {
    if (!validateSymbolNames(names))
        return false;
    for (auto& [name, symbol] : names) {
        if (packagesOnly && symbol->kind != ast::SymbolKind::Package)
            return false;
        if (auto parent = symbol->getParentScope();
            parent && &parent->getCompilation() != &compilation)
            return false;
        if (auto scope = symbol->as_if<ast::Scope>();
            scope && &scope->getCompilation() != &compilation)
            return false;
    }
    return true;
}
} // namespace

nonstd::expected<PackageSnapshot, std::string> PackageSnapshotAccess::capture(
    const ast::Compilation& compilation, const ast::PackageSymbol& package, uint64_t maxEntries,
    uint64_t maxTextBytes) {
    if (&package.getCompilation() != &compilation || !take(maxTextBytes, package.name.size()) ||
        !take(maxEntries, compilation.getAttributes(package).size()))
        return nonstd::make_unexpected("package capture context or limit exceeded"s);
    auto data = package.exportData;
    if (data) {
        if (!take(maxEntries, data->decls.size()))
            return nonstd::make_unexpected("package export declaration limit exceeded"s);
        for (auto map : {data->explicitExportSyms, data->wildcardExportPackages}) {
            if (map) {
                if (!take(maxEntries, map->size()))
                    return nonstd::make_unexpected("package export map limit exceeded"s);
                for (auto& [name, symbol] : *map)
                    if (!take(maxTextBytes, name.size()))
                        return nonstd::make_unexpected("package export text limit exceeded"s);
            }
        }
    }
    PackageSnapshot result;
    result.common = SymbolSnapshotAccess::capture(compilation, package);
    result.defaultNetType = &package.defaultNetType;
    result.timeScale = package.timeScale;
    result.defaultLifetime = package.defaultLifetime;
    result.hasExportAll = package.hasExportAll;
    result.usesTimeScale = package.usesTimeScale;
    if (data) {
        result.exports.emplace();
        result.exports->declarations.assign(data->decls.begin(), data->decls.end());
        result.exports->resolved = data->resolved;
        if (data->explicitExportSyms)
            result.exports->explicitSymbols = captureSymbolNames(*data->explicitExportSyms);
        if (data->wildcardExportPackages)
            result.exports->wildcardPackages = captureSymbolNames(*data->wildcardExportPackages);
    }
    return result;
}

nonstd::expected<void, std::string> PackageSnapshotAccess::restore(ast::Compilation& compilation,
                                                                   ast::PackageSymbol& package,
                                                                   const PackageSnapshot& snapshot,
                                                                   uint64_t maxEntries,
                                                                   uint64_t maxTextBytes) {
    if (compilation.isFrozen() || snapshot.common.kind != ast::SymbolKind::Package ||
        (snapshot.common.syntax &&
         snapshot.common.syntax->kind != syntax::SyntaxKind::PackageDeclaration) ||
        !snapshot.defaultNetType || !validTimeScale(snapshot.timeScale) ||
        (snapshot.defaultLifetime != ast::VariableLifetime::Automatic &&
         snapshot.defaultLifetime != ast::VariableLifetime::Static) ||
        !take(maxEntries, snapshot.common.attributes.size()) ||
        !take(maxTextBytes, snapshot.common.name.size()))
        return nonstd::make_unexpected("invalid package restore state or limit"s);
    if (auto parent = snapshot.defaultNetType->getParentScope();
        parent && &parent->getCompilation() != &compilation)
        return nonstd::make_unexpected("foreign package default net type"s);
    if (snapshot.exports) {
        auto& data = *snapshot.exports;
        if (data.declarations.empty() || !take(maxEntries, data.declarations.size()))
            return nonstd::make_unexpected("invalid package export declarations"s);
        bool explicitExports = false, wildcardExports = false;
        for (auto declaration : data.declarations) {
            if (!declaration)
                return nonstd::make_unexpected("missing package export syntax"s);
            if (declaration->item.kind == parsing::TokenKind::Star)
                wildcardExports = true;
            else
                explicitExports = true;
        }
        if (explicitExports != data.explicitSymbols.has_value() ||
            wildcardExports != data.wildcardPackages.has_value())
            return nonstd::make_unexpected(
                "package export map presence disagrees with declarations"s);
        for (auto map : {&data.explicitSymbols, &data.wildcardPackages}) {
            if (*map) {
                auto& names = **map;
                if ((!data.resolved && !names.empty()) || !take(maxEntries, names.size()) ||
                    !validTargets(compilation, names, map == &data.wildcardPackages))
                    return nonstd::make_unexpected("invalid package export map"s);
                for (auto& [name, symbol] : names)
                    if (!take(maxTextBytes, name.size()))
                        return nonstd::make_unexpected("package export text limit exceeded"s);
            }
        }
    }
    if (&package.getCompilation() != &compilation ||
        &package.defaultNetType != snapshot.defaultNetType || package.getParentScope() ||
        package.getFirstMember() || package.exportData || package.timeScale ||
        package.hasExportAll || package.usesTimeScale)
        return nonstd::make_unexpected("occupied or incompatible package restore target"s);
    auto common = SymbolSnapshotAccess::restore(compilation, package, snapshot.common);
    if (!common)
        return nonstd::make_unexpected(common.error());
    package.timeScale = snapshot.timeScale;
    package.defaultLifetime = snapshot.defaultLifetime;
    package.hasExportAll = snapshot.hasExportAll;
    package.usesTimeScale = snapshot.usesTimeScale;
    if (snapshot.exports) {
        auto& saved = *snapshot.exports;
        auto data = compilation.emplace<ast::PackageSymbol::ExportData>();
        data->decls = compilation.copyFrom(
            std::span<const syntax::PackageImportItemSyntax* const>(saved.declarations));
        data->resolved = saved.resolved;
        auto restoreMap = [&](const std::optional<ScopeSnapshot::Names>& names) {
            ast::SymbolMap* map = nullptr;
            if (names) {
                map = compilation.allocSymbolMap();
                restoreSymbolNames(compilation, *names, *map);
            }
            return map;
        };
        data->explicitExportSyms = restoreMap(saved.explicitSymbols);
        data->wildcardExportPackages = restoreMap(saved.wildcardPackages);
        package.exportData = data;
    }
    return {};
}

nonstd::expected<ast::PackageSymbol*, std::string> PackageSnapshotAccess::restore(
    ast::Compilation& compilation, const PackageSnapshot& snapshot, uint64_t maxEntries,
    uint64_t maxTextBytes) {
    if (compilation.isFrozen() || !snapshot.defaultNetType)
        return nonstd::make_unexpected("invalid package allocation state"s);
    auto package = compilation.emplace<ast::PackageSymbol>(compilation, "", SourceLocation{},
                                                           *snapshot.defaultNetType,
                                                           ast::VariableLifetime::Static);
    auto result = restore(compilation, *package, snapshot, maxEntries, maxTextBytes);
    if (!result)
        return nonstd::make_unexpected(result.error());
    return package;
}

} // namespace slang::serialization::detail
