// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "VariableRecords.h"

#include "RecordIO.h"
#include "SlcuWireEnums.h"

namespace slang::serialization::detail {
namespace {
bool readPayload(std::span<const byte> bytes, VariablePayload* output,
                 std::span<const byte>& common, uint64_t budget, ast::SymbolKind expectedKind) {
    if (!ast::VariableSymbol::isKind(expectedKind))
        return false;
    BinaryReader reader(bytes);
    VariablePayload value;
    uint64_t size, kind, lifetime, flags, count;
    if (!reader.read(size, 8) || !reader.readBytes(size, common) || !validateSymbolPayload(common))
        return false;
    BinaryReader commonReader(common);
    if (!commonReader.read(kind, 4) ||
        WireEnum<ast::SymbolKind>::decode(uint32_t(kind)) != expectedKind ||
        !readId(reader, value.declaredType) || !reader.read(lifetime, 4) ||
        !WireEnum<ast::VariableLifetime>::decode(uint32_t(lifetime)) || !reader.read(flags, 4) ||
        flags >= 64 || !readCount(reader, count, 16, budget))
        return false;
    value.lifetime = uint32_t(lifetime);
    value.flags = uint32_t(flags);
    for (uint64_t i = 0; i < count; i++) {
        Reference ref;
        if (!readReferenceShape(reader, ref, RecordDomain::Object, false))
            return false;
        if (output)
            value.portBackrefs.push_back(ref);
    }
    if (reader.remaining())
        return false;
    if (output)
        *output = std::move(value);
    return true;
}
} // namespace

bool validateVariableFields(std::span<const byte> bytes, ast::SymbolKind expectedKind) {
    std::span<const byte> common;
    return readPayload(bytes, nullptr, common, UINT64_MAX, expectedKind);
}

bool validateVariableFields(const VariablePayload& value, ast::SymbolKind expectedKind,
                            std::span<const BuiltinReference> builtins) {
    if (!ast::VariableSymbol::isKind(expectedKind) || !validateSymbolState(value.common) ||
        WireEnum<ast::SymbolKind>::decode(value.common.kind) != expectedKind ||
        !value.declaredType.value || !WireEnum<ast::VariableLifetime>::decode(value.lifetime) ||
        value.flags >= 64)
        return false;
    for (auto& ref : value.portBackrefs)
        if (!validateReference(ref, RecordDomain::Object, false, builtins))
            return false;
    return true;
}

nonstd::expected<std::vector<byte>, std::string> encodeVariableFields(
    const VariablePayload& value, ast::SymbolKind expectedKind,
    std::span<const BuiltinReference> builtins) {
    if (!validateVariableFields(value, expectedKind, builtins))
        return nonstd::make_unexpected("invalid variable state"s);
    auto common = encodeSymbolPayload(value.common);
    if (!common)
        return nonstd::make_unexpected(common.error());
    std::vector<byte> bytes;
    appendInteger(bytes, common->size(), 8);
    bytes.insert(bytes.end(), common->begin(), common->end());
    writeId(bytes, value.declaredType);
    appendInteger(bytes, value.lifetime, 4);
    appendInteger(bytes, value.flags, 4);
    appendInteger(bytes, value.portBackrefs.size(), 8);
    for (auto& ref : value.portBackrefs) {
        auto encoded = encodeReference(ref, RecordDomain::Object, false, builtins);
        bytes.insert(bytes.end(), encoded->begin(), encoded->end());
    }
    return bytes;
}

nonstd::expected<VariablePayload, std::string> decodeVariableFields(
    std::span<const byte> bytes, ast::SymbolKind expectedKind,
    std::span<const BuiltinReference> builtins, uint64_t maxEntries) {
    VariablePayload value;
    std::span<const byte> common;
    if (!readPayload(bytes, &value, common, maxEntries, expectedKind))
        return nonstd::make_unexpected("invalid variable payload or port limit"s);
    auto symbol = decodeSymbolPayload(common, maxEntries - value.portBackrefs.size());
    if (!symbol)
        return nonstd::make_unexpected(symbol.error());
    value.common = std::move(*symbol);
    if (!validateVariableFields(value, expectedKind, builtins))
        return nonstd::make_unexpected("invalid variable references"s);
    return value;
}

bool validateVariablePayload(std::span<const byte> bytes) {
    return validateVariableFields(bytes, ast::SymbolKind::Variable);
}

bool validateVariableState(const VariablePayload& value,
                           std::span<const BuiltinReference> builtins) {
    return validateVariableFields(value, ast::SymbolKind::Variable, builtins);
}

nonstd::expected<std::vector<byte>, std::string> encodeVariablePayload(
    const VariablePayload& value, std::span<const BuiltinReference> builtins) {
    return encodeVariableFields(value, ast::SymbolKind::Variable, builtins);
}

nonstd::expected<VariablePayload, std::string> decodeVariablePayload(
    std::span<const byte> bytes, std::span<const BuiltinReference> builtins, uint64_t maxEntries) {
    return decodeVariableFields(bytes, ast::SymbolKind::Variable, builtins, maxEntries);
}

} // namespace slang::serialization::detail
