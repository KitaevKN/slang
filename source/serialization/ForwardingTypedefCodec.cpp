// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "ForwardingTypedefCodec.h"

#include "SlcuWireEnums.h"

namespace slang::serialization::detail {

nonstd::expected<ForwardingTypedefPayload, std::string> captureForwardingTypedef(
    const ast::Compilation& compilation, const ast::ForwardingTypedefSymbol& symbol,
    const SymbolCaptureContext& context, uint64_t maxAttributes, uint64_t maxNameBytes) {
    if (symbol.name.size() > maxNameBytes ||
        compilation.getAttributes(symbol).size() > maxAttributes)
        return nonstd::make_unexpected("forward typedef capture limit exceeded"s);
    auto snapshot = ForwardingTypedefSnapshotAccess::capture(compilation, symbol);
    auto common = captureSymbolPayload(snapshot.common, context, maxAttributes, maxNameBytes);
    if (!common)
        return nonstd::make_unexpected(common.error());
    auto restriction = WireEnum<ast::ForwardTypeRestriction>::encode(snapshot.restriction);
    if (!restriction)
        return nonstd::make_unexpected("invalid forward typedef restriction"s);
    ForwardingTypedefPayload result;
    result.common = std::move(*common);
    result.restriction = *restriction;
    if (snapshot.visibility) {
        auto visibility = WireEnum<ast::Visibility>::encode(*snapshot.visibility);
        if (!visibility)
            return nonstd::make_unexpected("invalid forward typedef visibility"s);
        result.visibility = *visibility;
    }
    if (snapshot.next) {
        auto next = context.symbol(*snapshot.next);
        if (!next)
            return nonstd::make_unexpected(next.error());
        if (next->tag == ReferenceTag::Null)
            return nonstd::make_unexpected("missing forward typedef successor identity"s);
        result.next = *next;
    }
    if (!validateForwardingTypedefState(result))
        return nonstd::make_unexpected("invalid forward typedef references"s);
    return result;
}

nonstd::expected<ForwardingTypedefSnapshot, std::string> decodeForwardingTypedefSnapshot(
    const ForwardingTypedefPayload& value, const SymbolRestoreContext& context,
    uint64_t maxAttributes, uint64_t maxNameBytes) {
    if (!validateForwardingTypedefState(value))
        return nonstd::make_unexpected("invalid forward typedef state"s);
    auto common = restoreSymbolPayload(value.common, context, maxAttributes, maxNameBytes);
    if (!common)
        return nonstd::make_unexpected(common.error());
    ForwardingTypedefSnapshot result;
    result.common = std::move(*common);
    result.restriction = *WireEnum<ast::ForwardTypeRestriction>::decode(value.restriction);
    if (value.visibility)
        result.visibility = *WireEnum<ast::Visibility>::decode(value.visibility);
    if (value.next.tag != ReferenceTag::Null) {
        auto symbol = context.symbol(value.next);
        if (!symbol || !(result.next = symbol->as_if<ast::ForwardingTypedefSymbol>()))
            return nonstd::make_unexpected("forward typedef successor has incorrect kind"s);
    }
    return result;
}

} // namespace slang::serialization::detail
