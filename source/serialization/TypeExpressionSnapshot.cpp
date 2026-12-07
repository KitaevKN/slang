// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "TypeExpressionSnapshot.h"

#include "slang/ast/Compilation.h"
#include "slang/ast/expressions/MiscExpressions.h"
#include "slang/ast/types/Type.h"

namespace slang::serialization::detail {
namespace {
bool valid(const ast::Compilation& compilation, const TypeExpressionSnapshot& snapshot) {
    if (snapshot.common.constant && *snapshot.common.constant)
        return false;
    if (snapshot.common.kind == ast::ExpressionKind::DataType)
        return !snapshot.targetType;
    if (snapshot.common.kind != ast::ExpressionKind::TypeReference || !snapshot.targetType)
        return false;
    auto& type = *snapshot.targetType;
    if (auto scope = type.as_if<ast::Scope>(); scope && &scope->getCompilation() != &compilation)
        return false;
    auto parent = type.getParentScope();
    return !parent || &parent->getCompilation() == &compilation;
}
} // namespace

nonstd::expected<TypeExpressionSnapshot, std::string> TypeExpressionSnapshotAccess::capture(
    const ast::Compilation& compilation, const ast::Expression& expression) {
    auto common = ExpressionSnapshotAccess::capture(compilation, expression);
    if (!common)
        return nonstd::make_unexpected(common.error());
    TypeExpressionSnapshot result{std::move(*common), nullptr};
    if (auto ref = expression.as_if<ast::TypeReferenceExpression>())
        result.targetType = &ref->targetType;
    if (!valid(compilation, result))
        return nonstd::make_unexpected("invalid type expression capture state"s);
    return result;
}

nonstd::expected<ast::Expression*, std::string> TypeExpressionSnapshotAccess::restore(
    ast::Compilation& compilation, const TypeExpressionSnapshot& snapshot) {
    if (compilation.isFrozen() || !snapshot.common.type || !valid(compilation, snapshot))
        return nonstd::make_unexpected("invalid type expression restore state"s);
    ast::Expression* result;
    if (snapshot.common.kind == ast::ExpressionKind::DataType)
        result = compilation.emplace<ast::DataTypeExpression>(*snapshot.common.type, SourceRange{});
    else
        result = compilation.emplace<ast::TypeReferenceExpression>(*snapshot.common.type,
                                                                   *snapshot.targetType,
                                                                   SourceRange{});
    auto common = ExpressionSnapshotAccess::restore(compilation, *result, snapshot.common);
    if (!common)
        return nonstd::make_unexpected(common.error());
    return result;
}

} // namespace slang::serialization::detail
