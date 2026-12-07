// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "ExpressionSnapshot.h"

#include "slang/ast/expressions/OperatorExpressions.h"

namespace slang::serialization::detail {

struct ConditionalExpressionSnapshot {
    ExpressionSnapshot common;
    const ast::Expression* left = nullptr;
    const ast::Expression* right = nullptr;
    SourceLocation opLocation;
    bool isConst = false;
    bool isTrue = false;
    std::vector<ast::ConditionalExpression::Condition> conditions;
};

struct SLANG_EXPORT ConditionalExpressionSnapshotAccess {
    static nonstd::expected<ConditionalExpressionSnapshot, std::string> capture(
        const ast::Compilation& compilation, const ast::ConditionalExpression& expression,
        uint64_t maxConditions = 1'000'000);
    // Mutable branch references must come from the receiving identity table.
    static nonstd::expected<ast::ConditionalExpression*, std::string> restore(
        ast::Compilation& compilation, const ConditionalExpressionSnapshot& snapshot,
        ast::Expression& left, ast::Expression& right, uint64_t maxConditions = 1'000'000);
};

} // namespace slang::serialization::detail
