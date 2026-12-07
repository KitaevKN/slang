// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "ForwardingTypedefRecords.h"

#include "RecordIO.h"
#include "SlcuWireEnums.h"

namespace slang::serialization::detail {
namespace {
bool readPayload(std::span<const byte> bytes, ForwardingTypedefPayload& value,
                 std::span<const byte>& common) {
    BinaryReader reader(bytes);
    uint64_t size, kind, restriction, visibility;
    if (!reader.read(size, 8) || !reader.readBytes(size, common) || !validateSymbolPayload(common))
        return false;
    BinaryReader commonReader(common);
    if (!commonReader.read(kind, 4) ||
        WireEnum<ast::SymbolKind>::decode(uint32_t(kind)) != ast::SymbolKind::ForwardingTypedef ||
        !readReferenceShape(reader, value.next, RecordDomain::Object, true) ||
        value.next.tag == ReferenceTag::Builtin || !reader.read(restriction, 4) ||
        !WireEnum<ast::ForwardTypeRestriction>::decode(uint32_t(restriction)) ||
        !reader.read(visibility, 4) ||
        (visibility && !WireEnum<ast::Visibility>::decode(uint32_t(visibility))) ||
        reader.remaining())
        return false;
    value.restriction = uint32_t(restriction);
    value.visibility = uint32_t(visibility);
    return true;
}
} // namespace

bool validateForwardingTypedefPayload(std::span<const byte> bytes) {
    ForwardingTypedefPayload value;
    std::span<const byte> common;
    return readPayload(bytes, value, common);
}

bool validateForwardingTypedefState(const ForwardingTypedefPayload& value) {
    return validateSymbolState(value.common) &&
           WireEnum<ast::SymbolKind>::decode(value.common.kind) ==
               ast::SymbolKind::ForwardingTypedef &&
           WireEnum<ast::ForwardTypeRestriction>::decode(value.restriction) &&
           (!value.visibility || WireEnum<ast::Visibility>::decode(value.visibility)) &&
           validateReference(value.next, RecordDomain::Object, true, {}) &&
           value.next.tag != ReferenceTag::Builtin;
}

nonstd::expected<std::vector<byte>, std::string> encodeForwardingTypedefPayload(
    const ForwardingTypedefPayload& value) {
    if (!validateForwardingTypedefState(value))
        return nonstd::make_unexpected("invalid forward typedef state"s);
    auto common = encodeSymbolPayload(value.common);
    if (!common)
        return nonstd::make_unexpected(common.error());
    std::vector<byte> bytes;
    appendInteger(bytes, common->size(), 8);
    bytes.insert(bytes.end(), common->begin(), common->end());
    auto next = encodeReference(value.next, RecordDomain::Object, true, {});
    bytes.insert(bytes.end(), next->begin(), next->end());
    appendInteger(bytes, value.restriction, 4);
    appendInteger(bytes, value.visibility, 4);
    return bytes;
}

nonstd::expected<ForwardingTypedefPayload, std::string> decodeForwardingTypedefPayload(
    std::span<const byte> bytes, uint64_t maxAttributes) {
    ForwardingTypedefPayload value;
    std::span<const byte> common;
    if (!readPayload(bytes, value, common))
        return nonstd::make_unexpected("invalid forward typedef payload"s);
    auto symbol = decodeSymbolPayload(common, maxAttributes);
    if (!symbol)
        return nonstd::make_unexpected(symbol.error());
    value.common = std::move(*symbol);
    return value;
}

} // namespace slang::serialization::detail
