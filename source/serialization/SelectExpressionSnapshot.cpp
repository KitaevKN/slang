// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "SelectExpressionSnapshot.h"

#include "slang/ast/Compilation.h"
#include "slang/ast/expressions/SelectExpressions.h"

namespace slang::serialization::detail {
namespace {
bool valid(const SelectExpressionSnapshot& snapshot) {
    if (!snapshot.value || !snapshot.left)
        return false;
    if (snapshot.common.kind == ast::ExpressionKind::ElementSelect)
        return !snapshot.right && snapshot.selectionKind == ast::RangeSelectionKind::Simple;
    if (snapshot.common.kind != ast::ExpressionKind::RangeSelect || !snapshot.right)
        return false;
    switch (snapshot.selectionKind) {
        case ast::RangeSelectionKind::Simple:
        case ast::RangeSelectionKind::IndexedUp:
        case ast::RangeSelectionKind::IndexedDown:
            return true;
        default:
            return false;
    }
}
} // namespace

nonstd::expected<SelectExpressionSnapshot, std::string> SelectExpressionSnapshotAccess::capture(
    const ast::Compilation& compilation, const ast::Expression& expression) {
    auto common = ExpressionSnapshotAccess::capture(compilation, expression);
    if (!common)
        return nonstd::make_unexpected(common.error());
    SelectExpressionSnapshot result;
    result.common = std::move(*common);
    if (auto element = expression.as_if<ast::ElementSelectExpression>()) {
        result.value = &element->value();
        result.left = &element->selector();
        result.warned = element->warnedAboutIndex;
    }
    else if (auto range = expression.as_if<ast::RangeSelectExpression>()) {
        result.value = &range->value();
        result.left = &range->left();
        result.right = &range->right();
        result.selectionKind = range->getSelectionKind();
        result.warned = range->warnedAboutRange;
    }
    if (!valid(result))
        return nonstd::make_unexpected("invalid select expression capture state"s);
    return result;
}

nonstd::expected<ast::Expression*, std::string> SelectExpressionSnapshotAccess::restore(
    ast::Compilation& compilation, const SelectExpressionSnapshot& snapshot,
    ast::Expression& value) {
    if (compilation.isFrozen() || !snapshot.common.type || snapshot.value != &value ||
        !valid(snapshot))
        return nonstd::make_unexpected("invalid select expression restore state"s);
    ast::Expression* result;
    if (snapshot.common.kind == ast::ExpressionKind::ElementSelect) {
        auto element = compilation.emplace<ast::ElementSelectExpression>(*snapshot.common.type,
                                                                         value, *snapshot.left,
                                                                         SourceRange{});
        element->warnedAboutIndex = snapshot.warned;
        result = element;
    }
    else {
        auto range = compilation.emplace<ast::RangeSelectExpression>(
            snapshot.selectionKind, *snapshot.common.type, value, *snapshot.left, *snapshot.right,
            SourceRange{});
        range->warnedAboutRange = snapshot.warned;
        result = range;
    }
    auto common = ExpressionSnapshotAccess::restore(compilation, *result, snapshot.common);
    if (!common)
        return nonstd::make_unexpected(common.error());
    return result;
}

} // namespace slang::serialization::detail
