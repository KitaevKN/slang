// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "SymbolSnapshot.h"

#include "slang/ast/symbols/ParameterSymbols.h"

namespace slang::serialization::detail {

struct ParameterSymbolSnapshot {
    SymbolSnapshot common;
    const syntax::SyntaxNode* defaultValSyntax = nullptr;
    const ConstantValue* value = nullptr;
    bool isLocal = false;
    bool isPort = false;
    bool fromStringLit = false;
    bool needsCoercion = false;
    bool isFromConfig = false;
    bool isFromGenvar = false;
};

// Parameter-specific state. The embedded DeclaredType and ValueSymbol port
// backreferences belong to separate graph phases, like those of variables.
struct SLANG_EXPORT ParameterSymbolSnapshotAccess {
    static nonstd::expected<ParameterSymbolSnapshot, std::string> capture(
        const ast::Compilation& compilation, const ast::ParameterSymbol& parameter);
    // Cached values and syntax must be receiving-graph objects. This neither
    // evaluates/coerces values nor publishes a parent scope or declared type.
    static nonstd::expected<void, std::string> restore(ast::Compilation& compilation,
                                                       ast::ParameterSymbol& parameter,
                                                       const ParameterSymbolSnapshot& snapshot);
    static nonstd::expected<ast::ParameterSymbol*, std::string> restore(
        ast::Compilation& compilation, const ParameterSymbolSnapshot& snapshot);
};

} // namespace slang::serialization::detail
