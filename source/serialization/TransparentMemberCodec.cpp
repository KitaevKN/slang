// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "TransparentMemberCodec.h"

#include "RecordIO.h"
#include "SlcuWireEnums.h"

namespace slang::serialization::detail {
namespace {
bool readPayload(std::span<const byte> bytes, std::span<const byte>& common, Reference& wrapped) {
    BinaryReader reader(bytes);
    uint64_t size, kind;
    if (!reader.read(size, 8) || !reader.readBytes(size, common) || !validateSymbolPayload(common))
        return false;
    BinaryReader prefix(common);
    return prefix.read(kind, 4) &&
           WireEnum<ast::SymbolKind>::decode(uint32_t(kind)) ==
               ast::SymbolKind::TransparentMember &&
           readReferenceShape(reader, wrapped, RecordDomain::Object, false) && !reader.remaining();
}

bool validState(const TransparentMemberPayload& value, std::span<const BuiltinReference> builtins) {
    return validateSymbolState(value.common) &&
           WireEnum<ast::SymbolKind>::decode(value.common.kind) ==
               ast::SymbolKind::TransparentMember &&
           validateReference(value.wrapped, RecordDomain::Object, false, builtins);
}
} // namespace

bool validateTransparentMemberPayload(std::span<const byte> bytes) {
    std::span<const byte> common;
    Reference wrapped;
    return readPayload(bytes, common, wrapped);
}

nonstd::expected<std::vector<byte>, std::string> encodeTransparentMemberPayload(
    const TransparentMemberPayload& value, std::span<const BuiltinReference> builtins) {
    if (!validState(value, builtins))
        return nonstd::make_unexpected("invalid transparent member state"s);
    auto common = encodeSymbolPayload(value.common);
    if (!common)
        return nonstd::make_unexpected(common.error());
    std::vector<byte> bytes;
    appendInteger(bytes, common->size(), 8);
    bytes.insert(bytes.end(), common->begin(), common->end());
    auto wrapped = encodeReference(value.wrapped, RecordDomain::Object, false, builtins);
    bytes.insert(bytes.end(), wrapped->begin(), wrapped->end());
    return bytes;
}

nonstd::expected<TransparentMemberPayload, std::string> decodeTransparentMemberPayload(
    std::span<const byte> bytes, std::span<const BuiltinReference> builtins,
    uint64_t maxAttributes) {
    std::span<const byte> common;
    TransparentMemberPayload result;
    if (!readPayload(bytes, common, result.wrapped))
        return nonstd::make_unexpected("invalid transparent member framing"s);
    auto symbol = decodeSymbolPayload(common, maxAttributes);
    if (!symbol)
        return nonstd::make_unexpected(symbol.error());
    result.common = std::move(*symbol);
    if (!validState(result, builtins))
        return nonstd::make_unexpected("invalid transparent member references"s);
    return result;
}

nonstd::expected<TransparentMemberPayload, std::string> captureTransparentMember(
    const ast::Compilation& compilation, const ast::TransparentMemberSymbol& symbol,
    const SymbolCaptureContext& context, std::span<const BuiltinReference> builtins,
    uint64_t maxAttributes, uint64_t maxNameBytes) {
    if (symbol.name.size() > maxNameBytes ||
        compilation.getAttributes(symbol).size() > maxAttributes)
        return nonstd::make_unexpected("transparent member capture limit exceeded"s);
    auto common = captureSymbolPayload(SymbolSnapshotAccess::capture(compilation, symbol), context,
                                       maxAttributes, maxNameBytes);
    if (!common)
        return nonstd::make_unexpected(common.error());
    auto wrapped = context.symbol(symbol.wrapped);
    if (!wrapped)
        return nonstd::make_unexpected(wrapped.error());
    TransparentMemberPayload result{std::move(*common), *wrapped};
    if (!validState(result, builtins))
        return nonstd::make_unexpected("invalid transparent member capture references"s);
    return result;
}

nonstd::expected<void, std::string> restoreTransparentMember(
    ast::Compilation& compilation, ast::TransparentMemberSymbol& symbol,
    const TransparentMemberPayload& value, const SymbolRestoreContext& context,
    std::span<const BuiltinReference> builtins, uint64_t maxAttributes, uint64_t maxNameBytes) {
    if (compilation.isFrozen() || symbol.getParentScope() || !validState(value, builtins))
        return nonstd::make_unexpected("invalid transparent member restore target"s);
    auto wrapped = context.symbol(value.wrapped);
    if (!wrapped || wrapped == &symbol || wrapped != &symbol.wrapped)
        return nonstd::make_unexpected("transparent member wrapped identity mismatch"s);
    auto common = restoreSymbolPayload(value.common, context, maxAttributes, maxNameBytes);
    if (!common)
        return nonstd::make_unexpected(common.error());
    return SymbolSnapshotAccess::restore(compilation, symbol, *common);
}

} // namespace slang::serialization::detail
