// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "ConcatenationSnapshot.h"

#include "slang/ast/Compilation.h"
#include "slang/ast/expressions/OperatorExpressions.h"

namespace slang::serialization::detail {
namespace {
bool valid(const ConcatenationSnapshot& snapshot, uint64_t maxOperands) {
    if (snapshot.operands.size() > maxOperands)
        return false;
    if (snapshot.common.kind == ast::ExpressionKind::Concatenation) {
        if (snapshot.count)
            return false;
    }
    else if (snapshot.common.kind == ast::ExpressionKind::Replication) {
        if (!snapshot.count || snapshot.operands.size() != 1)
            return false;
    }
    else
        return false;
    return std::ranges::all_of(snapshot.operands, [](auto operand) { return operand != nullptr; });
}
} // namespace

nonstd::expected<ConcatenationSnapshot, std::string> ConcatenationSnapshotAccess::capture(
    const ast::Compilation& compilation, const ast::Expression& expression, uint64_t maxOperands) {
    auto common = ExpressionSnapshotAccess::capture(compilation, expression);
    if (!common)
        return nonstd::make_unexpected(common.error());
    ConcatenationSnapshot result{std::move(*common), {}, nullptr};
    if (auto concat = expression.as_if<ast::ConcatenationExpression>()) {
        if (concat->operands().size() > maxOperands)
            return nonstd::make_unexpected("concatenation operand limit exceeded"s);
        result.operands.assign(concat->operands().begin(), concat->operands().end());
    }
    else if (auto replication = expression.as_if<ast::ReplicationExpression>()) {
        result.count = &replication->count();
        result.operands.push_back(&replication->concat());
    }
    if (!valid(result, maxOperands))
        return nonstd::make_unexpected("invalid concatenation capture state"s);
    return result;
}

nonstd::expected<ast::Expression*, std::string> ConcatenationSnapshotAccess::restore(
    ast::Compilation& compilation, const ConcatenationSnapshot& snapshot,
    std::span<ast::Expression* const> operands, uint64_t maxOperands) {
    if (compilation.isFrozen() || !snapshot.common.type || !valid(snapshot, maxOperands) ||
        operands.size() != snapshot.operands.size() ||
        !std::ranges::equal(operands, snapshot.operands))
        return nonstd::make_unexpected("invalid concatenation restore state"s);
    ast::Expression* result;
    if (snapshot.common.kind == ast::ExpressionKind::Concatenation) {
        auto values = compilation.copyFrom(operands);
        result = compilation.emplace<ast::ConcatenationExpression>(*snapshot.common.type, values,
                                                                   SourceRange{});
    }
    else {
        result = compilation.emplace<ast::ReplicationExpression>(*snapshot.common.type,
                                                                 *snapshot.count, *operands.front(),
                                                                 SourceRange{});
    }
    auto common = ExpressionSnapshotAccess::restore(compilation, *result, snapshot.common);
    if (!common)
        return nonstd::make_unexpected(common.error());
    return result;
}

} // namespace slang::serialization::detail
