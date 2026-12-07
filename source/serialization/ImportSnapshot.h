// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "SymbolSnapshot.h"

#include "slang/ast/symbols/MemberSymbols.h"

namespace slang::serialization::detail {

struct ImportSnapshot {
    SymbolSnapshot common;
    std::string packageName;
    std::string importName;
    bool initialized = false;
    const ast::PackageSymbol* package = nullptr;
    const ast::Symbol* imported = nullptr;
};

struct SLANG_EXPORT ImportSnapshotAccess {
    // Reads only cached state, including completed failed lookups. Neither lazy
    // import accessor is called during capture or restoration.
    static nonstd::expected<ImportSnapshot, std::string> capture(
        const ast::Compilation& compilation, const ast::Symbol& symbol);
    static nonstd::expected<void, std::string> restore(ast::Compilation& compilation,
                                                       ast::Symbol& symbol,
                                                       const ImportSnapshot& snapshot);
    // Referents and attributes must designate receiving objects. Scope publication
    // is a separate phase; strings are copied into Compilation-owned storage.
    static nonstd::expected<ast::Symbol*, std::string> restore(ast::Compilation& compilation,
                                                               const ImportSnapshot& snapshot);
};

} // namespace slang::serialization::detail
