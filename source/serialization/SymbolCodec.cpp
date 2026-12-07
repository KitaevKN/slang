// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "SymbolCodec.h"

#include "SlcuWireEnums.h"

#include "slang/ast/symbols/AttributeSymbol.h"

namespace slang::serialization::detail {

nonstd::expected<std::vector<Reference>, std::string> captureAttributeReferences(
    std::span<const ast::AttributeSymbol* const> attributes,
    function_ref<nonstd::expected<Reference, std::string>(const ast::Symbol&)> symbol,
    uint64_t maxAttributes) {
    if (attributes.size() > maxAttributes)
        return nonstd::make_unexpected("attribute reference limit exceeded"s);
    std::vector<Reference> result;
    for (auto attribute : attributes) {
        if (!attribute || attribute->kind != ast::SymbolKind::Attribute)
            return nonstd::make_unexpected("invalid attribute target"s);
        auto ref = symbol(*attribute);
        if (!ref)
            return nonstd::make_unexpected(ref.error());
        if (!validateAttributeReference(*ref))
            return nonstd::make_unexpected("invalid attribute reference"s);
        result.push_back(*ref);
    }
    return result;
}

nonstd::expected<std::vector<const ast::AttributeSymbol*>, std::string> restoreAttributeReferences(
    std::span<const Reference> attributes,
    function_ref<const ast::Symbol*(const Reference&)> symbol, uint64_t maxAttributes) {
    if (attributes.size() > maxAttributes)
        return nonstd::make_unexpected("attribute reference limit exceeded"s);
    std::vector<const ast::AttributeSymbol*> result;
    for (auto ref : attributes) {
        if (!validateAttributeReference(ref))
            return nonstd::make_unexpected("invalid attribute reference"s);
        auto target = symbol(ref);
        if (!target || target->kind != ast::SymbolKind::Attribute)
            return nonstd::make_unexpected("missing or incorrectly typed attribute"s);
        result.push_back(&target->as<ast::AttributeSymbol>());
    }
    return result;
}

nonstd::expected<SymbolPayload, std::string> captureSymbolPayload(
    const SymbolSnapshot& value, const SymbolCaptureContext& context, uint64_t maxAttributes,
    uint64_t maxNameBytes) {
    auto kind = WireEnum<ast::SymbolKind>::encode(value.kind);
    if (!kind || value.kind == ast::SymbolKind::Unknown ||
        value.attributes.size() > maxAttributes || value.name.size() > maxNameBytes)
        return nonstd::make_unexpected("invalid common symbol kind or resource limit"s);
    SymbolPayload result;
    result.kind = *kind;
    auto name = context.string(value.name);
    if (!name)
        return nonstd::make_unexpected(name.error());
    result.name = *name;
    auto location = context.location(value.location);
    if (!location)
        return nonstd::make_unexpected(location.error());
    result.location = *location;
    if (value.syntax) {
        auto syntax = context.syntax(*value.syntax);
        if (!syntax)
            return nonstd::make_unexpected(syntax.error());
        if (!syntax->value)
            return nonstd::make_unexpected("missing symbol syntax identity"s);
        result.syntax = *syntax;
    }
    auto attributes = captureAttributeReferences(value.attributes, context.symbol, maxAttributes);
    if (!attributes)
        return nonstd::make_unexpected(attributes.error());
    result.attributes = std::move(*attributes);
    if (!validateSymbolState(result))
        return nonstd::make_unexpected("invalid common symbol references"s);
    return result;
}

nonstd::expected<SymbolSnapshot, std::string> restoreSymbolPayload(
    const SymbolPayload& value, const SymbolRestoreContext& context, uint64_t maxAttributes,
    uint64_t maxNameBytes) {
    if (value.attributes.size() > maxAttributes || !validateSymbolState(value))
        return nonstd::make_unexpected("invalid common symbol state or attribute limit"s);
    auto name = context.string(value.name);
    if (!name)
        return nonstd::make_unexpected(name.error());
    if (name->size() > maxNameBytes)
        return nonstd::make_unexpected("symbol name exceeds resource limit"s);
    auto location = context.location(value.location);
    if (!location)
        return nonstd::make_unexpected(location.error());
    SymbolSnapshot result{
        *WireEnum<ast::SymbolKind>::decode(value.kind), std::string(*name), *location, nullptr, {}};
    if (value.syntax.value) {
        result.syntax = context.syntax(value.syntax);
        if (!result.syntax)
            return nonstd::make_unexpected("missing symbol syntax"s);
    }
    auto attributes = restoreAttributeReferences(value.attributes, context.symbol, maxAttributes);
    if (!attributes)
        return nonstd::make_unexpected(attributes.error());
    result.attributes = std::move(*attributes);
    return result;
}

nonstd::expected<std::vector<byte>, std::string> encodeSymbolSnapshot(
    const SymbolSnapshot& value, const SymbolCaptureContext& context, uint64_t maxAttributes,
    uint64_t maxNameBytes) {
    auto payload = captureSymbolPayload(value, context, maxAttributes, maxNameBytes);
    if (!payload)
        return nonstd::make_unexpected(payload.error());
    return encodeSymbolPayload(*payload);
}

nonstd::expected<SymbolSnapshot, std::string> decodeSymbolSnapshot(
    std::span<const byte> bytes, const SymbolRestoreContext& context, uint64_t maxAttributes,
    uint64_t maxNameBytes) {
    auto payload = decodeSymbolPayload(bytes, maxAttributes);
    if (!payload)
        return nonstd::make_unexpected(payload.error());
    return restoreSymbolPayload(*payload, context, maxAttributes, maxNameBytes);
}

} // namespace slang::serialization::detail
