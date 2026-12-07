// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "ConditionalExpressionSnapshot.h"

#include "slang/ast/Compilation.h"

namespace slang::serialization::detail {
namespace {
bool valid(const ConditionalExpressionSnapshot& snapshot, uint64_t maxConditions) {
    if (snapshot.common.kind != ast::ExpressionKind::ConditionalOp || !snapshot.left ||
        !snapshot.right || snapshot.conditions.size() > maxConditions)
        return false;
    if (snapshot.isConst) {
        for (auto& condition : snapshot.conditions)
            if (condition.pattern)
                return false;
    }
    return true;
}
} // namespace

nonstd::expected<ConditionalExpressionSnapshot, std::string> ConditionalExpressionSnapshotAccess::
    capture(const ast::Compilation& compilation, const ast::ConditionalExpression& expression,
            uint64_t maxConditions) {
    if (expression.conditions.size() > maxConditions)
        return nonstd::make_unexpected("conditional predicate count limit exceeded"s);
    auto common = ExpressionSnapshotAccess::capture(compilation, expression);
    if (!common)
        return nonstd::make_unexpected(common.error());
    ConditionalExpressionSnapshot result{std::move(*common),
                                         &expression.left(),
                                         &expression.right(),
                                         expression.opLoc,
                                         expression.isConst,
                                         expression.isTrue,
                                         {}};
    result.conditions.assign(expression.conditions.begin(), expression.conditions.end());
    if (!valid(result, maxConditions))
        return nonstd::make_unexpected("invalid conditional expression capture state"s);
    return result;
}

nonstd::expected<ast::ConditionalExpression*, std::string> ConditionalExpressionSnapshotAccess::
    restore(ast::Compilation& compilation, const ConditionalExpressionSnapshot& snapshot,
            ast::Expression& left, ast::Expression& right, uint64_t maxConditions) {
    if (compilation.isFrozen() || !snapshot.common.type || snapshot.left != &left ||
        snapshot.right != &right || !valid(snapshot, maxConditions))
        return nonstd::make_unexpected("invalid conditional expression restore state"s);
    auto conditions = compilation.copyFrom(
        std::span<const ast::ConditionalExpression::Condition>(snapshot.conditions));
    auto result = compilation.emplace<ast::ConditionalExpression>(*snapshot.common.type, conditions,
                                                                  snapshot.opLocation, left, right,
                                                                  SourceRange{}, snapshot.isConst,
                                                                  snapshot.isTrue);
    auto common = ExpressionSnapshotAccess::restore(compilation, *result, snapshot.common);
    if (!common)
        return nonstd::make_unexpected(common.error());
    return result;
}

} // namespace slang::serialization::detail
