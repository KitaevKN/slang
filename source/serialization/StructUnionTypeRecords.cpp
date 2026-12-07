// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "StructUnionTypeRecords.h"

#include "RecordIO.h"
#include "SlcuWireEnums.h"

namespace slang::serialization::detail {
namespace {
using namespace ast;
constexpr std::pair<SymbolKind, RecordKind> Kinds[]{
    {SymbolKind::PackedStructType, RecordKind::PackedStructType},
    {SymbolKind::UnpackedStructType, RecordKind::UnpackedStructType},
    {SymbolKind::PackedUnionType, RecordKind::PackedUnionType},
    {SymbolKind::UnpackedUnionType, RecordKind::UnpackedUnionType}};
bool packed(SymbolKind kind) {
    return kind == SymbolKind::PackedStructType || kind == SymbolKind::PackedUnionType;
}

bool valid(const StructUnionTypePayload& value, SymbolKind kind) {
    if (value.canonical.tag != ReferenceTag::Local || !value.systemId ||
        value.systemId > uint32_t(INT_MAX))
        return false;
    if (packed(kind)) {
        if (value.selectableWidth || value.bitstreamWidth || !value.fields.empty() ||
            value.bitWidth > SVInt::MAX_BITS || value.tagBits > value.bitWidth)
            return false;
        if (kind == SymbolKind::PackedStructType)
            return value.flags < 4 && !value.tagBits;
        return value.flags < 16 && (value.flags & 12) != 12 &&
               ((value.flags & 4) || !value.tagBits);
    }
    if (value.bitWidth || value.tagBits)
        return false;
    if (kind == SymbolKind::UnpackedStructType)
        return !value.flags;
    return kind == SymbolKind::UnpackedUnionType && !(value.flags & ~4u);
}

bool readPayload(std::span<const byte> bytes, SymbolKind kind, StructUnionTypePayload& value,
                 std::span<const byte>& common, bool retainFields, uint64_t maxEntries) {
    BinaryReader reader(bytes);
    uint64_t size, code, id, flags;
    if (!reader.read(size, 8) || !reader.readBytes(size, common) || !validateSymbolPayload(common))
        return false;
    BinaryReader prefix(common);
    if (!prefix.read(code, 4) || WireEnum<SymbolKind>::decode(uint32_t(code)) != kind ||
        !readReferenceShape(reader, value.canonical, RecordDomain::Object, false) ||
        !reader.read(id, 4) || !reader.read(flags, 4))
        return false;
    value.systemId = uint32_t(id);
    value.flags = uint32_t(flags);
    if (packed(kind)) {
        uint64_t width, tag;
        if (!reader.read(width, 4) || !reader.read(tag, 4))
            return false;
        value.bitWidth = uint32_t(width);
        value.tagBits = uint32_t(tag);
    }
    else {
        uint64_t count;
        if (!reader.read(value.selectableWidth, 8) || !reader.read(value.bitstreamWidth, 8) ||
            !readCount(reader, count, 16, maxEntries))
            return false;
        for (uint64_t i = 0; i < count; i++) {
            Reference field;
            if (!readReferenceShape(reader, field, RecordDomain::Object, false))
                return false;
            if (retainFields)
                value.fields.push_back(field);
        }
    }
    return !reader.remaining() && valid(value, kind);
}

bool validatePayload(std::span<const byte> bytes, SymbolKind kind) {
    StructUnionTypePayload value;
    std::span<const byte> common;
    return readPayload(bytes, kind, value, common, false, UINT64_MAX);
}
} // namespace

std::optional<ast::SymbolKind> getStructUnionSymbolKind(RecordKind kind) {
    for (auto [symbol, record] : Kinds)
        if (record == kind)
            return symbol;
    return std::nullopt;
}

std::optional<RecordKind> getStructUnionRecordKind(ast::SymbolKind kind) {
    for (auto [symbol, record] : Kinds)
        if (symbol == kind)
            return record;
    return std::nullopt;
}

bool validatePackedStructPayload(std::span<const byte> bytes) {
    return validatePayload(bytes, SymbolKind::PackedStructType);
}
bool validateUnpackedStructPayload(std::span<const byte> bytes) {
    return validatePayload(bytes, SymbolKind::UnpackedStructType);
}
bool validatePackedUnionPayload(std::span<const byte> bytes) {
    return validatePayload(bytes, SymbolKind::PackedUnionType);
}
bool validateUnpackedUnionPayload(std::span<const byte> bytes) {
    return validatePayload(bytes, SymbolKind::UnpackedUnionType);
}

bool validateStructUnionTypeState(const StructUnionTypePayload& value,
                                  std::span<const BuiltinReference> builtins) {
    auto kind = WireEnum<SymbolKind>::decode(value.common.kind);
    if (!kind || !validateSymbolState(value.common) || !valid(value, *kind) ||
        !validateReference(value.canonical, RecordDomain::Object, false, builtins))
        return false;
    flat_hash_set<std::pair<ReferenceTag, uint64_t>> seen;
    for (auto ref : value.fields)
        if (!validateReference(ref, RecordDomain::Object, false, builtins) ||
            !seen.emplace(ref.tag, ref.value).second)
            return false;
    return true;
}

nonstd::expected<std::vector<byte>, std::string> encodeStructUnionTypePayload(
    const StructUnionTypePayload& value, std::span<const BuiltinReference> builtins) {
    if (!validateStructUnionTypeState(value, builtins))
        return nonstd::make_unexpected("invalid struct or union payload state"s);
    auto common = encodeSymbolPayload(value.common);
    if (!common)
        return nonstd::make_unexpected(common.error());
    std::vector<byte> bytes;
    appendInteger(bytes, common->size(), 8);
    bytes.insert(bytes.end(), common->begin(), common->end());
    auto canonical = encodeReference(value.canonical, RecordDomain::Object, false, builtins);
    bytes.insert(bytes.end(), canonical->begin(), canonical->end());
    appendInteger(bytes, value.systemId, 4);
    appendInteger(bytes, value.flags, 4);
    if (packed(*WireEnum<SymbolKind>::decode(value.common.kind))) {
        appendInteger(bytes, value.bitWidth, 4);
        appendInteger(bytes, value.tagBits, 4);
    }
    else {
        appendInteger(bytes, value.selectableWidth, 8);
        appendInteger(bytes, value.bitstreamWidth, 8);
        appendInteger(bytes, value.fields.size(), 8);
        for (auto ref : value.fields) {
            auto encoded = encodeReference(ref, RecordDomain::Object, false, builtins);
            bytes.insert(bytes.end(), encoded->begin(), encoded->end());
        }
    }
    return bytes;
}

nonstd::expected<StructUnionTypePayload, std::string> decodeStructUnionTypePayload(
    std::span<const byte> bytes, SymbolKind kind, std::span<const BuiltinReference> builtins,
    uint64_t maxEntries) {
    StructUnionTypePayload value;
    std::span<const byte> common;
    if (!readPayload(bytes, kind, value, common, true, maxEntries))
        return nonstd::make_unexpected("invalid struct or union payload framing or limit"s);
    auto decoded = decodeSymbolPayload(common, maxEntries - value.fields.size());
    if (!decoded)
        return nonstd::make_unexpected(decoded.error());
    value.common = std::move(*decoded);
    if (!validateStructUnionTypeState(value, builtins))
        return nonstd::make_unexpected("invalid struct or union references"s);
    return value;
}

} // namespace slang::serialization::detail
