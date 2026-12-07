// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "ExpressionSnapshot.h"

namespace slang::ast {
class MemberAccessExpression;
}

namespace slang::serialization::detail {

struct MemberAccessExpressionSnapshot {
    ExpressionSnapshot common;
    const ast::Expression* value = nullptr;
    const ast::Symbol* member = nullptr;
};

struct SLANG_EXPORT MemberAccessExpressionSnapshotAccess {
    static nonstd::expected<MemberAccessExpressionSnapshot, std::string> capture(
        const ast::Compilation& compilation, const ast::MemberAccessExpression& expression);
    static nonstd::expected<ast::MemberAccessExpression*, std::string> restore(
        ast::Compilation& compilation, const MemberAccessExpressionSnapshot& snapshot,
        ast::Expression& value);
};

// Run after scope and declared-type fixups, without forcing any lazy type lookup.
SLANG_EXPORT nonstd::expected<void, std::string> validateMemberAccessExpression(
    const ast::Compilation& compilation, const ast::MemberAccessExpression& expression);

} // namespace slang::serialization::detail
