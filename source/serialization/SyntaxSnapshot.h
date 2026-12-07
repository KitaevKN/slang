// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include <expected.hpp>
#include <vector>

#include "slang/syntax/SyntaxNode.h"

namespace slang::serialization::detail {

enum class SyntaxFieldKind { Token, Node, OptionalNode, TokenList, NodeList, SeparatedList };

struct SyntaxFieldDescriptor {
    std::string_view name;
    SyntaxFieldKind kind;
    bool (*acceptsNode)(syntax::SyntaxKind);
    std::string_view nativeType;
    const void* (*getContainer)(const syntax::SyntaxNode&);
};

SLANG_EXPORT std::optional<std::span<const SyntaxFieldDescriptor>> getSyntaxFields(
    syntax::SyntaxKind kind);
SLANG_EXPORT std::string_view getSyntaxSchemaDigest();

struct SyntaxFieldSnapshot {
    std::string_view name;
    std::vector<syntax::ConstTokenOrSyntax> children;
};

// Borrowed graph edges, grouped by the declared field rather than flattened.
// The graph writer must assign identities before producer storage is released.
struct SyntaxSnapshot {
    syntax::SyntaxKind kind;
    const syntax::SyntaxNode* parent = nullptr;
    bool containsEnum = false;
    std::vector<SyntaxFieldSnapshot> fields;
};

SLANG_EXPORT nonstd::expected<SyntaxSnapshot, std::string> captureSyntax(
    const syntax::SyntaxNode& original);

// All children must already belong to the receiving graph. Validation precedes
// allocation and constructor parent updates. The graph reader fixes the root's
// own parent separately and validates parent consistency before publication.
SLANG_EXPORT nonstd::expected<syntax::SyntaxNode*, std::string> restoreSyntax(
    BumpAllocator& alloc, syntax::SyntaxKind kind, bool containsEnum,
    std::span<const std::vector<syntax::TokenOrSyntax>> fields);

} // namespace slang::serialization::detail
