// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "SymbolSnapshot.h"

#include "slang/ast/symbols/VariableSymbols.h"

namespace slang::serialization::detail {

struct FormalArgumentSnapshot {
    SymbolSnapshot common;
    ast::VariableLifetime lifetime = ast::VariableLifetime::Automatic;
    bitmask<ast::VariableFlags> flags;
    ast::ArgumentDirection direction = ast::ArgumentDirection::In;
    const ast::VariableSymbol* mergedVariable = nullptr;
    const syntax::ExpressionSyntax* defaultSyntax = nullptr;
    const ast::Expression* defaultValue = nullptr;
};

struct SLANG_EXPORT FormalArgumentSnapshotAccess {
    static nonstd::expected<void, std::string> restore(ast::Compilation& compilation,
                                                       ast::FormalArgumentSymbol& argument,
                                                       const FormalArgumentSnapshot& snapshot);
    static nonstd::expected<FormalArgumentSnapshot, std::string> capture(
        const ast::Compilation& compilation, const ast::FormalArgumentSymbol& argument);
    // References must already target receiving objects. DeclaredType, port backrefs and
    // scope membership are restored separately; default expressions are never rebound.
    static nonstd::expected<ast::FormalArgumentSymbol*, std::string> restore(
        ast::Compilation& compilation, const FormalArgumentSnapshot& snapshot);
};

} // namespace slang::serialization::detail
