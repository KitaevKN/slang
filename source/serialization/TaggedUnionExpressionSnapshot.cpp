// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "TaggedUnionExpressionSnapshot.h"

#include "DeclaredTypeSnapshot.h"
#include "TypeSnapshot.h"

#include "slang/ast/Compilation.h"
#include "slang/ast/expressions/MiscExpressions.h"
#include "slang/ast/symbols/VariableSymbols.h"
#include "slang/ast/types/AllTypes.h"

namespace slang::serialization::detail {
namespace {
bool owned(const ast::Compilation& compilation, const ast::FieldSymbol& member) {
    auto scope = member.getParentScope();
    return !scope || &scope->getCompilation() == &compilation;
}
} // namespace

nonstd::expected<TaggedUnionExpressionSnapshot, std::string> TaggedUnionExpressionSnapshotAccess::
    capture(const ast::Compilation& compilation, const ast::TaggedUnionExpression& expression) {
    auto valid = validateTaggedUnionExpression(compilation, expression);
    if (!valid)
        return nonstd::make_unexpected(valid.error());
    auto member = expression.member.as_if<ast::FieldSymbol>();
    if (!member || !owned(compilation, *member))
        return nonstd::make_unexpected("invalid tagged union expression member"s);
    auto common = ExpressionSnapshotAccess::capture(compilation, expression);
    if (!common)
        return nonstd::make_unexpected(common.error());
    return TaggedUnionExpressionSnapshot{std::move(*common), member, expression.valueExpr};
}

nonstd::expected<ast::TaggedUnionExpression*, std::string> TaggedUnionExpressionSnapshotAccess::
    restore(ast::Compilation& compilation, const TaggedUnionExpressionSnapshot& snapshot) {
    if (compilation.isFrozen() || snapshot.common.kind != ast::ExpressionKind::TaggedUnion ||
        !snapshot.common.type || !snapshot.member || !owned(compilation, *snapshot.member))
        return nonstd::make_unexpected("invalid tagged union expression restore state"s);
    auto result = compilation.emplace<ast::TaggedUnionExpression>(*snapshot.common.type,
                                                                  *snapshot.member, snapshot.value,
                                                                  SourceRange{});
    auto common = ExpressionSnapshotAccess::restore(compilation, *result, snapshot.common);
    if (!common)
        return nonstd::make_unexpected(common.error());
    return result;
}

nonstd::expected<void, std::string> validateTaggedUnionExpression(
    const ast::Compilation& compilation, const ast::TaggedUnionExpression& expression) {
    auto member = expression.member.as_if<ast::FieldSymbol>();
    if (!expression.type || !member || !owned(compilation, *member))
        return nonstd::make_unexpected("invalid tagged union expression type or member"s);
    auto type = TypeSnapshotAccess::capture(compilation, *expression.type);
    if (!type || !type->canonical)
        return nonstd::make_unexpected("tagged union expression requires a cached canonical type"s);
    auto canonical = type->canonical;
    bool tagged = false;
    if (auto packed = canonical->as_if<ast::PackedUnionType>())
        tagged = packed->isTagged;
    else if (auto unpacked = canonical->as_if<ast::UnpackedUnionType>())
        tagged = unpacked->isTagged;
    auto parent = member->getParentScope();
    if (!tagged || !parent || &parent->asSymbol() != canonical)
        return nonstd::make_unexpected("tagged union expression field belongs to another type"s);
    if (!expression.valueExpr) {
        auto declared = DeclaredTypeSnapshotAccess::capture(*member->getDeclaredType());
        if (!declared || !declared->type)
            return nonstd::make_unexpected("tagged union void member has no cached type"s);
        auto memberType = TypeSnapshotAccess::capture(compilation, *declared->type);
        if (!memberType || !memberType->canonical ||
            memberType->canonical->kind != ast::SymbolKind::VoidType)
            return nonstd::make_unexpected("tagged union value is missing for a non-void member"s);
    }
    return {};
}

} // namespace slang::serialization::detail
