// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "VariableCodec.h"

#include "SlcuWireEnums.h"

namespace slang::serialization::detail {
namespace {
using Flags = ast::VariableFlags;
constexpr Flags flagBits[] = {Flags::Const,
                              Flags::CompilerGenerated,
                              Flags::ImmutableCoverageOption,
                              Flags::CoverageSampleFormal,
                              Flags::CheckerFreeVariable,
                              Flags::RefStatic};
} // namespace

nonstd::expected<VariablePayload, std::string> captureVariableFields(
    const ast::Compilation& compilation, const ast::VariableSymbol& variable, ast::SymbolKind kind,
    const SymbolCaptureContext& context,
    function_ref<nonstd::expected<Reference, std::string>(const ast::DeclaredType&)> declaredType,
    std::span<const BuiltinReference> builtins, uint64_t maxEntries, uint64_t maxNameBytes) {
    if (variable.kind != kind || variable.name.size() > maxNameBytes ||
        compilation.getAttributes(variable).size() > maxEntries)
        return nonstd::make_unexpected("invalid variable kind or capture limit"s);
    auto ports = captureValuePortBackrefs(variable, context.symbol, builtins,
                                          maxEntries - compilation.getAttributes(variable).size());
    if (!ports)
        return nonstd::make_unexpected(ports.error());
    VariablePayload result;
    auto lifetime = WireEnum<ast::VariableLifetime>::encode(variable.lifetime);
    if (!lifetime)
        return nonstd::make_unexpected("unknown variable lifetime"s);
    result.lifetime = *lifetime;
    bitmask<Flags> known;
    for (size_t i = 0; i < std::size(flagBits); i++) {
        known |= flagBits[i];
        if (variable.flags.has(flagBits[i]))
            result.flags |= uint32_t(1) << i;
    }
    if (variable.flags.bits() & ~known.bits())
        return nonstd::make_unexpected("unknown variable flags"s);
    auto common = captureSymbolPayload(SymbolSnapshotAccess::capture(compilation, variable),
                                       context, maxEntries, maxNameBytes);
    if (!common)
        return nonstd::make_unexpected(common.error());
    result.common = std::move(*common);
    auto type = declaredType(*variable.getDeclaredType());
    if (!type)
        return nonstd::make_unexpected(type.error());
    if (type->tag != ReferenceTag::Local || type->domain != RecordDomain::Object || !type->value)
        return nonstd::make_unexpected("variable declared type must be a local identity"s);
    result.declaredType = ObjectId{type->value};
    result.portBackrefs = std::move(*ports);
    if (!validateVariableFields(result, kind, builtins))
        return nonstd::make_unexpected("invalid variable references"s);
    return result;
}

nonstd::expected<VariablePayload, std::string> captureVariable(
    const ast::Compilation& compilation, const ast::VariableSymbol& variable,
    const SymbolCaptureContext& context,
    function_ref<nonstd::expected<Reference, std::string>(const ast::DeclaredType&)> declaredType,
    std::span<const BuiltinReference> builtins, uint64_t maxEntries, uint64_t maxNameBytes) {
    return captureVariableFields(compilation, variable, ast::SymbolKind::Variable, context,
                                 declaredType, builtins, maxEntries, maxNameBytes);
}

nonstd::expected<VariableFieldsSnapshot, std::string> decodeVariableFieldsSnapshot(
    const VariablePayload& value, ast::SymbolKind kind, const SymbolRestoreContext& context,
    std::span<const BuiltinReference> builtins, uint64_t maxEntries, uint64_t maxNameBytes) {
    if (value.portBackrefs.size() > maxEntries ||
        value.common.attributes.size() > maxEntries - value.portBackrefs.size() ||
        !validateVariableFields(value, kind, builtins))
        return nonstd::make_unexpected("invalid variable restore state or limit"s);
    auto common = restoreSymbolPayload(value.common, context, maxEntries, maxNameBytes);
    if (!common)
        return nonstd::make_unexpected(common.error());
    VariableFieldsSnapshot result{std::move(*common),
                                  *WireEnum<ast::VariableLifetime>::decode(value.lifetime),
                                  {}};
    for (size_t i = 0; i < std::size(flagBits); i++)
        if (value.flags & (uint32_t(1) << i))
            result.flags |= flagBits[i];
    return result;
}

nonstd::expected<void, std::string> restoreVariableFields(ast::Compilation& compilation,
                                                          ast::VariableSymbol& variable,
                                                          const VariableFieldsSnapshot& state) {
    bitmask<Flags> known;
    for (auto flag : flagBits)
        known |= flag;
    if (!WireEnum<ast::VariableLifetime>::encode(state.lifetime) ||
        (state.flags.bits() & ~known.bits()) || variable.getParentScope() ||
        variable.getFirstPortBackref() || variable.flags.bits())
        return nonstd::make_unexpected("occupied variable restore target"s);
    auto common = SymbolSnapshotAccess::restore(compilation, variable, state.common);
    if (!common)
        return nonstd::make_unexpected(common.error());
    variable.lifetime = state.lifetime;
    variable.flags = state.flags;
    return {};
}

namespace {
nonstd::expected<ast::VariableSymbol*, std::string> restoreVariableImpl(
    ast::Compilation& compilation, ast::VariableSymbol* target, const VariablePayload& value,
    const SymbolRestoreContext& context, std::span<const BuiltinReference> builtins,
    uint64_t maxEntries, uint64_t maxNameBytes) {
    if (compilation.isFrozen())
        return nonstd::make_unexpected("cannot restore a variable into a frozen compilation"s);
    auto state = decodeVariableFieldsSnapshot(value, ast::SymbolKind::Variable, context, builtins,
                                              maxEntries, maxNameBytes);
    if (!state)
        return nonstd::make_unexpected(state.error());
    auto variable = target ? target
                           : compilation.emplace<ast::VariableSymbol>("", state->common.location,
                                                                      state->lifetime);
    auto restored = restoreVariableFields(compilation, *variable, *state);
    if (!restored)
        return nonstd::make_unexpected(restored.error());
    return variable;
}

} // namespace

nonstd::expected<ast::VariableSymbol*, std::string> restoreVariable(
    ast::Compilation& compilation, const VariablePayload& value,
    const SymbolRestoreContext& context, std::span<const BuiltinReference> builtins,
    uint64_t maxEntries, uint64_t maxNameBytes) {
    return restoreVariableImpl(compilation, nullptr, value, context, builtins, maxEntries,
                               maxNameBytes);
}

nonstd::expected<void, std::string> restoreVariable(ast::Compilation& compilation,
                                                    ast::VariableSymbol& target,
                                                    const VariablePayload& value,
                                                    const SymbolRestoreContext& context,
                                                    std::span<const BuiltinReference> builtins,
                                                    uint64_t maxEntries, uint64_t maxNameBytes) {
    auto result = restoreVariableImpl(compilation, &target, value, context, builtins, maxEntries,
                                      maxNameBytes);
    if (!result)
        return nonstd::make_unexpected(result.error());
    return {};
}

} // namespace slang::serialization::detail
