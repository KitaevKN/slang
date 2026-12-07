// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "NetTypeRecords.h"

#include "RecordIO.h"
#include "SlcuWireEnums.h"

namespace slang::serialization::detail {
namespace {
bool readPayload(std::span<const byte> bytes, NetTypePayload& value,
                 std::span<const byte>& common) {
    BinaryReader reader(bytes);
    uint64_t size, kind;
    if (!reader.read(size, 8) || !reader.readBytes(size, common) || !validateSymbolPayload(common))
        return false;
    BinaryReader commonReader(common);
    return commonReader.read(kind, 4) &&
           WireEnum<ast::SymbolKind>::decode(uint32_t(kind)) == ast::SymbolKind::NetType &&
           readId(reader, value.declaredType) &&
           readReferenceShape(reader, value.resolver, RecordDomain::Object, true) &&
           readReferenceShape(reader, value.aliasTarget, RecordDomain::Object, true) &&
           readBool(reader, value.resolverInitialized) &&
           readBool(reader, value.aliasInitialized) && reader.readZeros(6) && !reader.remaining() &&
           (value.resolverInitialized || value.resolver.tag == ReferenceTag::Null) &&
           (value.aliasInitialized || value.aliasTarget.tag == ReferenceTag::Null);
}
} // namespace

bool validateNetTypePayload(std::span<const byte> bytes) {
    NetTypePayload value;
    std::span<const byte> common;
    return readPayload(bytes, value, common);
}

bool validateNetTypeState(const NetTypePayload& value, std::span<const BuiltinReference> builtins) {
    return validateSymbolState(value.common) &&
           WireEnum<ast::SymbolKind>::decode(value.common.kind) == ast::SymbolKind::NetType &&
           value.declaredType.value &&
           validateReference(value.resolver, RecordDomain::Object, true, builtins) &&
           validateReference(value.aliasTarget, RecordDomain::Object, true, builtins) &&
           (value.resolverInitialized || value.resolver.tag == ReferenceTag::Null) &&
           (value.aliasInitialized || value.aliasTarget.tag == ReferenceTag::Null);
}

nonstd::expected<std::vector<byte>, std::string> encodeNetTypePayload(
    const NetTypePayload& value, std::span<const BuiltinReference> builtins) {
    if (!validateNetTypeState(value, builtins))
        return nonstd::make_unexpected("invalid user-defined net type state"s);
    auto common = encodeSymbolPayload(value.common);
    if (!common)
        return nonstd::make_unexpected(common.error());
    std::vector<byte> bytes;
    appendInteger(bytes, common->size(), 8);
    bytes.insert(bytes.end(), common->begin(), common->end());
    writeId(bytes, value.declaredType);
    for (auto ref : {value.resolver, value.aliasTarget}) {
        auto encoded = encodeReference(ref, RecordDomain::Object, true, builtins);
        bytes.insert(bytes.end(), encoded->begin(), encoded->end());
    }
    appendInteger(bytes, value.resolverInitialized, 1);
    appendInteger(bytes, value.aliasInitialized, 1);
    appendInteger(bytes, 0, 6);
    return bytes;
}

nonstd::expected<NetTypePayload, std::string> decodeNetTypePayload(
    std::span<const byte> bytes, std::span<const BuiltinReference> builtins,
    uint64_t maxAttributes) {
    NetTypePayload value;
    std::span<const byte> common;
    if (!readPayload(bytes, value, common))
        return nonstd::make_unexpected("invalid user-defined net type payload"s);
    auto symbol = decodeSymbolPayload(common, maxAttributes);
    if (!symbol)
        return nonstd::make_unexpected(symbol.error());
    value.common = std::move(*symbol);
    if (!validateNetTypeState(value, builtins))
        return nonstd::make_unexpected("invalid user-defined net type references"s);
    return value;
}

} // namespace slang::serialization::detail
