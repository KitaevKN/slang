// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "TypeParameterRecords.h"

#include "RecordIO.h"
#include "SlcuWireEnums.h"

namespace slang::serialization::detail {
namespace {
bool readPayload(std::span<const byte> bytes, TypeParameterPayload& value,
                 std::span<const byte>& common) {
    BinaryReader reader(bytes);
    uint64_t size, kind, restriction;
    if (!reader.read(size, 8) || !reader.readBytes(size, common) || !validateSymbolPayload(common))
        return false;
    BinaryReader commonReader(common);
    if (!commonReader.read(kind, 4) ||
        WireEnum<ast::SymbolKind>::decode(uint32_t(kind)) != ast::SymbolKind::TypeParameter ||
        !readId(reader, value.targetType) || !readId(reader, value.typeAlias) ||
        value.targetType == value.typeAlias || !readId(reader, value.defaultValSyntax, true) ||
        !reader.read(restriction, 4) ||
        !WireEnum<ast::ForwardTypeRestriction>::decode(uint32_t(restriction)) ||
        !readBool(reader, value.isLocal) || !readBool(reader, value.isPort) ||
        !reader.readZeros(2) || reader.remaining())
        return false;
    value.restriction = uint32_t(restriction);
    return true;
}
} // namespace

bool validateTypeParameterPayload(std::span<const byte> bytes) {
    TypeParameterPayload value;
    std::span<const byte> common;
    return readPayload(bytes, value, common);
}

bool validateTypeParameterState(const TypeParameterPayload& value) {
    return validateSymbolState(value.common) &&
           WireEnum<ast::SymbolKind>::decode(value.common.kind) == ast::SymbolKind::TypeParameter &&
           value.targetType.value && value.typeAlias.value && value.targetType != value.typeAlias &&
           WireEnum<ast::ForwardTypeRestriction>::decode(value.restriction).has_value();
}

nonstd::expected<std::vector<byte>, std::string> encodeTypeParameterPayload(
    const TypeParameterPayload& value) {
    if (!validateTypeParameterState(value))
        return nonstd::make_unexpected("invalid type parameter state"s);
    auto common = encodeSymbolPayload(value.common);
    if (!common)
        return nonstd::make_unexpected(common.error());
    std::vector<byte> bytes;
    appendInteger(bytes, common->size(), 8);
    bytes.insert(bytes.end(), common->begin(), common->end());
    writeId(bytes, value.targetType);
    writeId(bytes, value.typeAlias);
    writeId(bytes, value.defaultValSyntax);
    appendInteger(bytes, value.restriction, 4);
    appendInteger(bytes, value.isLocal, 1);
    appendInteger(bytes, value.isPort, 1);
    appendInteger(bytes, 0, 2);
    return bytes;
}

nonstd::expected<TypeParameterPayload, std::string> decodeTypeParameterPayload(
    std::span<const byte> bytes, uint64_t maxAttributes) {
    TypeParameterPayload value;
    std::span<const byte> common;
    if (!readPayload(bytes, value, common))
        return nonstd::make_unexpected("invalid type parameter payload"s);
    auto symbol = decodeSymbolPayload(common, maxAttributes);
    if (!symbol)
        return nonstd::make_unexpected(symbol.error());
    value.common = std::move(*symbol);
    return value;
}

} // namespace slang::serialization::detail
