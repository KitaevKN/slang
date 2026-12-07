// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include <expected.hpp>

#include "slang/ast/Expression.h"

namespace slang::ast {
class AttributeSymbol;
}

namespace slang::serialization::detail {

struct ExpressionSnapshot {
    ast::ExpressionKind kind = ast::ExpressionKind::Invalid;
    const ast::Type* type = nullptr;
    const syntax::ExpressionSyntax* syntax = nullptr;
    SourceRange sourceRange;
    // Null means unevaluated; a nonnull invalid ConstantValue retains a cached
    // failure. Both are distinct from a successfully evaluated constant.
    const ConstantValue* constant = nullptr;
    std::vector<const ast::AttributeSymbol*> attributes;
};

struct SLANG_EXPORT ExpressionSnapshotAccess {
    static nonstd::expected<ExpressionSnapshot, std::string> capture(
        const ast::Compilation& compilation, const ast::Expression& expression);
    // The concrete allocation already has its receiving type. Constant and
    // attribute references must point into destination-owned graph storage.
    static nonstd::expected<void, std::string> restore(ast::Compilation& compilation,
                                                       ast::Expression& expression,
                                                       const ExpressionSnapshot& snapshot);
};

} // namespace slang::serialization::detail
