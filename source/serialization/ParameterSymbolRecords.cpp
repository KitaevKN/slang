// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "ParameterSymbolRecords.h"

#include "RecordIO.h"
#include "SlcuWireEnums.h"

namespace slang::serialization::detail {
namespace {
bool readPayload(std::span<const byte> bytes, ParameterSymbolPayload* output,
                 std::span<const byte>& common, uint64_t budget) {
    BinaryReader reader(bytes);
    ParameterSymbolPayload value;
    uint64_t size, kind, flags, count;
    if (!reader.read(size, 8) || !reader.readBytes(size, common) || !validateSymbolPayload(common))
        return false;
    BinaryReader commonReader(common);
    if (!commonReader.read(kind, 4) ||
        WireEnum<ast::SymbolKind>::decode(uint32_t(kind)) != ast::SymbolKind::Parameter ||
        !readId(reader, value.declaredType) || !readId(reader, value.defaultValSyntax, true) ||
        !readId(reader, value.value, true) || !reader.read(flags, 4) || !reader.readZeros(4) ||
        flags >= 64 || (!value.value.value && (flags & 12)) ||
        !readCount(reader, count, 16, budget))
        return false;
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

bool validateParameterSymbolPayload(std::span<const byte> bytes) {
    std::span<const byte> common;
    return readPayload(bytes, nullptr, common, UINT64_MAX);
}

bool validateParameterSymbolState(const ParameterSymbolPayload& value,
                                  std::span<const BuiltinReference> builtins) {
    if (!validateSymbolState(value.common) ||
        WireEnum<ast::SymbolKind>::decode(value.common.kind) != ast::SymbolKind::Parameter ||
        !value.declaredType.value || value.flags >= 64 ||
        (!value.value.value && (value.flags & 12)))
        return false;
    for (auto& ref : value.portBackrefs)
        if (!validateReference(ref, RecordDomain::Object, false, builtins))
            return false;
    return true;
}

nonstd::expected<std::vector<byte>, std::string> encodeParameterSymbolPayload(
    const ParameterSymbolPayload& value, std::span<const BuiltinReference> builtins) {
    if (!validateParameterSymbolState(value, builtins))
        return nonstd::make_unexpected("invalid parameter state"s);
    auto common = encodeSymbolPayload(value.common);
    if (!common)
        return nonstd::make_unexpected(common.error());
    std::vector<byte> bytes;
    appendInteger(bytes, common->size(), 8);
    bytes.insert(bytes.end(), common->begin(), common->end());
    writeId(bytes, value.declaredType);
    writeId(bytes, value.defaultValSyntax);
    writeId(bytes, value.value);
    appendInteger(bytes, value.flags, 4);
    appendInteger(bytes, 0, 4);
    appendInteger(bytes, value.portBackrefs.size(), 8);
    for (auto& ref : value.portBackrefs) {
        auto encoded = encodeReference(ref, RecordDomain::Object, false, builtins);
        bytes.insert(bytes.end(), encoded->begin(), encoded->end());
    }
    return bytes;
}

nonstd::expected<ParameterSymbolPayload, std::string> decodeParameterSymbolPayload(
    std::span<const byte> bytes, std::span<const BuiltinReference> builtins, uint64_t maxEntries) {
    ParameterSymbolPayload value;
    std::span<const byte> common;
    if (!readPayload(bytes, &value, common, maxEntries))
        return nonstd::make_unexpected("invalid parameter payload or port limit"s);
    auto symbol = decodeSymbolPayload(common, maxEntries - value.portBackrefs.size());
    if (!symbol)
        return nonstd::make_unexpected(symbol.error());
    value.common = std::move(*symbol);
    if (!validateParameterSymbolState(value, builtins))
        return nonstd::make_unexpected("invalid parameter references"s);
    return value;
}

} // namespace slang::serialization::detail
