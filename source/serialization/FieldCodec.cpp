// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "FieldCodec.h"

#include "SlcuWireEnums.h"

namespace slang::serialization::detail {

nonstd::expected<FieldPayload, std::string> captureField(
    const ast::Compilation& compilation, const ast::FieldSymbol& field,
    const SymbolCaptureContext& context,
    function_ref<nonstd::expected<Reference, std::string>(const ast::DeclaredType&)> declaredType,
    std::span<const BuiltinReference> builtins, uint64_t maxEntries, uint64_t maxNameBytes) {
    auto randMode = WireEnum<ast::RandMode>::encode(field.randMode);
    if (!randMode)
        return nonstd::make_unexpected("unknown field randomization mode"s);
    auto fields = captureVariableFields(compilation, field, ast::SymbolKind::Field, context,
                                        declaredType, builtins, maxEntries, maxNameBytes);
    if (!fields)
        return nonstd::make_unexpected(fields.error());
    FieldPayload result;
    static_cast<VariablePayload&>(result) = std::move(*fields);
    result.bitOffset = field.bitOffset;
    result.fieldIndex = field.fieldIndex;
    result.randMode = *randMode;
    return result;
}

nonstd::expected<void, std::string> restoreField(ast::Compilation& compilation,
                                                 ast::FieldSymbol& target,
                                                 const FieldPayload& value,
                                                 const SymbolRestoreContext& context,
                                                 std::span<const BuiltinReference> builtins,
                                                 uint64_t maxEntries, uint64_t maxNameBytes) {
    if (compilation.isFrozen() || target.bitOffset || target.fieldIndex ||
        target.randMode != ast::RandMode::None || !validateFieldState(value, builtins))
        return nonstd::make_unexpected("invalid field restore state"s);
    auto state = decodeVariableFieldsSnapshot(value, ast::SymbolKind::Field, context, builtins,
                                              maxEntries, maxNameBytes);
    if (!state)
        return nonstd::make_unexpected(state.error());
    auto restored = restoreVariableFields(compilation, target, *state);
    if (!restored)
        return nonstd::make_unexpected(restored.error());
    target.bitOffset = value.bitOffset;
    target.fieldIndex = value.fieldIndex;
    target.randMode = *WireEnum<ast::RandMode>::decode(value.randMode);
    return {};
}

} // namespace slang::serialization::detail
