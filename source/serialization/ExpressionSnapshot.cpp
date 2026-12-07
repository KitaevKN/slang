// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "ExpressionSnapshot.h"

#include "ConstructionCounters.h"

#include "slang/ast/Compilation.h"
#include "slang/ast/symbols/AttributeSymbol.h"
#include "slang/ast/types/Type.h"

namespace slang::serialization::detail {
namespace {
bool validKind(ast::ExpressionKind kind) {
    return std::ranges::find(ast::ExpressionKind_traits::values, kind) !=
           ast::ExpressionKind_traits::values.end();
}

bool owned(const ast::Compilation& compilation, const ast::Type& type) {
    if (auto scope = type.as_if<ast::Scope>(); scope && &scope->getCompilation() != &compilation)
        return false;
    auto parent = type.getParentScope();
    return !parent || &parent->getCompilation() == &compilation;
}
} // namespace

nonstd::expected<ExpressionSnapshot, std::string> ExpressionSnapshotAccess::capture(
    const ast::Compilation& compilation, const ast::Expression& expression) {
    if (!validKind(expression.kind) || !owned(compilation, *expression.type))
        return nonstd::make_unexpected("invalid expression kind or type ownership"s);
    auto attributes = compilation.getAttributes(expression);
    return ExpressionSnapshot{expression.kind,          expression.type,
                              expression.syntax,        expression.sourceRange,
                              expression.getConstant(), {attributes.begin(), attributes.end()}};
}

nonstd::expected<void, std::string> ExpressionSnapshotAccess::restore(
    ast::Compilation& compilation, ast::Expression& expression,
    const ExpressionSnapshot& snapshot) {
    if (compilation.isFrozen() || !validKind(snapshot.kind) || expression.kind != snapshot.kind ||
        !snapshot.type || expression.type != snapshot.type || !owned(compilation, *snapshot.type) ||
        expression.syntax || expression.sourceRange != SourceRange{} || expression.getConstant() ||
        !compilation.getAttributes(expression).empty())
        return nonstd::make_unexpected("invalid common expression restore target"s);
    for (auto attribute : snapshot.attributes) {
        if (!attribute || attribute->kind != ast::SymbolKind::Attribute)
            return nonstd::make_unexpected("invalid expression attribute"s);
        if (auto parent = attribute->getParentScope();
            parent && &parent->getCompilation() != &compilation)
            return nonstd::make_unexpected("foreign expression attribute"s);
    }
    auto attributes = compilation.copyFrom(
        std::span<const ast::AttributeSymbol* const>(snapshot.attributes));
    expression.syntax = snapshot.syntax;
    expression.sourceRange = snapshot.sourceRange;
    expression.constant = snapshot.constant;
    if (!attributes.empty())
        compilation.setAttributes(expression, attributes);
    SLANG_NOTE_CONSTRUCTION(RestoredExpression);
    return {};
}

} // namespace slang::serialization::detail
