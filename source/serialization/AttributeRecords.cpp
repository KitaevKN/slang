// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "AttributeRecords.h"

#include "RecordIO.h"
#include "SlcuWireEnums.h"

namespace slang::serialization::detail {
namespace {
bool validState(const AttributePayload& value) {
    const bool symbol = value.symbol.tag != ReferenceTag::Null;
    const bool scope = value.scope.tag != ReferenceTag::Null;
    if (value.expression.value)
        return symbol != scope;
    return value.value.value && !symbol && !scope;
}

bool readPayload(std::span<const byte> bytes, AttributePayload& value,
                 std::span<const byte>& common) {
    BinaryReader reader(bytes);
    uint64_t size, index;
    if (!reader.read(size, 8) || !reader.readBytes(size, common) || !validateSymbolPayload(common))
        return false;
    BinaryReader symbolReader(common);
    uint64_t kind;
    if (!symbolReader.read(kind, 4) ||
        WireEnum<ast::SymbolKind>::decode(uint32_t(kind)) != ast::SymbolKind::Attribute)
        return false;
    if (!readReferenceShape(reader, value.symbol, RecordDomain::Object, true) ||
        !readReferenceShape(reader, value.scope, RecordDomain::Object, true) ||
        !readReferenceShape(reader, value.lookupScope, RecordDomain::Object, true) ||
        !readId(reader, value.expression, true) || !readId(reader, value.value, true) ||
        !reader.read(index, 4) || !reader.readZeros(4) || reader.remaining())
        return false;
    value.lookupIndex = uint32_t(index);
    return validState(value);
}
} // namespace

bool validateAttributePayload(std::span<const byte> payload) {
    AttributePayload value;
    std::span<const byte> common;
    return readPayload(payload, value, common);
}

bool validateAttributeState(const AttributePayload& value,
                            std::span<const BuiltinReference> builtins) {
    if (!validState(value) || !validateSymbolState(value.common) ||
        WireEnum<ast::SymbolKind>::decode(value.common.kind) != ast::SymbolKind::Attribute)
        return false;
    for (auto ref : {&value.symbol, &value.scope, &value.lookupScope})
        if (!validateReference(*ref, RecordDomain::Object, true, builtins))
            return false;
    return true;
}

nonstd::expected<std::vector<byte>, std::string> encodeAttributePayload(
    const AttributePayload& value, std::span<const BuiltinReference> builtins) {
    if (!validateAttributeState(value, builtins))
        return nonstd::make_unexpected("invalid attribute state or symbol kind"s);
    auto common = encodeSymbolPayload(value.common);
    if (!common)
        return nonstd::make_unexpected(common.error());
    std::vector<byte> bytes;
    appendInteger(bytes, common->size(), 8);
    bytes.insert(bytes.end(), common->begin(), common->end());
    for (auto ref : {&value.symbol, &value.scope, &value.lookupScope}) {
        auto encoded = encodeReference(*ref, RecordDomain::Object, true, builtins);
        if (!encoded)
            return nonstd::make_unexpected(encoded.error());
        bytes.insert(bytes.end(), encoded->begin(), encoded->end());
    }
    writeId(bytes, value.expression);
    writeId(bytes, value.value);
    appendInteger(bytes, value.lookupIndex, 4);
    appendInteger(bytes, 0, 4);
    return bytes;
}

nonstd::expected<AttributePayload, std::string> decodeAttributePayload(
    std::span<const byte> payload, std::span<const BuiltinReference> builtins,
    uint64_t maxAttributes) {
    AttributePayload value;
    std::span<const byte> common;
    if (!readPayload(payload, value, common))
        return nonstd::make_unexpected("invalid attribute payload framing or state"s);
    for (auto ref : {&value.symbol, &value.scope, &value.lookupScope}) {
        if (!validateReference(*ref, RecordDomain::Object, true, builtins))
            return nonstd::make_unexpected("unregistered attribute reference"s);
    }
    auto symbol = decodeSymbolPayload(common, maxAttributes);
    if (!symbol)
        return nonstd::make_unexpected(symbol.error());
    value.common = std::move(*symbol);
    return value;
}

} // namespace slang::serialization::detail
