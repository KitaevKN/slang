// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "MemberAccessExpressionSnapshot.h"

#include "TypeSnapshot.h"

#include "slang/ast/Compilation.h"
#include "slang/ast/expressions/SelectExpressions.h"
#include "slang/ast/types/Type.h"

namespace slang::serialization::detail {
namespace {
bool validMember(const ast::Compilation& compilation, const ast::Symbol& member) {
    if (auto parent = member.getParentScope(); parent && &parent->getCompilation() != &compilation)
        return false;
    if (member.isValue())
        return true;
    switch (member.kind) {
        case ast::SymbolKind::ConstraintBlock:
        case ast::SymbolKind::Coverpoint:
        case ast::SymbolKind::CoverCross:
        case ast::SymbolKind::CoverageBin:
            return true;
        default:
            return false;
    }
}
} // namespace

nonstd::expected<MemberAccessExpressionSnapshot, std::string> MemberAccessExpressionSnapshotAccess::
    capture(const ast::Compilation& compilation, const ast::MemberAccessExpression& expression) {
    auto valid = validateMemberAccessExpression(compilation, expression);
    if (!valid)
        return nonstd::make_unexpected(valid.error());
    auto common = ExpressionSnapshotAccess::capture(compilation, expression);
    if (!common)
        return nonstd::make_unexpected(common.error());
    return MemberAccessExpressionSnapshot{std::move(*common), &expression.value(),
                                          &expression.member};
}

nonstd::expected<ast::MemberAccessExpression*, std::string> MemberAccessExpressionSnapshotAccess::
    restore(ast::Compilation& compilation, const MemberAccessExpressionSnapshot& snapshot,
            ast::Expression& value) {
    if (compilation.isFrozen() || snapshot.common.kind != ast::ExpressionKind::MemberAccess ||
        !snapshot.common.type || snapshot.value != &value || !snapshot.member ||
        !validMember(compilation, *snapshot.member))
        return nonstd::make_unexpected("invalid member access expression restore state"s);
    auto result = compilation.emplace<ast::MemberAccessExpression>(*snapshot.common.type, value,
                                                                   *snapshot.member, SourceRange{});
    auto common = ExpressionSnapshotAccess::restore(compilation, *result, snapshot.common);
    if (!common)
        return nonstd::make_unexpected(common.error());
    return result;
}

nonstd::expected<void, std::string> validateMemberAccessExpression(
    const ast::Compilation& compilation, const ast::MemberAccessExpression& expression) {
    if (!expression.type || !expression.value().type ||
        !validMember(compilation, expression.member))
        return nonstd::make_unexpected("invalid member access expression type or member"s);
    if (expression.member.kind == ast::SymbolKind::Field) {
        auto type = TypeSnapshotAccess::capture(compilation, *expression.value().type);
        if (!type || !type->canonical)
            return nonstd::make_unexpected("member access requires a cached canonical value type"s);
        auto parent = expression.member.getParentScope();
        if (!parent || &parent->asSymbol() != type->canonical)
            return nonstd::make_unexpected("member access field belongs to another type"s);
    }
    return {};
}

} // namespace slang::serialization::detail
