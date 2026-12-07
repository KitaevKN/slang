// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "SymbolSnapshot.h"

#include "slang/ast/symbols/SubroutineSymbols.h"

namespace slang::serialization::detail {

struct MethodPrototypeSnapshot {
    SymbolSnapshot common;
    ast::SubroutineKind subroutineKind = ast::SubroutineKind::Function;
    ast::Visibility visibility = ast::Visibility::Public;
    bitmask<ast::MethodFlags> flags;
    std::vector<const ast::FormalArgumentSymbol*> arguments;
    std::optional<const ast::SubroutineSymbol*> subroutine;
    const ast::Symbol* overrides = nullptr;
    bool needsMatchCheck = false;
    std::vector<const ast::SubroutineSymbol*> externImplementations;
};

struct SLANG_EXPORT MethodPrototypeSnapshotAccess {
    static nonstd::expected<MethodPrototypeSnapshot, std::string> capture(
        const ast::Compilation& compilation, const ast::MethodPrototypeSymbol& prototype,
        uint64_t maxEntries = 1'000'000, uint64_t maxNameBytes = uint64_t(1) << 30);
    // Restore references before publishing scopes. The embedded return declaration,
    // members and parent/index links use their own graph records and fixups.
    static nonstd::expected<ast::MethodPrototypeSymbol*, std::string> restore(
        ast::Compilation& compilation, const MethodPrototypeSnapshot& snapshot,
        uint64_t maxEntries = 1'000'000, uint64_t maxNameBytes = uint64_t(1) << 30);
    static nonstd::expected<void, std::string> restore(ast::Compilation& compilation,
                                                       ast::MethodPrototypeSymbol& prototype,
                                                       const MethodPrototypeSnapshot& snapshot,
                                                       uint64_t maxEntries = 1'000'000,
                                                       uint64_t maxNameBytes = uint64_t(1) << 30);
};

} // namespace slang::serialization::detail
