// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "DeferredMemberRecords.h"

#include "RecordIO.h"
#include "SlcuWireEnums.h"

namespace slang::serialization::detail {
namespace {
bool readPayload(std::span<const byte> bytes, SyntaxId& node, std::span<const byte>& common) {
    BinaryReader reader(bytes);
    uint64_t size, kind;
    if (!reader.read(size, 8) || !reader.readBytes(size, common) || !validateSymbolPayload(common))
        return false;
    BinaryReader commonReader(common);
    return commonReader.read(kind, 4) &&
           WireEnum<ast::SymbolKind>::decode(uint32_t(kind)) == ast::SymbolKind::DeferredMember &&
           readId(reader, node) && !reader.remaining();
}
} // namespace

bool validateDeferredMemberPayload(std::span<const byte> bytes) {
    SyntaxId node;
    std::span<const byte> common;
    return readPayload(bytes, node, common);
}

nonstd::expected<std::vector<byte>, std::string> encodeDeferredMemberPayload(
    const DeferredMemberPayload& value) {
    if (!value.node.value ||
        WireEnum<ast::SymbolKind>::decode(value.common.kind) != ast::SymbolKind::DeferredMember)
        return nonstd::make_unexpected("invalid deferred member state"s);
    auto common = encodeSymbolPayload(value.common);
    if (!common)
        return nonstd::make_unexpected(common.error());
    std::vector<byte> bytes;
    appendInteger(bytes, common->size(), 8);
    bytes.insert(bytes.end(), common->begin(), common->end());
    writeId(bytes, value.node);
    return bytes;
}

nonstd::expected<DeferredMemberPayload, std::string> decodeDeferredMemberPayload(
    std::span<const byte> bytes, uint64_t maxAttributes) {
    DeferredMemberPayload value;
    std::span<const byte> common;
    if (!readPayload(bytes, value.node, common))
        return nonstd::make_unexpected("invalid deferred member payload"s);
    auto symbol = decodeSymbolPayload(common, maxAttributes);
    if (!symbol)
        return nonstd::make_unexpected(symbol.error());
    value.common = std::move(*symbol);
    return value;
}

} // namespace slang::serialization::detail
