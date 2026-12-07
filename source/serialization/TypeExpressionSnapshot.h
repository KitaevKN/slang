// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "ExpressionSnapshot.h"

namespace slang::serialization::detail {

struct TypeExpressionSnapshot {
    ExpressionSnapshot common;
    const ast::Type* targetType = nullptr;
};

struct SLANG_EXPORT TypeExpressionSnapshotAccess {
    static nonstd::expected<TypeExpressionSnapshot, std::string> capture(
        const ast::Compilation& compilation, const ast::Expression& expression);
    static nonstd::expected<ast::Expression*, std::string> restore(
        ast::Compilation& compilation, const TypeExpressionSnapshot& snapshot);
};

} // namespace slang::serialization::detail
