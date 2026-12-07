// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "TypeParameterCodec.h"

#include "SlcuWireEnums.h"

#include "slang/syntax/AllSyntax.h"

namespace slang::serialization::detail {

nonstd::expected<TypeParameterPayload, std::string> captureTypeParameter(
    const ast::Compilation& compilation, const ast::TypeParameterSymbol& parameter,
    const SymbolCaptureContext& context,
    function_ref<nonstd::expected<Reference, std::string>(const ast::DeclaredType&)> declaredType,
    uint64_t maxAttributes, uint64_t maxNameBytes) {
    if (parameter.name.size() > maxNameBytes ||
        compilation.getAttributes(parameter).size() > maxAttributes)
        return nonstd::make_unexpected("type parameter capture limit exceeded"s);
    auto snapshot = TypeParameterSnapshotAccess::capture(compilation, parameter);
    if (!snapshot)
        return nonstd::make_unexpected(snapshot.error());
    auto common = captureSymbolPayload(snapshot->common, context, maxAttributes, maxNameBytes);
    if (!common)
        return nonstd::make_unexpected(common.error());
    auto target = declaredType(parameter.targetType);
    if (!target)
        return nonstd::make_unexpected(target.error());
    auto alias = context.symbol(*snapshot->typeAlias);
    if (!alias)
        return nonstd::make_unexpected(alias.error());
    for (auto ref : {*target, *alias}) {
        if (ref.tag != ReferenceTag::Local || ref.domain != RecordDomain::Object || !ref.value)
            return nonstd::make_unexpected("type parameter requires local target and alias"s);
    }
    auto restriction = WireEnum<ast::ForwardTypeRestriction>::encode(snapshot->typeRestriction);
    if (!restriction)
        return nonstd::make_unexpected("invalid type parameter restriction"s);
    TypeParameterPayload result;
    result.common = std::move(*common);
    result.targetType = ObjectId{target->value};
    result.typeAlias = ObjectId{alias->value};
    result.restriction = *restriction;
    result.isLocal = snapshot->isLocal;
    result.isPort = snapshot->isPort;
    if (snapshot->defaultValSyntax) {
        auto syntax = context.syntax(*snapshot->defaultValSyntax);
        if (!syntax)
            return nonstd::make_unexpected(syntax.error());
        if (!syntax->value)
            return nonstd::make_unexpected("missing type parameter default syntax identity"s);
        result.defaultValSyntax = *syntax;
    }
    if (!validateTypeParameterState(result))
        return nonstd::make_unexpected("invalid type parameter references"s);
    return result;
}

nonstd::expected<TypeParameterSnapshot, std::string> decodeTypeParameterSnapshot(
    const TypeParameterPayload& value, const SymbolRestoreContext& context,
    function_ref<ast::Symbol*(ObjectId)> localSymbol, uint64_t maxAttributes,
    uint64_t maxNameBytes) {
    if (!validateTypeParameterState(value))
        return nonstd::make_unexpected("invalid type parameter state"s);
    auto common = restoreSymbolPayload(value.common, context, maxAttributes, maxNameBytes);
    if (!common)
        return nonstd::make_unexpected(common.error());
    auto alias = localSymbol(value.typeAlias);
    if (!alias || alias->kind != ast::SymbolKind::TypeAlias)
        return nonstd::make_unexpected("type parameter alias is not a local type alias"s);
    TypeParameterSnapshot result;
    result.common = std::move(*common);
    result.typeAlias = &alias->as<ast::TypeAliasType>();
    result.typeRestriction = *WireEnum<ast::ForwardTypeRestriction>::decode(value.restriction);
    result.isLocal = value.isLocal;
    result.isPort = value.isPort;
    if (value.defaultValSyntax.value) {
        result.defaultValSyntax = context.syntax(value.defaultValSyntax);
        if (!result.defaultValSyntax || !result.defaultValSyntax->as_if<syntax::DataTypeSyntax>())
            return nonstd::make_unexpected("type parameter default is not data type syntax"s);
    }
    return result;
}

} // namespace slang::serialization::detail
