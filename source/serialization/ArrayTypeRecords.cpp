// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "ArrayTypeRecords.h"

#include "RecordIO.h"
#include "SlcuWireEnums.h"

namespace slang::serialization::detail {
namespace {
constexpr std::pair<ast::SymbolKind, RecordKind> ArrayKinds[]{
    {ast::SymbolKind::PackedArrayType, RecordKind::PackedArrayType},
    {ast::SymbolKind::FixedSizeUnpackedArrayType, RecordKind::FixedSizeUnpackedArrayType},
    {ast::SymbolKind::DynamicArrayType, RecordKind::DynamicArrayType},
    {ast::SymbolKind::DPIOpenArrayType, RecordKind::DPIOpenArrayType},
    {ast::SymbolKind::AssociativeArrayType, RecordKind::AssociativeArrayType},
    {ast::SymbolKind::QueueType, RecordKind::QueueType}};

bool validState(const ArrayTypePayload& value, ast::SymbolKind kind) {
    using namespace ast;
    if (value.canonical.tag != ReferenceTag::Local)
        return false;
    bool packed = kind == SymbolKind::PackedArrayType;
    bool fixed = kind == SymbolKind::FixedSizeUnpackedArrayType;
    if ((!packed && !fixed && (value.left || value.right)) ||
        (!fixed && (value.selectableWidth || value.bitstreamWidth)) ||
        (!packed && value.bitWidth) ||
        (kind != SymbolKind::AssociativeArrayType && value.indexType.tag != ReferenceTag::Null) ||
        (kind != SymbolKind::QueueType && value.maxBound))
        return false;
    switch (kind) {
        case SymbolKind::PackedArrayType:
            return value.bitWidth <= SVInt::MAX_BITS && value.flags < 4;
        case SymbolKind::DPIOpenArrayType:
            return value.flags < 2;
        case SymbolKind::FixedSizeUnpackedArrayType:
        case SymbolKind::DynamicArrayType:
        case SymbolKind::AssociativeArrayType:
        case SymbolKind::QueueType:
            return !value.flags;
        default:
            return false;
    }
}

bool readPayload(std::span<const byte> bytes, ast::SymbolKind kind, ArrayTypePayload& value,
                 std::span<const byte>& common) {
    using namespace ast;
    BinaryReader reader(bytes);
    uint64_t size, code;
    if (!reader.read(size, 8) || !reader.readBytes(size, common) || !validateSymbolPayload(common))
        return false;
    BinaryReader prefix(common);
    if (!prefix.read(code, 4) || WireEnum<SymbolKind>::decode(uint32_t(code)) != kind ||
        !readReferenceShape(reader, value.canonical, RecordDomain::Object, false) ||
        !readReferenceShape(reader, value.elementType, RecordDomain::Object, false))
        return false;
    if (kind == SymbolKind::PackedArrayType || kind == SymbolKind::FixedSizeUnpackedArrayType) {
        uint64_t left, right;
        if (!reader.read(left, 4) || !reader.read(right, 4))
            return false;
        value.left = std::bit_cast<int32_t>(uint32_t(left));
        value.right = std::bit_cast<int32_t>(uint32_t(right));
    }
    uint64_t field, flags;
    switch (kind) {
        case SymbolKind::PackedArrayType:
            if (!reader.read(field, 4) || !reader.read(flags, 4))
                return false;
            value.bitWidth = uint32_t(field);
            value.flags = uint32_t(flags);
            break;
        case SymbolKind::FixedSizeUnpackedArrayType:
            if (!reader.read(value.selectableWidth, 8) || !reader.read(value.bitstreamWidth, 8))
                return false;
            break;
        case SymbolKind::DynamicArrayType:
            break;
        case SymbolKind::DPIOpenArrayType:
            if (!reader.read(flags, 4) || !reader.readZeros(4))
                return false;
            value.flags = uint32_t(flags);
            break;
        case SymbolKind::AssociativeArrayType:
            if (!readReferenceShape(reader, value.indexType, RecordDomain::Object, true))
                return false;
            break;
        case SymbolKind::QueueType:
            if (!reader.read(field, 4) || !reader.readZeros(4))
                return false;
            value.maxBound = uint32_t(field);
            break;
        default:
            return false;
    }
    return !reader.remaining() && validState(value, kind);
}
} // namespace

std::optional<ast::SymbolKind> getArraySymbolKind(RecordKind kind) {
    for (auto [symbol, record] : ArrayKinds)
        if (record == kind)
            return symbol;
    return std::nullopt;
}

std::optional<RecordKind> getArrayRecordKind(ast::SymbolKind kind) {
    for (auto [symbol, record] : ArrayKinds)
        if (symbol == kind)
            return record;
    return std::nullopt;
}

bool validateArrayTypePayload(std::span<const byte> bytes, ast::SymbolKind kind) {
    ArrayTypePayload value;
    std::span<const byte> common;
    return readPayload(bytes, kind, value, common);
}

bool validatePackedArrayPayload(std::span<const byte> bytes) {
    return validateArrayTypePayload(bytes, ast::SymbolKind::PackedArrayType);
}
bool validateFixedArrayPayload(std::span<const byte> bytes) {
    return validateArrayTypePayload(bytes, ast::SymbolKind::FixedSizeUnpackedArrayType);
}
bool validateDynamicArrayPayload(std::span<const byte> bytes) {
    return validateArrayTypePayload(bytes, ast::SymbolKind::DynamicArrayType);
}
bool validateOpenArrayPayload(std::span<const byte> bytes) {
    return validateArrayTypePayload(bytes, ast::SymbolKind::DPIOpenArrayType);
}
bool validateAssociativeArrayPayload(std::span<const byte> bytes) {
    return validateArrayTypePayload(bytes, ast::SymbolKind::AssociativeArrayType);
}
bool validateQueueTypePayload(std::span<const byte> bytes) {
    return validateArrayTypePayload(bytes, ast::SymbolKind::QueueType);
}

bool validateArrayTypeState(const ArrayTypePayload& value,
                            std::span<const BuiltinReference> builtins) {
    auto kind = WireEnum<ast::SymbolKind>::decode(value.common.kind);
    return kind && validateSymbolState(value.common) && validState(value, *kind) &&
           validateReference(value.canonical, RecordDomain::Object, false, builtins) &&
           validateReference(value.elementType, RecordDomain::Object, false, builtins) &&
           validateReference(value.indexType, RecordDomain::Object, true, builtins);
}

nonstd::expected<std::vector<byte>, std::string> encodeArrayTypePayload(
    const ArrayTypePayload& value, std::span<const BuiltinReference> builtins) {
    using namespace ast;
    if (!validateArrayTypeState(value, builtins))
        return nonstd::make_unexpected("invalid array type state"s);
    auto common = encodeSymbolPayload(value.common);
    if (!common)
        return nonstd::make_unexpected(common.error());
    auto kind = *WireEnum<SymbolKind>::decode(value.common.kind);
    std::vector<byte> bytes;
    appendInteger(bytes, common->size(), 8);
    bytes.insert(bytes.end(), common->begin(), common->end());
    auto writeRef = [&](Reference ref, bool nullable) {
        auto encoded = encodeReference(ref, RecordDomain::Object, nullable, builtins);
        bytes.insert(bytes.end(), encoded->begin(), encoded->end());
    };
    writeRef(value.canonical, false);
    writeRef(value.elementType, false);
    if (kind == SymbolKind::PackedArrayType || kind == SymbolKind::FixedSizeUnpackedArrayType) {
        appendInteger(bytes, uint32_t(value.left), 4);
        appendInteger(bytes, uint32_t(value.right), 4);
    }
    switch (kind) {
        case SymbolKind::PackedArrayType:
            appendInteger(bytes, value.bitWidth, 4);
            appendInteger(bytes, value.flags, 4);
            break;
        case SymbolKind::FixedSizeUnpackedArrayType:
            appendInteger(bytes, value.selectableWidth, 8);
            appendInteger(bytes, value.bitstreamWidth, 8);
            break;
        case SymbolKind::DynamicArrayType:
            break;
        case SymbolKind::DPIOpenArrayType:
            appendInteger(bytes, value.flags, 4);
            appendInteger(bytes, 0, 4);
            break;
        case SymbolKind::AssociativeArrayType:
            writeRef(value.indexType, true);
            break;
        case SymbolKind::QueueType:
            appendInteger(bytes, value.maxBound, 4);
            appendInteger(bytes, 0, 4);
            break;
        default:
            SLANG_UNREACHABLE;
    }
    return bytes;
}

nonstd::expected<ArrayTypePayload, std::string> decodeArrayTypePayload(
    std::span<const byte> bytes, ast::SymbolKind kind, std::span<const BuiltinReference> builtins,
    uint64_t maxAttributes) {
    ArrayTypePayload value;
    std::span<const byte> common;
    if (!readPayload(bytes, kind, value, common))
        return nonstd::make_unexpected("invalid array type payload"s);
    auto decoded = decodeSymbolPayload(common, maxAttributes);
    if (!decoded)
        return nonstd::make_unexpected(decoded.error());
    value.common = std::move(*decoded);
    if (!validateArrayTypeState(value, builtins))
        return nonstd::make_unexpected("invalid array type references"s);
    return value;
}

} // namespace slang::serialization::detail
