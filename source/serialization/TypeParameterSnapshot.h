// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "SymbolSnapshot.h"

#include "slang/ast/symbols/ParameterSymbols.h"
#include "slang/ast/types/AllTypes.h"

namespace slang::serialization::detail {

struct TypeParameterSnapshot {
    SymbolSnapshot common;
    ast::TypeAliasType* typeAlias = nullptr;
    const syntax::SyntaxNode* defaultValSyntax = nullptr;
    ast::ForwardTypeRestriction typeRestriction = ast::ForwardTypeRestriction::None;
    bool isLocal = false;
    bool isPort = false;
};

struct SLANG_EXPORT TypeParameterSnapshotAccess {
    static nonstd::expected<TypeParameterSnapshot, std::string> capture(
        const ast::Compilation& compilation, const ast::TypeParameterSymbol& parameter);
    static nonstd::expected<ast::TypeParameterSymbol*, std::string> allocate(
        ast::Compilation& compilation, ast::TypeAliasType& alias, bool isLocal, bool isPort);
    static nonstd::expected<void, std::string> restore(ast::Compilation& compilation,
                                                       ast::TypeParameterSymbol& parameter,
                                                       const TypeParameterSnapshot& snapshot);
    // The alias must already be allocated in the receiving graph. This neither
    // creates a replacement alias nor changes its parent, syntax or target link.
    // Restore both embedded DeclaredTypes and scope ownership in separate phases.
    static nonstd::expected<ast::TypeParameterSymbol*, std::string> restore(
        ast::Compilation& compilation, const TypeParameterSnapshot& snapshot);
};

} // namespace slang::serialization::detail
