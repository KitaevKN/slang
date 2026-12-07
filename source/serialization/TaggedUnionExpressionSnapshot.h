// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "ExpressionSnapshot.h"

namespace slang::ast {
class FieldSymbol;
class TaggedUnionExpression;
} // namespace slang::ast

namespace slang::serialization::detail {

struct TaggedUnionExpressionSnapshot {
    ExpressionSnapshot common;
    const ast::FieldSymbol* member = nullptr;
    const ast::Expression* value = nullptr;
};

struct SLANG_EXPORT TaggedUnionExpressionSnapshotAccess {
    static nonstd::expected<TaggedUnionExpressionSnapshot, std::string> capture(
        const ast::Compilation& compilation, const ast::TaggedUnionExpression& expression);
    static nonstd::expected<ast::TaggedUnionExpression*, std::string> restore(
        ast::Compilation& compilation, const TaggedUnionExpressionSnapshot& snapshot);
};

// Requires completed type, declared-type and local-scope fixups. Reads raw caches only.
SLANG_EXPORT nonstd::expected<void, std::string> validateTaggedUnionExpression(
    const ast::Compilation& compilation, const ast::TaggedUnionExpression& expression);

} // namespace slang::serialization::detail
