// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "DimensionRecords.h"
#include "SyntaxSnapshot.h"

#include "slang/syntax/SyntaxFwd.h"
#include "slang/util/Function.h"

namespace slang::serialization::detail {

struct SyntaxFieldAnchor {
    const syntax::SyntaxNode* owner;
    uint32_t field;
};

using DimensionList = syntax::SyntaxList<syntax::VariableDimensionSyntax>;

// Enumerate generated container accessors while collecting the syntax graph to
// identify embedded fields before assigning semantic container ObjectIDs.
SLANG_EXPORT std::optional<SyntaxFieldAnchor> findSyntaxContainer(const syntax::SyntaxNode& owner,
                                                                  const void* container);
SLANG_EXPORT const DimensionList* getDimensionField(const syntax::SyntaxNode& owner,
                                                    uint32_t field);
SLANG_EXPORT nonstd::expected<DimensionPayload, std::string> captureDimensions(
    const DimensionList& dimensions, std::optional<SyntaxFieldAnchor> anchor,
    function_ref<nonstd::expected<SyntaxId, std::string>(const syntax::SyntaxNode&)> internSyntax);
SLANG_EXPORT nonstd::expected<const DimensionList*, std::string> restoreDimensions(
    BumpAllocator& alloc, const DimensionPayload& value,
    function_ref<syntax::SyntaxNode*(SyntaxId)> resolveSyntax, uint64_t maxElements = 1'000'000);

} // namespace slang::serialization::detail
