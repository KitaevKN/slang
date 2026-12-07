// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "ScopeSnapshot.h"
#include "SymbolSnapshot.h"

#include "slang/ast/symbols/CompilationUnitSymbols.h"

namespace slang::serialization::detail {

struct PackageSnapshot {
    SymbolSnapshot common;
    const ast::NetType* defaultNetType = nullptr;
    std::optional<TimeScale> timeScale;
    ast::VariableLifetime defaultLifetime = ast::VariableLifetime::Static;
    bool hasExportAll = false;
    bool usesTimeScale = false;
    struct Exports {
        std::vector<const syntax::PackageImportItemSyntax*> declarations;
        // Preserve absent maps separately from allocated, empty maps.
        std::optional<ScopeSnapshot::Names> explicitSymbols;
        std::optional<ScopeSnapshot::Names> wildcardPackages;
        bool resolved = false;
    };
    std::optional<Exports> exports;
};

struct SLANG_EXPORT PackageSnapshotAccess {
    // Does not call resolveExports, findForImport or any elaborating scope getter.
    static nonstd::expected<PackageSnapshot, std::string> capture(
        const ast::Compilation& compilation, const ast::PackageSymbol& package,
        uint64_t maxEntries = 1'000'000, uint64_t maxTextBytes = uint64_t(1) << 30);
    static nonstd::expected<void, std::string> restore(ast::Compilation& compilation,
                                                       ast::PackageSymbol& package,
                                                       const PackageSnapshot& snapshot,
                                                       uint64_t maxEntries = 1'000'000,
                                                       uint64_t maxTextBytes = uint64_t(1) << 30);
    // Native targets must belong to the receiving graph. Members, scope caches and
    // Compilation package registration are applied by the enclosing graph phases.
    static nonstd::expected<ast::PackageSymbol*, std::string> restore(
        ast::Compilation& compilation, const PackageSnapshot& snapshot,
        uint64_t maxEntries = 1'000'000, uint64_t maxTextBytes = uint64_t(1) << 30);
};

} // namespace slang::serialization::detail
