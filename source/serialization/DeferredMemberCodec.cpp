// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "DeferredMemberCodec.h"

namespace slang::serialization::detail {

nonstd::expected<DeferredMemberPayload, std::string> captureDeferredMember(
    const ast::Compilation& compilation, const ast::Symbol& symbol,
    const SymbolCaptureContext& context, uint64_t maxAttributes, uint64_t maxNameBytes) {
    if (symbol.name.size() > maxNameBytes ||
        compilation.getAttributes(symbol).size() > maxAttributes)
        return nonstd::make_unexpected("deferred member capture limit exceeded"s);
    auto snapshot = DeferredMemberSnapshotAccess::capture(compilation, symbol);
    if (!snapshot)
        return nonstd::make_unexpected(snapshot.error());
    auto common = captureSymbolPayload(snapshot->common, context, maxAttributes, maxNameBytes);
    if (!common)
        return nonstd::make_unexpected(common.error());
    auto node = context.syntax(*snapshot->node);
    if (!node)
        return nonstd::make_unexpected(node.error());
    if (!node->value)
        return nonstd::make_unexpected("missing deferred member syntax identity"s);
    return DeferredMemberPayload{std::move(*common), *node};
}

nonstd::expected<DeferredMemberSnapshot, std::string> decodeDeferredMemberSnapshot(
    const DeferredMemberPayload& value, const SymbolRestoreContext& context, uint64_t maxAttributes,
    uint64_t maxNameBytes) {
    if (!value.node.value)
        return nonstd::make_unexpected("missing deferred member syntax identity"s);
    auto common = restoreSymbolPayload(value.common, context, maxAttributes, maxNameBytes);
    if (!common)
        return nonstd::make_unexpected(common.error());
    auto node = context.syntax(value.node);
    if (!node)
        return nonstd::make_unexpected("missing deferred member syntax"s);
    return DeferredMemberSnapshot{std::move(*common), node};
}

nonstd::expected<ast::Symbol*, std::string> restoreDeferredMember(
    ast::Compilation& compilation, const DeferredMemberPayload& value,
    const SymbolRestoreContext& context, uint64_t maxAttributes, uint64_t maxNameBytes) {
    if (compilation.isFrozen())
        return nonstd::make_unexpected("cannot restore deferred member into frozen compilation"s);
    auto snapshot = decodeDeferredMemberSnapshot(value, context, maxAttributes, maxNameBytes);
    if (!snapshot)
        return nonstd::make_unexpected(snapshot.error());
    return DeferredMemberSnapshotAccess::restore(compilation, *snapshot);
}

} // namespace slang::serialization::detail
