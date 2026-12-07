// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "NamedValueSnapshot.h"

#include "slang/ast/Compilation.h"
#include "slang/ast/expressions/MiscExpressions.h"

namespace slang::ast {

NamedValueExpression::NamedValueExpression(const ValueSymbol& symbol, const Type& type,
                                           RestoreTag) :
    ValueExpressionBase(ExpressionKind::NamedValue, symbol, type, SourceRange{}) {
}

} // namespace slang::ast

namespace slang::serialization::detail {
namespace {
bool owned(const ast::Compilation& compilation, const ast::ValueSymbol& symbol) {
    auto scope = symbol.getParentScope();
    return !scope || &scope->getCompilation() == &compilation;
}
} // namespace

nonstd::expected<NamedValueSnapshot, std::string> NamedValueSnapshotAccess::capture(
    const ast::Compilation& compilation, const ast::NamedValueExpression& expression) {
    if (!owned(compilation, expression.symbol))
        return nonstd::make_unexpected("foreign named value symbol"s);
    auto common = ExpressionSnapshotAccess::capture(compilation, expression);
    if (!common)
        return nonstd::make_unexpected(common.error());
    return NamedValueSnapshot{std::move(*common), &expression.symbol};
}

nonstd::expected<ast::NamedValueExpression*, std::string> NamedValueSnapshotAccess::restore(
    ast::Compilation& compilation, const NamedValueSnapshot& snapshot) {
    if (compilation.isFrozen() || snapshot.common.kind != ast::ExpressionKind::NamedValue ||
        !snapshot.common.type || !snapshot.symbol || !owned(compilation, *snapshot.symbol))
        return nonstd::make_unexpected("invalid named value restore state"s);
    using Expression = ast::NamedValueExpression;
    static_assert(std::is_trivially_destructible_v<Expression>);
    auto result = new (compilation.allocate(sizeof(Expression), alignof(Expression)))
        Expression(*snapshot.symbol, *snapshot.common.type, Expression::RestoreTag{});
    auto common = ExpressionSnapshotAccess::restore(compilation, *result, snapshot.common);
    if (!common)
        return nonstd::make_unexpected(common.error());
    return result;
}

} // namespace slang::serialization::detail
