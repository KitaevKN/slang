// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "NetRecords.h"

#include "RecordIO.h"
#include "SlcuWireEnums.h"

namespace slang::serialization::detail {
namespace {
bool readPayload(std::span<const byte> bytes, NetPayload* output, std::span<const byte>& common,
                 uint64_t budget) {
    BinaryReader reader(bytes);
    NetPayload value;
    uint64_t size, kind, expansionHint, count;
    if (!reader.read(size, 8) || !reader.readBytes(size, common) || !validateSymbolPayload(common))
        return false;
    BinaryReader commonReader(common);
    if (!commonReader.read(kind, 4) ||
        WireEnum<ast::SymbolKind>::decode(uint32_t(kind)) != ast::SymbolKind::Net ||
        !readId(reader, value.declaredType) ||
        !readReferenceShape(reader, value.netType, RecordDomain::Object, false) ||
        !readReferenceShape(reader, value.delay, RecordDomain::Object, true) ||
        value.delay.tag == ReferenceTag::Builtin || !reader.read(expansionHint, 4) ||
        !WireEnum<ast::NetSymbol::ExpansionHint>::decode(uint32_t(expansionHint)) ||
        !readBool(reader, value.delayInitialized) || !readBool(reader, value.isImplicit) ||
        !reader.readZeros(2) ||
        (!value.delayInitialized && value.delay.tag != ReferenceTag::Null) ||
        !readCount(reader, count, 16, budget))
        return false;
    value.expansionHint = uint32_t(expansionHint);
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

bool validateNetPayload(std::span<const byte> bytes) {
    std::span<const byte> common;
    return readPayload(bytes, nullptr, common, UINT64_MAX);
}

bool validateNetState(const NetPayload& value, std::span<const BuiltinReference> builtins) {
    if (!validateSymbolState(value.common) ||
        WireEnum<ast::SymbolKind>::decode(value.common.kind) != ast::SymbolKind::Net ||
        !value.declaredType.value ||
        !WireEnum<ast::NetSymbol::ExpansionHint>::decode(value.expansionHint) ||
        !validateReference(value.netType, RecordDomain::Object, false, builtins) ||
        !validateReference(value.delay, RecordDomain::Object, true, {}) ||
        value.delay.tag == ReferenceTag::Builtin ||
        (!value.delayInitialized && value.delay.tag != ReferenceTag::Null))
        return false;
    for (auto& ref : value.portBackrefs)
        if (!validateReference(ref, RecordDomain::Object, false, builtins))
            return false;
    return true;
}

nonstd::expected<std::vector<byte>, std::string> encodeNetPayload(
    const NetPayload& value, std::span<const BuiltinReference> builtins) {
    if (!validateNetState(value, builtins))
        return nonstd::make_unexpected("invalid net state"s);
    auto common = encodeSymbolPayload(value.common);
    if (!common)
        return nonstd::make_unexpected(common.error());
    std::vector<byte> bytes;
    appendInteger(bytes, common->size(), 8);
    bytes.insert(bytes.end(), common->begin(), common->end());
    writeId(bytes, value.declaredType);
    auto netType = encodeReference(value.netType, RecordDomain::Object, false, builtins);
    bytes.insert(bytes.end(), netType->begin(), netType->end());
    auto delay = encodeReference(value.delay, RecordDomain::Object, true, {});
    bytes.insert(bytes.end(), delay->begin(), delay->end());
    appendInteger(bytes, value.expansionHint, 4);
    appendInteger(bytes, value.delayInitialized, 1);
    appendInteger(bytes, value.isImplicit, 1);
    appendInteger(bytes, 0, 2);
    appendInteger(bytes, value.portBackrefs.size(), 8);
    for (auto& ref : value.portBackrefs) {
        auto encoded = encodeReference(ref, RecordDomain::Object, false, builtins);
        bytes.insert(bytes.end(), encoded->begin(), encoded->end());
    }
    return bytes;
}

nonstd::expected<NetPayload, std::string> decodeNetPayload(
    std::span<const byte> bytes, std::span<const BuiltinReference> builtins, uint64_t maxEntries) {
    NetPayload value;
    std::span<const byte> common;
    if (!readPayload(bytes, &value, common, maxEntries))
        return nonstd::make_unexpected("invalid net payload or port limit"s);
    auto symbol = decodeSymbolPayload(common, maxEntries - value.portBackrefs.size());
    if (!symbol)
        return nonstd::make_unexpected(symbol.error());
    value.common = std::move(*symbol);
    if (!validateNetState(value, builtins))
        return nonstd::make_unexpected("invalid net references"s);
    return value;
}

} // namespace slang::serialization::detail
