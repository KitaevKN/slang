// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "ParameterSymbolCodec.h"

#include "slang/syntax/AllSyntax.h"

namespace slang::serialization::detail {
namespace {
constexpr bool ParameterSymbolSnapshot::* flagBits[] = {
    &ParameterSymbolSnapshot::isLocal,       &ParameterSymbolSnapshot::isPort,
    &ParameterSymbolSnapshot::fromStringLit, &ParameterSymbolSnapshot::needsCoercion,
    &ParameterSymbolSnapshot::isFromConfig,  &ParameterSymbolSnapshot::isFromGenvar};
} // namespace

nonstd::expected<ParameterSymbolPayload, std::string> captureParameterSymbol(
    const ast::Compilation& compilation, const ast::ParameterSymbol& parameter,
    const SymbolCaptureContext& context,
    function_ref<nonstd::expected<Reference, std::string>(const ast::DeclaredType&)> declaredType,
    function_ref<nonstd::expected<ValueId, std::string>(const ConstantValue&)> internValue,
    std::span<const BuiltinReference> builtins, uint64_t maxEntries, uint64_t maxNameBytes) {
    if (parameter.name.size() > maxNameBytes ||
        compilation.getAttributes(parameter).size() > maxEntries)
        return nonstd::make_unexpected("parameter capture limit exceeded"s);
    auto ports = captureValuePortBackrefs(parameter, context.symbol, builtins,
                                          maxEntries - compilation.getAttributes(parameter).size());
    if (!ports)
        return nonstd::make_unexpected(ports.error());
    auto snapshot = ParameterSymbolSnapshotAccess::capture(compilation, parameter);
    if (!snapshot)
        return nonstd::make_unexpected(snapshot.error());
    auto common = captureSymbolPayload(snapshot->common, context, maxEntries, maxNameBytes);
    if (!common)
        return nonstd::make_unexpected(common.error());
    ParameterSymbolPayload result;
    result.common = std::move(*common);
    result.portBackrefs = std::move(*ports);
    auto type = declaredType(*parameter.getDeclaredType());
    if (!type)
        return nonstd::make_unexpected(type.error());
    if (type->tag != ReferenceTag::Local || type->domain != RecordDomain::Object || !type->value)
        return nonstd::make_unexpected("parameter declared type must be a local identity"s);
    result.declaredType = ObjectId{type->value};
    if (snapshot->defaultValSyntax) {
        auto syntax = context.syntax(*snapshot->defaultValSyntax);
        if (!syntax)
            return nonstd::make_unexpected(syntax.error());
        if (!syntax->value)
            return nonstd::make_unexpected("missing parameter default syntax identity"s);
        result.defaultValSyntax = *syntax;
    }
    if (snapshot->value) {
        auto value = internValue(*snapshot->value);
        if (!value)
            return nonstd::make_unexpected(value.error());
        if (!value->value)
            return nonstd::make_unexpected("missing parameter cached value identity"s);
        result.value = *value;
    }
    for (size_t i = 0; i < std::size(flagBits); i++)
        if ((*snapshot).*flagBits[i])
            result.flags |= uint32_t(1) << i;
    if (!validateParameterSymbolState(result, builtins))
        return nonstd::make_unexpected("invalid parameter capture state"s);
    return result;
}

nonstd::expected<ParameterSymbolSnapshot, std::string> decodeParameterSymbolSnapshot(
    const ParameterSymbolPayload& value, const SymbolRestoreContext& context,
    function_ref<const ConstantValue*(ValueId)> resolveValue,
    std::span<const BuiltinReference> builtins, uint64_t maxEntries, uint64_t maxNameBytes) {
    if (value.portBackrefs.size() > maxEntries ||
        value.common.attributes.size() > maxEntries - value.portBackrefs.size() ||
        !validateParameterSymbolState(value, builtins))
        return nonstd::make_unexpected("invalid parameter restore state or limit"s);
    auto common = restoreSymbolPayload(value.common, context, maxEntries, maxNameBytes);
    if (!common)
        return nonstd::make_unexpected(common.error());
    ParameterSymbolSnapshot snapshot;
    snapshot.common = std::move(*common);
    if (value.defaultValSyntax.value) {
        snapshot.defaultValSyntax = context.syntax(value.defaultValSyntax);
        if (!snapshot.defaultValSyntax ||
            snapshot.defaultValSyntax->kind != syntax::SyntaxKind::Declarator)
            return nonstd::make_unexpected("parameter default syntax is not a declarator"s);
    }
    if (value.value.value) {
        snapshot.value = resolveValue(value.value);
        if (!snapshot.value)
            return nonstd::make_unexpected("missing parameter cached value"s);
    }
    for (size_t i = 0; i < std::size(flagBits); i++)
        snapshot.*flagBits[i] = (value.flags & (uint32_t(1) << i)) != 0;
    return snapshot;
}

nonstd::expected<ast::ParameterSymbol*, std::string> restoreParameterSymbol(
    ast::Compilation& compilation, const ParameterSymbolPayload& value,
    const SymbolRestoreContext& context, function_ref<const ConstantValue*(ValueId)> resolveValue,
    std::span<const BuiltinReference> builtins, uint64_t maxEntries, uint64_t maxNameBytes) {
    if (compilation.isFrozen())
        return nonstd::make_unexpected("cannot restore parameter into frozen compilation"s);
    auto snapshot = decodeParameterSymbolSnapshot(value, context, resolveValue, builtins,
                                                  maxEntries, maxNameBytes);
    if (!snapshot)
        return nonstd::make_unexpected(snapshot.error());
    return ParameterSymbolSnapshotAccess::restore(compilation, *snapshot);
}

} // namespace slang::serialization::detail
