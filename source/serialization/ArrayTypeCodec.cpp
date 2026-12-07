// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "ArrayTypeCodec.h"

#include "SlcuWireEnums.h"

namespace slang::serialization::detail {

nonstd::expected<ArrayTypePayload, std::string> captureArrayType(
    const ast::Compilation& compilation, const ast::Type& type, const SymbolCaptureContext& context,
    std::span<const BuiltinReference> builtins, uint64_t maxAttributes, uint64_t maxNameBytes) {
    using S = ArrayTypeSnapshot;
    auto snapshot = ArrayTypeSnapshotAccess::capture(compilation, type);
    if (!snapshot)
        return nonstd::make_unexpected(snapshot.error());
    auto common = captureSymbolPayload(snapshot->type.common, context, maxAttributes, maxNameBytes);
    if (!common)
        return nonstd::make_unexpected(common.error());
    auto canonical = context.symbol(*snapshot->type.canonical);
    if (!canonical)
        return nonstd::make_unexpected(canonical.error());
    auto element = context.symbol(*snapshot->elementType);
    if (!element)
        return nonstd::make_unexpected(element.error());
    ArrayTypePayload result;
    result.common = std::move(*common);
    result.canonical = *canonical;
    result.elementType = *element;
    if (auto state = std::get_if<S::Packed>(&snapshot->state)) {
        result.left = state->range.left;
        result.right = state->range.right;
        result.bitWidth = state->bitWidth;
        result.flags = uint32_t(state->isSigned) | (uint32_t(state->isFourState) << 1);
    }
    else if (auto state = std::get_if<S::Fixed>(&snapshot->state)) {
        result.left = state->range.left;
        result.right = state->range.right;
        result.selectableWidth = state->selectableWidth;
        result.bitstreamWidth = state->bitstreamWidth;
    }
    else if (auto state = std::get_if<S::Open>(&snapshot->state)) {
        result.flags = uint32_t(state->isPacked);
    }
    else if (auto state = std::get_if<S::Associative>(&snapshot->state)) {
        if (state->indexType) {
            auto index = context.symbol(*state->indexType);
            if (!index)
                return nonstd::make_unexpected(index.error());
            if (index->tag == ReferenceTag::Null)
                return nonstd::make_unexpected("missing associative array index identity"s);
            result.indexType = *index;
        }
    }
    else if (auto state = std::get_if<S::Queue>(&snapshot->state)) {
        result.maxBound = state->maxBound;
    }
    if (!validateArrayTypeState(result, builtins))
        return nonstd::make_unexpected("invalid array type captured references"s);
    return result;
}

nonstd::expected<ArrayTypeSnapshot, std::string> decodeArrayTypeSnapshot(
    const ArrayTypePayload& value, const SymbolRestoreContext& context,
    std::span<const BuiltinReference> builtins, uint64_t maxAttributes, uint64_t maxNameBytes) {
    using namespace ast;
    using S = ArrayTypeSnapshot;
    if (!validateArrayTypeState(value, builtins))
        return nonstd::make_unexpected("invalid array type state"s);
    auto common = restoreSymbolPayload(value.common, context, maxAttributes, maxNameBytes);
    if (!common)
        return nonstd::make_unexpected(common.error());
    auto kind = *WireEnum<SymbolKind>::decode(value.common.kind);
    auto canonical = context.symbol(value.canonical);
    auto element = context.symbol(value.elementType);
    auto elementType = element ? element->as_if<Type>() : nullptr;
    if (!canonical || canonical->kind != kind || !elementType)
        return nonstd::make_unexpected("missing or incorrect array type target"s);
    ArrayTypeSnapshot result;
    result.type = {std::move(*common), &canonical->as<Type>()};
    result.elementType = elementType;
    switch (kind) {
        case SymbolKind::PackedArrayType:
            result.state = S::Packed{ConstantRange(value.left, value.right), value.bitWidth,
                                     bool(value.flags & 1), bool(value.flags & 2)};
            break;
        case SymbolKind::FixedSizeUnpackedArrayType:
            result.state = S::Fixed{ConstantRange(value.left, value.right), value.selectableWidth,
                                    value.bitstreamWidth};
            break;
        case SymbolKind::DynamicArrayType:
            result.state = S::Dynamic{};
            break;
        case SymbolKind::DPIOpenArrayType:
            result.state = S::Open{bool(value.flags)};
            break;
        case SymbolKind::AssociativeArrayType: {
            const Type* indexType = nullptr;
            if (value.indexType.tag != ReferenceTag::Null) {
                auto index = context.symbol(value.indexType);
                indexType = index ? index->as_if<Type>() : nullptr;
                if (!indexType)
                    return nonstd::make_unexpected("missing or incorrect array index type"s);
            }
            result.state = S::Associative{indexType};
            break;
        }
        case SymbolKind::QueueType:
            result.state = S::Queue{value.maxBound};
            break;
        default:
            SLANG_UNREACHABLE;
    }
    return result;
}

} // namespace slang::serialization::detail
