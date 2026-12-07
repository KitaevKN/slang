// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "ExpressionSnapshot.h"

namespace slang::serialization::detail {

struct ConcatenationSnapshot {
    ExpressionSnapshot common;
    std::vector<const ast::Expression*> operands;
    // Only replication has a count and exactly one concatenation operand.
    const ast::Expression* count = nullptr;
};

struct SLANG_EXPORT ConcatenationSnapshotAccess {
    static nonstd::expected<ConcatenationSnapshot, std::string> capture(
        const ast::Compilation& compilation, const ast::Expression& expression,
        uint64_t maxOperands = 1'000'000);
    static nonstd::expected<ast::Expression*, std::string> restore(
        ast::Compilation& compilation, const ConcatenationSnapshot& snapshot,
        std::span<ast::Expression* const> operands, uint64_t maxOperands = 1'000'000);
};

} // namespace slang::serialization::detail
