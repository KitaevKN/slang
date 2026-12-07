// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "SymbolSnapshot.h"

#include "slang/ast/symbols/SubroutineSymbols.h"

namespace slang::serialization::detail {

struct SubroutineSnapshot {
    SymbolSnapshot common;
    ast::VariableLifetime defaultLifetime = ast::VariableLifetime::Static;
    ast::SubroutineKind subroutineKind = ast::SubroutineKind::Function;
    ast::Visibility visibility = ast::Visibility::Public;
    bitmask<ast::MethodFlags> flags;
    uint32_t outOfBlockIndex = 0;
    const ast::VariableSymbol* returnVariable = nullptr;
    const ast::VariableSymbol* thisVariable = nullptr;
    std::vector<const ast::FormalArgumentSymbol*> arguments;
    std::vector<const ast::StatementBlockSymbol*> blocks;
    const ast::Statement* body = nullptr;
    const ast::SubroutineSymbol* overrides = nullptr;
    const ast::MethodPrototypeSymbol* prototype = nullptr;
    std::optional<bool> hasOutputArguments;
};

struct SLANG_EXPORT SubroutineSnapshotAccess {
    static nonstd::expected<SubroutineSnapshot, std::string> capture(
        const ast::Compilation& compilation, const ast::SubroutineSymbol& subroutine,
        uint64_t maxEntries = 1'000'000, uint64_t maxNameBytes = uint64_t(1) << 30);
    // Allocate or fix up before scope publication. Return DeclaredType, member lists
    // and parent/index links are restored separately, without constructing bodies.
    static nonstd::expected<ast::SubroutineSymbol*, std::string> restore(
        ast::Compilation& compilation, const SubroutineSnapshot& snapshot,
        uint64_t maxEntries = 1'000'000, uint64_t maxNameBytes = uint64_t(1) << 30);
    static nonstd::expected<void, std::string> restore(ast::Compilation& compilation,
                                                       ast::SubroutineSymbol& subroutine,
                                                       const SubroutineSnapshot& snapshot,
                                                       uint64_t maxEntries = 1'000'000,
                                                       uint64_t maxNameBytes = uint64_t(1) << 30);
};

} // namespace slang::serialization::detail
