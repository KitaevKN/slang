// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "StatementBlockCodec.h"

#include "SlcuWireEnums.h"

namespace slang::serialization::detail {

nonstd::expected<StatementBlockPayload, std::string> captureStatementBlock(
    const ast::Compilation& compilation, const ast::StatementBlockSymbol& block,
    const SymbolCaptureContext& context,
    function_ref<nonstd::expected<Reference, std::string>(const ast::Statement&)> statement,
    std::span<const BuiltinReference> builtins, uint64_t maxEntries, uint64_t maxNameBytes) {
    auto state = StatementBlockSnapshotAccess::capture(compilation, block, maxEntries,
                                                       maxNameBytes);
    if (!state)
        return nonstd::make_unexpected(state.error());
    auto common = captureSymbolPayload(state->common, context, maxEntries, maxNameBytes);
    if (!common)
        return nonstd::make_unexpected(common.error());
    auto kind = WireEnum<ast::StatementBlockKind>::encode(state->blockKind);
    auto lifetime = WireEnum<ast::VariableLifetime>::encode(state->defaultLifetime);
    if (!kind || !lifetime)
        return nonstd::make_unexpected("unknown statement block enum value"s);
    StatementBlockPayload result;
    result.common = std::move(*common);
    result.blockKind = *kind;
    result.lifetime = *lifetime;
    for (auto nested : state->blocks) {
        if (!nested)
            return nonstd::make_unexpected("null nested statement block"s);
        auto ref = context.symbol(*nested);
        if (!ref)
            return nonstd::make_unexpected(ref.error());
        result.blocks.push_back(*ref);
    }
    if (state->statement) {
        auto ref = statement(*state->statement);
        if (!ref)
            return nonstd::make_unexpected(ref.error());
        if (ref->tag == ReferenceTag::Null)
            return nonstd::make_unexpected("missing cached statement identity"s);
        result.statement = *ref;
    }
    if (!validateStatementBlockState(result, builtins))
        return nonstd::make_unexpected("invalid statement block references"s);
    return result;
}

nonstd::expected<StatementBlockSnapshot, std::string> decodeStatementBlockSnapshot(
    const StatementBlockPayload& value, const SymbolRestoreContext& context,
    function_ref<const ast::Statement*(const Reference&)> statement,
    std::span<const BuiltinReference> builtins, uint64_t maxEntries, uint64_t maxNameBytes) {
    if (value.blocks.size() > maxEntries || !validateStatementBlockState(value, builtins))
        return nonstd::make_unexpected("invalid statement block state or list limit"s);
    auto common = restoreSymbolPayload(value.common, context, maxEntries - value.blocks.size(),
                                       maxNameBytes);
    if (!common)
        return nonstd::make_unexpected(common.error());
    StatementBlockSnapshot result;
    result.common = std::move(*common);
    result.blockKind = *WireEnum<ast::StatementBlockKind>::decode(value.blockKind);
    result.defaultLifetime = *WireEnum<ast::VariableLifetime>::decode(value.lifetime);
    for (auto ref : value.blocks) {
        auto symbol = context.symbol(ref);
        if (!symbol || symbol->kind != ast::SymbolKind::StatementBlock)
            return nonstd::make_unexpected("missing or incorrect nested statement block"s);
        result.blocks.push_back(&symbol->as<ast::StatementBlockSymbol>());
    }
    if (value.statement.tag != ReferenceTag::Null) {
        result.statement = statement(value.statement);
        if (!result.statement)
            return nonstd::make_unexpected("missing cached block statement"s);
    }
    return result;
}

} // namespace slang::serialization::detail
