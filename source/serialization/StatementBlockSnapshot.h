// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "SymbolSnapshot.h"

#include "slang/ast/symbols/BlockSymbols.h"

namespace slang::serialization::detail {

struct StatementBlockSnapshot {
    SymbolSnapshot common;
    ast::StatementBlockKind blockKind = ast::StatementBlockKind::Sequential;
    ast::VariableLifetime defaultLifetime = ast::VariableLifetime::Static;
    std::vector<const ast::StatementBlockSymbol*> blocks;
    const ast::Statement* statement = nullptr;
};

struct SLANG_EXPORT StatementBlockSnapshotAccess {
    static nonstd::expected<StatementBlockSnapshot, std::string> capture(
        const ast::Compilation& compilation, const ast::StatementBlockSymbol& block,
        uint64_t maxEntries = 1'000'000, uint64_t maxNameBytes = uint64_t(1) << 30);
    // Scope state and parent/index links are restored separately. These operations
    // do not elaborate variables, bind statements or recreate nested blocks.
    static nonstd::expected<ast::StatementBlockSymbol*, std::string> restore(
        ast::Compilation& compilation, const StatementBlockSnapshot& snapshot,
        uint64_t maxEntries = 1'000'000, uint64_t maxNameBytes = uint64_t(1) << 30);
    static nonstd::expected<void, std::string> restore(ast::Compilation& compilation,
                                                       ast::StatementBlockSymbol& block,
                                                       const StatementBlockSnapshot& snapshot,
                                                       uint64_t maxEntries = 1'000'000,
                                                       uint64_t maxNameBytes = uint64_t(1) << 30);
};

} // namespace slang::serialization::detail
