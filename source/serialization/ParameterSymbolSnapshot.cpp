// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "ParameterSymbolSnapshot.h"

#include "DeclaredTypeSnapshot.h"

#include "slang/syntax/AllSyntax.h"

namespace slang::serialization::detail {

nonstd::expected<ParameterSymbolSnapshot, std::string> ParameterSymbolSnapshotAccess::capture(
    const ast::Compilation& compilation, const ast::ParameterSymbol& parameter) {
    if (parameter.evaluating)
        return nonstd::make_unexpected("evaluating parameter is outside RegisteredUnit"s);
    auto declaredType = DeclaredTypeSnapshotAccess::capture(*parameter.getDeclaredType());
    if (!declaredType)
        return nonstd::make_unexpected(declaredType.error());
    return ParameterSymbolSnapshot{SymbolSnapshotAccess::capture(compilation, parameter),
                                   parameter.defaultValSyntax,
                                   parameter.value,
                                   parameter.isLocalParam(),
                                   parameter.isPortParam(),
                                   parameter.fromStringLit,
                                   parameter.needsCoercion,
                                   parameter.isFromConf,
                                   parameter.isFromGv};
}

nonstd::expected<void, std::string> ParameterSymbolSnapshotAccess::restore(
    ast::Compilation& compilation, ast::ParameterSymbol& parameter,
    const ParameterSymbolSnapshot& snapshot) {
    if (compilation.isFrozen() || snapshot.common.kind != ast::SymbolKind::Parameter ||
        (snapshot.common.syntax &&
         snapshot.common.syntax->kind != syntax::SyntaxKind::Declarator) ||
        (!snapshot.value && (snapshot.fromStringLit || snapshot.needsCoercion)) ||
        (snapshot.defaultValSyntax &&
         snapshot.defaultValSyntax->kind != syntax::SyntaxKind::Declarator))
        return nonstd::make_unexpected("invalid parameter restore state"s);
    if (parameter.isLocalParam() != snapshot.isLocal ||
        parameter.isPortParam() != snapshot.isPort || parameter.evaluating || parameter.value ||
        parameter.defaultValSyntax || parameter.fromStringLit || parameter.needsCoercion ||
        parameter.isFromConf || parameter.isFromGv || parameter.getParentScope() ||
        parameter.getFirstPortBackref())
        return nonstd::make_unexpected("occupied or incompatible parameter restore target"s);
    auto common = SymbolSnapshotAccess::restore(compilation, parameter, snapshot.common);
    if (!common)
        return nonstd::make_unexpected(common.error());
    parameter.defaultValSyntax = snapshot.defaultValSyntax;
    parameter.value = snapshot.value;
    parameter.fromStringLit = snapshot.fromStringLit;
    parameter.needsCoercion = snapshot.needsCoercion;
    parameter.isFromConf = snapshot.isFromConfig;
    parameter.isFromGv = snapshot.isFromGenvar;
    return {};
}

nonstd::expected<ast::ParameterSymbol*, std::string> ParameterSymbolSnapshotAccess::restore(
    ast::Compilation& compilation, const ParameterSymbolSnapshot& snapshot) {
    if (compilation.isFrozen())
        return nonstd::make_unexpected("cannot restore parameter into frozen compilation"s);
    auto parameter = compilation.emplace<ast::ParameterSymbol>("", SourceLocation{},
                                                               snapshot.isLocal, snapshot.isPort);
    auto result = restore(compilation, *parameter, snapshot);
    if (!result)
        return nonstd::make_unexpected(result.error());
    return parameter;
}

} // namespace slang::serialization::detail
