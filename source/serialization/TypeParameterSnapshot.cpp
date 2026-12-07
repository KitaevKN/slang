// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "TypeParameterSnapshot.h"

#include "DeclaredTypeSnapshot.h"

#include "slang/syntax/AllSyntax.h"

namespace slang::serialization::detail {

nonstd::expected<TypeParameterSnapshot, std::string> TypeParameterSnapshotAccess::capture(
    const ast::Compilation& compilation, const ast::TypeParameterSymbol& parameter) {
    auto declared = DeclaredTypeSnapshotAccess::capture(parameter.targetType);
    if (!declared)
        return nonstd::make_unexpected(declared.error());
    if (!parameter.typeAlias || parameter.typeAlias->kind != ast::SymbolKind::TypeAlias)
        return nonstd::make_unexpected("invalid type parameter alias"s);
    return TypeParameterSnapshot{SymbolSnapshotAccess::capture(compilation, parameter),
                                 &parameter.typeAlias->as<ast::TypeAliasType>(),
                                 parameter.defaultValSyntax,
                                 parameter.typeRestriction,
                                 parameter.isLocalParam(),
                                 parameter.isPortParam()};
}

nonstd::expected<void, std::string> TypeParameterSnapshotAccess::restore(
    ast::Compilation& compilation, ast::TypeParameterSymbol& parameter,
    const TypeParameterSnapshot& snapshot) {
    if (compilation.isFrozen() || snapshot.common.kind != ast::SymbolKind::TypeParameter ||
        !snapshot.typeAlias ||
        (snapshot.common.syntax &&
         snapshot.common.syntax->kind != syntax::SyntaxKind::TypeAssignment) ||
        (snapshot.defaultValSyntax && !snapshot.defaultValSyntax->as_if<syntax::DataTypeSyntax>()))
        return nonstd::make_unexpected("invalid type parameter restore state"s);
    switch (snapshot.typeRestriction) {
        case ast::ForwardTypeRestriction::None:
        case ast::ForwardTypeRestriction::Enum:
        case ast::ForwardTypeRestriction::Struct:
        case ast::ForwardTypeRestriction::Union:
        case ast::ForwardTypeRestriction::Class:
        case ast::ForwardTypeRestriction::InterfaceClass:
            break;
        default:
            return nonstd::make_unexpected("invalid type parameter restriction"s);
    }
    if (auto parent = snapshot.typeAlias->getParentScope();
        parent && &parent->getCompilation() != &compilation)
        return nonstd::make_unexpected("foreign type parameter alias"s);
    if (parameter.typeAlias != snapshot.typeAlias || parameter.isLocalParam() != snapshot.isLocal ||
        parameter.isPortParam() != snapshot.isPort || parameter.defaultValSyntax ||
        parameter.getParentScope() ||
        parameter.typeRestriction != ast::ForwardTypeRestriction::None)
        return nonstd::make_unexpected("occupied or incompatible type parameter restore target"s);
    auto common = SymbolSnapshotAccess::restore(compilation, parameter, snapshot.common);
    if (!common)
        return nonstd::make_unexpected(common.error());
    parameter.defaultValSyntax = snapshot.defaultValSyntax;
    parameter.typeRestriction = snapshot.typeRestriction;
    return {};
}

nonstd::expected<ast::TypeParameterSymbol*, std::string> TypeParameterSnapshotAccess::allocate(
    ast::Compilation& compilation, ast::TypeAliasType& alias, bool isLocal, bool isPort) {
    if (compilation.isFrozen())
        return nonstd::make_unexpected("cannot allocate type parameter in frozen compilation"s);
    if (auto parent = alias.getParentScope(); parent && &parent->getCompilation() != &compilation)
        return nonstd::make_unexpected("foreign type parameter alias"s);
    using Parameter = ast::TypeParameterSymbol;
    static_assert(std::is_trivially_destructible_v<Parameter>);
    return new (compilation.allocate(sizeof(Parameter), alignof(Parameter)))
        Parameter(SourceLocation{}, isLocal, isPort, ast::ForwardTypeRestriction::None, alias,
                  Parameter::RestoreTag{});
}

nonstd::expected<ast::TypeParameterSymbol*, std::string> TypeParameterSnapshotAccess::restore(
    ast::Compilation& compilation, const TypeParameterSnapshot& snapshot) {
    if (!snapshot.typeAlias)
        return nonstd::make_unexpected("missing type parameter alias"s);
    auto parameter = allocate(compilation, *snapshot.typeAlias, snapshot.isLocal, snapshot.isPort);
    if (!parameter)
        return nonstd::make_unexpected(parameter.error());
    auto result = restore(compilation, **parameter, snapshot);
    if (!result)
        return nonstd::make_unexpected(result.error());
    return *parameter;
}

} // namespace slang::serialization::detail
