// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "ConversionExpressionSnapshot.h"

#include "slang/ast/Compilation.h"
#include "slang/ast/expressions/ConversionExpression.h"

namespace slang::serialization::detail {

nonstd::expected<ConversionExpressionSnapshot, std::string> ConversionExpressionSnapshotAccess::
    capture(const ast::Compilation& compilation, const ast::ConversionExpression& expression) {
    auto common = ExpressionSnapshotAccess::capture(compilation, expression);
    if (!common)
        return nonstd::make_unexpected(common.error());
    if (std::ranges::find(ast::ConversionKind_traits::values, expression.conversionKind) ==
        ast::ConversionKind_traits::values.end())
        return nonstd::make_unexpected("unknown native conversion kind"s);
    return ConversionExpressionSnapshot{std::move(*common), expression.conversionKind,
                                        &expression.operand(), expression.isConstCast,
                                        expression.implicitOpRange};
}

nonstd::expected<ast::ConversionExpression*, std::string> ConversionExpressionSnapshotAccess::
    restore(ast::Compilation& compilation, const ConversionExpressionSnapshot& snapshot,
            ast::Expression& operand) {
    if (compilation.isFrozen() || snapshot.common.kind != ast::ExpressionKind::Conversion ||
        !snapshot.common.type || snapshot.operand != &operand ||
        std::ranges::find(ast::ConversionKind_traits::values, snapshot.conversionKind) ==
            ast::ConversionKind_traits::values.end())
        return nonstd::make_unexpected("invalid conversion expression restore state"s);
    auto expression = compilation.emplace<ast::ConversionExpression>(*snapshot.common.type,
                                                                     snapshot.conversionKind,
                                                                     operand, SourceRange{});
    expression->isConstCast = snapshot.isConstCast;
    expression->implicitOpRange = snapshot.implicitOpRange;
    auto common = ExpressionSnapshotAccess::restore(compilation, *expression, snapshot.common);
    if (!common)
        return nonstd::make_unexpected(common.error());
    return expression;
}

} // namespace slang::serialization::detail
