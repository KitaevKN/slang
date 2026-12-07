// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "SymbolSnapshot.h"

#include "slang/ast/types/AllTypes.h"

namespace slang::serialization::detail {

struct EnumValueSnapshot {
    SymbolSnapshot common;
    const ast::EnumDeclaration* declaration = nullptr;
    const ConstantValue* value = nullptr;
};

// The embedded and shared DeclaredTypes are distinct graph objects. Neither
// capturing nor restoring the cached value is allowed to resolve either type.
struct SLANG_EXPORT EnumValueSnapshotAccess {
    static nonstd::expected<EnumValueSnapshot, std::string> capture(
        const ast::Compilation& compilation, const ast::EnumValueSymbol& symbol);
    static nonstd::expected<void, std::string> restore(ast::Compilation& compilation,
                                                       ast::EnumValueSymbol& symbol,
                                                       const EnumValueSnapshot& snapshot);
};

struct EnumDeclarationSnapshot {
    const syntax::EnumTypeSyntax* syntax = nullptr;
    const ast::Scope* scope = nullptr;
    std::vector<const ast::EnumValueSymbol*> values;
};

// Declaration shells must exist before enum value fixups. Fill their ordered
// value spans after those fixups, then publish the compilation's enum index.
struct SLANG_EXPORT EnumDeclarationSnapshotAccess {
    static nonstd::expected<EnumDeclarationSnapshot, std::string> capture(
        const ast::Compilation& compilation, const ast::EnumDeclaration& declaration);
    static nonstd::expected<ast::EnumDeclaration*, std::string> allocate(
        ast::Compilation& compilation, const syntax::EnumTypeSyntax& syntax,
        const ast::Scope& scope);
    static nonstd::expected<void, std::string> restore(ast::Compilation& compilation,
                                                       ast::EnumDeclaration& declaration,
                                                       const EnumDeclarationSnapshot& snapshot);
};

} // namespace slang::serialization::detail
