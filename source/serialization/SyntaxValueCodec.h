// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "SyntaxRecords.h"
#include "SyntaxSnapshot.h"

#include "slang/util/Function.h"

namespace slang::serialization::detail {

SLANG_EXPORT nonstd::expected<SyntaxPayload, std::string> encodeSyntaxValue(
    const SyntaxSnapshot& snapshot,
    function_ref<nonstd::expected<SyntaxId, std::string>(const syntax::SyntaxNode&)> internSyntax,
    function_ref<nonstd::expected<TokenId, std::string>(parsing::Token)> internToken);

// Resolves child edges and constructs one native node. The graph reader must
// validate cycles, common parent/enum metadata and global budgets separately.
// The node's own parent is installed by the graph reader after all nodes exist.
SLANG_EXPORT nonstd::expected<syntax::SyntaxNode*, std::string> restoreSyntaxValue(
    BumpAllocator& alloc, const SyntaxPayload& value,
    function_ref<nonstd::expected<syntax::SyntaxNode*, std::string>(SyntaxId)> resolveSyntax,
    function_ref<nonstd::expected<parsing::Token, std::string>(TokenId)> resolveToken);

} // namespace slang::serialization::detail
