// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "StructUnionTypeCodec.h"

#include "StructUnionTypeGraph.h"

#include "slang/ast/symbols/VariableSymbols.h"

namespace slang::serialization::detail {

nonstd::expected<StructUnionTypePayload, std::string> captureStructUnionType(
    const ast::Compilation& compilation, const ast::Type& type, const SymbolCaptureContext& context,
    std::span<const BuiltinReference> builtins, uint64_t maxEntries, uint64_t maxNameBytes) {
    using S = StructUnionTypeSnapshot;
    if (!validateStructUnionMembers(type, maxEntries))
        return nonstd::make_unexpected("struct or union field list disagrees with scope"s);
    auto snapshot = StructUnionTypeSnapshotAccess::capture(compilation, type);
    if (!snapshot)
        return nonstd::make_unexpected(snapshot.error());
    auto unpacked = std::get_if<S::Unpacked>(&snapshot->state);
    if (unpacked && unpacked->fields.size() > maxEntries)
        return nonstd::make_unexpected("struct or union field limit exceeded"s);
    if (unpacked)
        maxEntries -= unpacked->fields.size();
    auto common = captureSymbolPayload(snapshot->type.common, context, maxEntries, maxNameBytes);
    if (!common)
        return nonstd::make_unexpected(common.error());
    auto canonical = context.symbol(*snapshot->type.canonical);
    if (!canonical)
        return nonstd::make_unexpected(canonical.error());
    StructUnionTypePayload result;
    result.common = std::move(*common);
    result.canonical = *canonical;
    result.systemId = snapshot->systemId;
    if (auto packed = std::get_if<S::Packed>(&snapshot->state)) {
        result.bitWidth = packed->bitWidth;
        result.tagBits = packed->tagBits;
        result.flags = uint32_t(packed->isSigned) | (uint32_t(packed->isFourState) << 1) |
                       (uint32_t(packed->isTagged) << 2) | (uint32_t(packed->isSoft) << 3);
    }
    else {
        result.selectableWidth = unpacked->selectableWidth;
        result.bitstreamWidth = unpacked->bitstreamWidth;
        result.flags = uint32_t(unpacked->isTagged) << 2;
        for (auto field : unpacked->fields) {
            auto ref = context.symbol(*field);
            if (!ref)
                return nonstd::make_unexpected(ref.error());
            result.fields.push_back(*ref);
        }
    }
    if (!validateStructUnionTypeState(result, builtins))
        return nonstd::make_unexpected("invalid captured struct or union references"s);
    return result;
}

nonstd::expected<StructUnionTypeSnapshot, std::string> decodeStructUnionTypeSnapshot(
    const StructUnionTypePayload& value, const SymbolRestoreContext& context,
    std::span<const BuiltinReference> builtins, uint64_t maxEntries, uint64_t maxNameBytes) {
    using S = StructUnionTypeSnapshot;
    if (value.fields.size() > maxEntries || !validateStructUnionTypeState(value, builtins))
        return nonstd::make_unexpected("invalid struct or union restore state or limit"s);
    auto common = restoreSymbolPayload(value.common, context, maxEntries - value.fields.size(),
                                       maxNameBytes);
    if (!common)
        return nonstd::make_unexpected(common.error());
    auto canonical = context.symbol(value.canonical);
    if (!canonical || canonical->kind != common->kind)
        return nonstd::make_unexpected("missing or incorrect struct or union canonical target"s);
    S result;
    result.type = {std::move(*common), &canonical->as<ast::Type>()};
    result.systemId = value.systemId;
    if (canonical->kind == ast::SymbolKind::PackedStructType ||
        canonical->kind == ast::SymbolKind::PackedUnionType) {
        result.state = S::Packed{value.bitWidth,        bool(value.flags & 1),
                                 bool(value.flags & 2), bool(value.flags & 4),
                                 bool(value.flags & 8), value.tagBits};
    }
    else {
        S::Unpacked state{value.selectableWidth, value.bitstreamWidth, bool(value.flags & 4), {}};
        for (auto ref : value.fields) {
            auto symbol = context.symbol(ref);
            auto field = symbol ? symbol->as_if<ast::FieldSymbol>() : nullptr;
            if (!field)
                return nonstd::make_unexpected("missing or incorrect struct or union field"s);
            state.fields.push_back(field);
        }
        result.state = std::move(state);
    }
    return result;
}

} // namespace slang::serialization::detail
