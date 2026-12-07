// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "FormalArgumentCodec.h"

#include "SlcuWireEnums.h"

#include "slang/syntax/AllSyntax.h"

namespace slang::serialization::detail {

nonstd::expected<FormalArgumentPayload, std::string> captureFormalArgument(
    const ast::Compilation& compilation, const ast::FormalArgumentSymbol& argument,
    const SymbolCaptureContext& context,
    function_ref<nonstd::expected<Reference, std::string>(const ast::DeclaredType&)> declaredType,
    function_ref<nonstd::expected<Reference, std::string>(const ast::Expression&)> expression,
    std::span<const BuiltinReference> builtins, uint64_t maxEntries, uint64_t maxNameBytes) {
    if (argument.name.size() > maxNameBytes ||
        compilation.getAttributes(argument).size() > maxEntries)
        return nonstd::make_unexpected("formal argument capture limit exceeded"s);
    auto snapshot = FormalArgumentSnapshotAccess::capture(compilation, argument);
    if (!snapshot)
        return nonstd::make_unexpected(snapshot.error());
    auto fields = captureVariableFields(compilation, argument, ast::SymbolKind::FormalArgument,
                                        context, declaredType, builtins, maxEntries, maxNameBytes);
    if (!fields)
        return nonstd::make_unexpected(fields.error());
    FormalArgumentPayload result;
    static_cast<VariablePayload&>(result) = std::move(*fields);
    auto direction = WireEnum<ast::ArgumentDirection>::encode(snapshot->direction);
    if (!direction)
        return nonstd::make_unexpected("unknown formal argument direction"s);
    result.direction = *direction;
    if (snapshot->mergedVariable) {
        auto ref = context.symbol(*snapshot->mergedVariable);
        if (!ref)
            return nonstd::make_unexpected(ref.error());
        if (ref->tag == ReferenceTag::Null)
            return nonstd::make_unexpected("missing merged variable identity"s);
        result.mergedVariable = *ref;
    }
    if (snapshot->defaultSyntax) {
        auto id = context.syntax(*snapshot->defaultSyntax);
        if (!id)
            return nonstd::make_unexpected(id.error());
        if (!id->value)
            return nonstd::make_unexpected("missing formal argument default syntax identity"s);
        result.defaultSyntax = *id;
    }
    if (snapshot->defaultValue) {
        auto ref = expression(*snapshot->defaultValue);
        if (!ref)
            return nonstd::make_unexpected(ref.error());
        if (ref->tag == ReferenceTag::Null)
            return nonstd::make_unexpected("missing formal argument default expression identity"s);
        result.defaultValue = *ref;
    }
    if (!validateFormalArgumentState(result, builtins))
        return nonstd::make_unexpected("invalid formal argument references"s);
    return result;
}

nonstd::expected<FormalArgumentSnapshot, std::string> decodeFormalArgumentSnapshot(
    const FormalArgumentPayload& value, const SymbolRestoreContext& context,
    function_ref<const ast::Expression*(const Reference&)> expression,
    std::span<const BuiltinReference> builtins, uint64_t maxEntries, uint64_t maxNameBytes) {
    if (!validateFormalArgumentState(value, builtins))
        return nonstd::make_unexpected("invalid formal argument state"s);
    auto fields = decodeVariableFieldsSnapshot(value, ast::SymbolKind::FormalArgument, context,
                                               builtins, maxEntries, maxNameBytes);
    if (!fields)
        return nonstd::make_unexpected(fields.error());
    FormalArgumentSnapshot result;
    result.common = std::move(fields->common);
    result.lifetime = fields->lifetime;
    result.flags = fields->flags;
    result.direction = *WireEnum<ast::ArgumentDirection>::decode(value.direction);
    if (value.mergedVariable.tag != ReferenceTag::Null) {
        auto symbol = context.symbol(value.mergedVariable);
        if (!symbol || !ast::VariableSymbol::isKind(symbol->kind))
            return nonstd::make_unexpected("formal argument merged target is not a variable"s);
        result.mergedVariable = &symbol->as<ast::VariableSymbol>();
    }
    if (value.defaultSyntax.value) {
        auto node = context.syntax(value.defaultSyntax);
        if (!node || !syntax::ExpressionSyntax::isKind(node->kind))
            return nonstd::make_unexpected("formal argument default syntax is not an expression"s);
        result.defaultSyntax = &node->as<syntax::ExpressionSyntax>();
    }
    if (value.defaultValue.tag != ReferenceTag::Null) {
        result.defaultValue = expression(value.defaultValue);
        if (!result.defaultValue)
            return nonstd::make_unexpected("missing formal argument default expression"s);
    }
    return result;
}

} // namespace slang::serialization::detail
