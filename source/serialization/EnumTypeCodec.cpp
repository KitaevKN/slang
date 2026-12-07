// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "EnumTypeCodec.h"

namespace slang::serialization::detail {

nonstd::expected<EnumTypePayload, std::string> captureEnumType(
    const ast::Compilation& compilation, const ast::EnumType& type,
    const SymbolCaptureContext& context, std::span<const BuiltinReference> builtins,
    uint64_t maxAttributes, uint64_t maxNameBytes) {
    auto snapshot = EnumTypeSnapshotAccess::capture(compilation, type);
    if (!snapshot)
        return nonstd::make_unexpected(snapshot.error());
    auto common = captureSymbolPayload(snapshot->type.common, context, maxAttributes, maxNameBytes);
    if (!common)
        return nonstd::make_unexpected(common.error());
    auto canonical = context.symbol(*snapshot->type.canonical);
    if (!canonical)
        return nonstd::make_unexpected(canonical.error());
    auto baseType = context.symbol(*snapshot->baseType);
    if (!baseType)
        return nonstd::make_unexpected(baseType.error());
    EnumTypePayload result{
        std::move(*common), *canonical,
        *baseType,          snapshot->systemId,
        snapshot->bitWidth, uint32_t(snapshot->isSigned) | (uint32_t(snapshot->isFourState) << 1)};
    if (!validateEnumTypeState(result, builtins))
        return nonstd::make_unexpected("invalid enum type captured references"s);
    return result;
}

nonstd::expected<EnumTypeSnapshot, std::string> decodeEnumTypeSnapshot(
    const EnumTypePayload& value, const SymbolRestoreContext& context,
    std::span<const BuiltinReference> builtins, uint64_t maxAttributes, uint64_t maxNameBytes) {
    if (!validateEnumTypeState(value, builtins))
        return nonstd::make_unexpected("invalid enum type state"s);
    auto common = restoreSymbolPayload(value.common, context, maxAttributes, maxNameBytes);
    if (!common)
        return nonstd::make_unexpected(common.error());
    auto canonical = context.symbol(value.canonical);
    auto base = context.symbol(value.baseType);
    auto baseType = base ? base->as_if<ast::Type>() : nullptr;
    if (!canonical || canonical->kind != ast::SymbolKind::EnumType || !baseType)
        return nonstd::make_unexpected("missing or incorrect enum type target"s);
    return EnumTypeSnapshot{{std::move(*common), &canonical->as<ast::EnumType>()},
                            baseType,
                            value.systemId,
                            value.bitWidth,
                            bool(value.flags & 1),
                            bool(value.flags & 2)};
}

} // namespace slang::serialization::detail
