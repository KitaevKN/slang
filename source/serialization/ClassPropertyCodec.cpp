// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "ClassPropertyCodec.h"

#include "SlcuWireEnums.h"
namespace slang::serialization::detail {
nonstd::expected<ClassPropertyPayload, std::string> captureClassProperty(
    const ast::Compilation& compilation, const ast::ClassPropertySymbol& property,
    const SymbolCaptureContext& context,
    function_ref<nonstd::expected<Reference, std::string>(const ast::DeclaredType&)> declaredType,
    std::span<const BuiltinReference> builtins, uint64_t maxEntries, uint64_t maxNameBytes) {
    auto visibility = WireEnum<ast::Visibility>::encode(property.visibility);
    auto randMode = WireEnum<ast::RandMode>::encode(property.randMode);
    if (!visibility || !randMode)
        return nonstd::make_unexpected("unknown class property enum"s);
    auto fields = captureVariableFields(compilation, property, ast::SymbolKind::ClassProperty,
                                        context, declaredType, builtins, maxEntries, maxNameBytes);
    if (!fields)
        return nonstd::make_unexpected(fields.error());
    ClassPropertyPayload result;
    static_cast<VariablePayload&>(result) = std::move(*fields);
    result.visibility = *visibility;
    result.randMode = *randMode;
    return result;
}
namespace {
nonstd::expected<ast::ClassPropertySymbol*, std::string> restoreClassPropertyImpl(
    ast::Compilation& compilation, ast::ClassPropertySymbol* target,
    const ClassPropertyPayload& value, const SymbolRestoreContext& context,
    std::span<const BuiltinReference> builtins, uint64_t maxEntries, uint64_t maxNameBytes) {
    if (compilation.isFrozen() || !validateClassPropertyState(value, builtins))
        return nonstd::make_unexpected("invalid class property restore state"s);
    auto state = decodeVariableFieldsSnapshot(value, ast::SymbolKind::ClassProperty, context,
                                              builtins, maxEntries, maxNameBytes);
    if (!state)
        return nonstd::make_unexpected(state.error());
    auto property = target ? target
                           : compilation.emplace<ast::ClassPropertySymbol>(
                                 "", state->common.location, state->lifetime,
                                 *WireEnum<ast::Visibility>::decode(value.visibility));
    auto restored = restoreVariableFields(compilation, *property, *state);
    if (!restored)
        return nonstd::make_unexpected(restored.error());
    property->visibility = *WireEnum<ast::Visibility>::decode(value.visibility);
    property->randMode = *WireEnum<ast::RandMode>::decode(value.randMode);
    return property;
}
} // namespace

nonstd::expected<ast::ClassPropertySymbol*, std::string> restoreClassProperty(
    ast::Compilation& compilation, const ClassPropertyPayload& value,
    const SymbolRestoreContext& context, std::span<const BuiltinReference> builtins,
    uint64_t maxEntries, uint64_t maxNameBytes) {
    return restoreClassPropertyImpl(compilation, nullptr, value, context, builtins, maxEntries,
                                    maxNameBytes);
}

nonstd::expected<void, std::string> restoreClassProperty(
    ast::Compilation& compilation, ast::ClassPropertySymbol& target,
    const ClassPropertyPayload& value, const SymbolRestoreContext& context,
    std::span<const BuiltinReference> builtins, uint64_t maxEntries, uint64_t maxNameBytes) {
    auto result = restoreClassPropertyImpl(compilation, &target, value, context, builtins,
                                           maxEntries, maxNameBytes);
    if (!result)
        return nonstd::make_unexpected(result.error());
    return {};
}

} // namespace slang::serialization::detail
