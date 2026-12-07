// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "ExpressionSnapshot.h"

namespace slang::serialization::detail {

struct SelectExpressionSnapshot {
    ExpressionSnapshot common;
    const ast::Expression* value = nullptr;
    const ast::Expression* left = nullptr;
    const ast::Expression* right = nullptr;
    ast::RangeSelectionKind selectionKind = ast::RangeSelectionKind::Simple;
    bool warned = false;
};

struct SLANG_EXPORT SelectExpressionSnapshotAccess {
    static nonstd::expected<SelectExpressionSnapshot, std::string> capture(
        const ast::Compilation& compilation, const ast::Expression& expression);
    static nonstd::expected<ast::Expression*, std::string> restore(
        ast::Compilation& compilation, const SelectExpressionSnapshot& snapshot,
        ast::Expression& value);
};

} // namespace slang::serialization::detail
