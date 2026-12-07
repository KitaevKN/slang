// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "EnumTypeRecords.h"

#include "RecordIO.h"
#include "SlcuWireEnums.h"

#include "slang/numeric/SVInt.h"

namespace slang::serialization::detail {
namespace {
bool validState(const EnumTypePayload& value) {
    return value.canonical.tag == ReferenceTag::Local && value.systemId &&
           value.systemId <= uint32_t(INT_MAX) && value.bitWidth <= SVInt::MAX_BITS &&
           value.flags < 4;
}

bool readPayload(std::span<const byte> bytes, EnumTypePayload& value,
                 std::span<const byte>& common) {
    BinaryReader reader(bytes);
    uint64_t size, kind, id, width, flags;
    if (!reader.read(size, 8) || !reader.readBytes(size, common) || !validateSymbolPayload(common))
        return false;
    BinaryReader commonReader(common);
    if (!commonReader.read(kind, 4) ||
        WireEnum<ast::SymbolKind>::decode(uint32_t(kind)) != ast::SymbolKind::EnumType ||
        !readReferenceShape(reader, value.canonical, RecordDomain::Object, false) ||
        !readReferenceShape(reader, value.baseType, RecordDomain::Object, false) ||
        !reader.read(id, 4) || !reader.read(width, 4) || !reader.read(flags, 4) ||
        !reader.readZeros(4) || reader.remaining())
        return false;
    value.systemId = uint32_t(id);
    value.bitWidth = uint32_t(width);
    value.flags = uint32_t(flags);
    return validState(value);
}
} // namespace

bool validateEnumTypePayload(std::span<const byte> bytes) {
    EnumTypePayload value;
    std::span<const byte> common;
    return readPayload(bytes, value, common);
}

bool validateEnumTypeState(const EnumTypePayload& value,
                           std::span<const BuiltinReference> builtins) {
    return validateSymbolState(value.common) &&
           WireEnum<ast::SymbolKind>::decode(value.common.kind) == ast::SymbolKind::EnumType &&
           validState(value) &&
           validateReference(value.canonical, RecordDomain::Object, false, builtins) &&
           validateReference(value.baseType, RecordDomain::Object, false, builtins);
}

nonstd::expected<std::vector<byte>, std::string> encodeEnumTypePayload(
    const EnumTypePayload& value, std::span<const BuiltinReference> builtins) {
    if (!validateEnumTypeState(value, builtins))
        return nonstd::make_unexpected("invalid enum type state"s);
    auto common = encodeSymbolPayload(value.common);
    if (!common)
        return nonstd::make_unexpected(common.error());
    std::vector<byte> bytes;
    appendInteger(bytes, common->size(), 8);
    bytes.insert(bytes.end(), common->begin(), common->end());
    for (auto ref : {value.canonical, value.baseType}) {
        auto encoded = encodeReference(ref, RecordDomain::Object, false, builtins);
        bytes.insert(bytes.end(), encoded->begin(), encoded->end());
    }
    for (auto field : {value.systemId, value.bitWidth, value.flags, 0u})
        appendInteger(bytes, field, 4);
    return bytes;
}

nonstd::expected<EnumTypePayload, std::string> decodeEnumTypePayload(
    std::span<const byte> bytes, std::span<const BuiltinReference> builtins,
    uint64_t maxAttributes) {
    EnumTypePayload value;
    std::span<const byte> common;
    if (!readPayload(bytes, value, common))
        return nonstd::make_unexpected("invalid enum type payload"s);
    auto decoded = decodeSymbolPayload(common, maxAttributes);
    if (!decoded)
        return nonstd::make_unexpected(decoded.error());
    value.common = std::move(*decoded);
    if (!validateEnumTypeState(value, builtins))
        return nonstd::make_unexpected("invalid enum type references"s);
    return value;
}

} // namespace slang::serialization::detail
