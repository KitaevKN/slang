// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "EnumSnapshot.h"

#include "DeclaredTypeSnapshot.h"

#include "slang/syntax/AllSyntax.h"

namespace slang::serialization::detail {

nonstd::expected<EnumValueSnapshot, std::string> EnumValueSnapshotAccess::capture(
    const ast::Compilation& compilation, const ast::EnumValueSymbol& symbol) {
    if (symbol.evaluating)
        return nonstd::make_unexpected("evaluating enum value is outside RegisteredUnit"s);
    auto declaredType = DeclaredTypeSnapshotAccess::capture(*symbol.getDeclaredType());
    if (!declaredType)
        return nonstd::make_unexpected(declaredType.error());
    if (symbol.declaration && &symbol.declaration->scope.getCompilation() != &compilation)
        return nonstd::make_unexpected("foreign enum declaration"s);
    return EnumValueSnapshot{SymbolSnapshotAccess::capture(compilation, symbol), symbol.declaration,
                             symbol.value};
}

nonstd::expected<void, std::string> EnumValueSnapshotAccess::restore(
    ast::Compilation& compilation, ast::EnumValueSymbol& symbol,
    const EnumValueSnapshot& snapshot) {
    if (compilation.isFrozen() || snapshot.common.kind != ast::SymbolKind::EnumValue ||
        (snapshot.common.syntax &&
         snapshot.common.syntax->kind != syntax::SyntaxKind::Declarator) ||
        (snapshot.declaration && &snapshot.declaration->scope.getCompilation() != &compilation))
        return nonstd::make_unexpected("invalid enum value restore state"s);
    if (symbol.evaluating || symbol.value || symbol.declaration || symbol.getParentScope() ||
        symbol.getFirstPortBackref())
        return nonstd::make_unexpected("occupied enum value restore target"s);
    auto common = SymbolSnapshotAccess::restore(compilation, symbol, snapshot.common);
    if (!common)
        return nonstd::make_unexpected(common.error());
    symbol.declaration = snapshot.declaration;
    symbol.value = snapshot.value;
    return {};
}

nonstd::expected<EnumDeclarationSnapshot, std::string> EnumDeclarationSnapshotAccess::capture(
    const ast::Compilation& compilation, const ast::EnumDeclaration& declaration) {
    if (&declaration.scope.getCompilation() != &compilation)
        return nonstd::make_unexpected("foreign enum declaration scope"s);
    flat_hash_set<const ast::EnumValueSymbol*> values;
    for (auto value : declaration.values) {
        if (!value || value->declaration != &declaration || !values.emplace(value).second)
            return nonstd::make_unexpected("invalid enum declaration value identity"s);
    }
    return EnumDeclarationSnapshot{&declaration.syntax,
                                   &declaration.scope,
                                   {declaration.values.begin(), declaration.values.end()}};
}

nonstd::expected<ast::EnumDeclaration*, std::string> EnumDeclarationSnapshotAccess::allocate(
    ast::Compilation& compilation, const syntax::EnumTypeSyntax& syntax, const ast::Scope& scope) {
    if (compilation.isFrozen() || &scope.getCompilation() != &compilation)
        return nonstd::make_unexpected("invalid enum declaration allocation scope"s);
    return compilation.emplace<ast::EnumDeclaration>(syntax, scope);
}

nonstd::expected<void, std::string> EnumDeclarationSnapshotAccess::restore(
    ast::Compilation& compilation, ast::EnumDeclaration& declaration,
    const EnumDeclarationSnapshot& snapshot) {
    if (compilation.isFrozen() || &declaration.scope.getCompilation() != &compilation ||
        &declaration.scope != snapshot.scope || &declaration.syntax != snapshot.syntax ||
        !declaration.values.empty())
        return nonstd::make_unexpected("invalid enum declaration restore target"s);
    flat_hash_set<const ast::EnumValueSymbol*> values;
    for (auto value : snapshot.values) {
        if (!value || value->declaration != &declaration || !values.emplace(value).second)
            return nonstd::make_unexpected("invalid enum declaration value fixup"s);
    }
    declaration.values = compilation.copyFrom(
        std::span<const ast::EnumValueSymbol* const>(snapshot.values));
    return {};
}

} // namespace slang::serialization::detail
