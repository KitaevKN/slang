// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "DimensionCodec.h"

#include "slang/syntax/AllSyntax.h"

namespace slang::serialization::detail {

std::optional<SyntaxFieldAnchor> findSyntaxContainer(const syntax::SyntaxNode& owner,
                                                     const void* container) {
    auto fields = getSyntaxFields(owner.kind);
    if (fields && container) {
        for (size_t i = 0; i < fields->size(); i++) {
            auto& field = (*fields)[i];
            if (field.getContainer && field.getContainer(owner) == container)
                return SyntaxFieldAnchor{&owner, uint32_t(i)};
        }
    }
    return {};
}

const DimensionList* getDimensionField(const syntax::SyntaxNode& owner, uint32_t field) {
    auto fields = getSyntaxFields(owner.kind);
    if (!fields || field >= fields->size())
        return nullptr;
    auto& desc = (*fields)[field];
    if (!desc.getContainer || desc.nativeType != "SyntaxList<VariableDimensionSyntax>" ||
        desc.kind != SyntaxFieldKind::NodeList)
        return nullptr;
    return static_cast<const DimensionList*>(desc.getContainer(owner));
}

nonstd::expected<DimensionPayload, std::string> captureDimensions(
    const DimensionList& dimensions, std::optional<SyntaxFieldAnchor> anchor,
    function_ref<nonstd::expected<SyntaxId, std::string>(const syntax::SyntaxNode&)> internSyntax) {
    DimensionPayload result;
    if (anchor) {
        if (!anchor->owner || getDimensionField(*anchor->owner, anchor->field) != &dimensions)
            return nonstd::make_unexpected("dimension field anchor does not identify container"s);
        auto owner = internSyntax(*anchor->owner);
        if (!owner)
            return nonstd::make_unexpected(owner.error());
        if (!owner->value)
            return nonstd::make_unexpected("missing dimension owner identity"s);
        result.storage = DimensionPayload::Storage::SyntaxField;
        result.owner = *owner;
        result.field = anchor->field;
    }
    else {
        for (auto dimension : dimensions) {
            if (!dimension)
                return nonstd::make_unexpected("null dimension syntax"s);
            auto id = internSyntax(*dimension);
            if (!id)
                return nonstd::make_unexpected(id.error());
            if (!id->value)
                return nonstd::make_unexpected("missing dimension syntax identity"s);
            result.elements.push_back(*id);
        }
    }
    return result;
}

nonstd::expected<const DimensionList*, std::string> restoreDimensions(
    BumpAllocator& alloc, const DimensionPayload& value,
    function_ref<syntax::SyntaxNode*(SyntaxId)> resolveSyntax, uint64_t maxElements) {
    if (value.storage == DimensionPayload::Storage::SyntaxField) {
        if (!value.owner.value || !value.elements.empty())
            return nonstd::make_unexpected("invalid dimension field payload"s);
        auto owner = resolveSyntax(value.owner);
        auto field = owner ? getDimensionField(*owner, value.field) : nullptr;
        if (!field)
            return nonstd::make_unexpected("missing or incorrectly typed dimension field"s);
        return field;
    }
    if (value.storage != DimensionPayload::Storage::Owned || value.owner.value || value.field ||
        value.elements.size() > maxElements)
        return nonstd::make_unexpected("invalid owned dimension payload or element limit"s);
    std::vector<syntax::VariableDimensionSyntax*> elements;
    elements.reserve(value.elements.size());
    for (auto id : value.elements) {
        auto syntax = id.value ? resolveSyntax(id) : nullptr;
        auto dimension = syntax ? syntax->as_if<syntax::VariableDimensionSyntax>() : nullptr;
        if (!dimension)
            return nonstd::make_unexpected("missing or incorrectly typed dimension syntax"s);
        elements.push_back(dimension);
    }
    return alloc.emplace<DimensionList>(alloc, elements);
}

} // namespace slang::serialization::detail
