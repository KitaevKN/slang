// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "ExpressionSnapshot.h"

namespace slang::ast {
class ConversionExpression;
}

namespace slang::serialization::detail {

struct ConversionExpressionSnapshot {
    ExpressionSnapshot common;
    ast::ConversionKind conversionKind = ast::ConversionKind::Implicit;
    const ast::Expression* operand = nullptr;
    bool isConstCast = false;
    SourceRange implicitOpRange;
};

struct SLANG_EXPORT ConversionExpressionSnapshotAccess {
    static nonstd::expected<ConversionExpressionSnapshot, std::string> capture(
        const ast::Compilation& compilation, const ast::ConversionExpression& expression);
    // The mutable operand comes from the receiving expression identity table.
    static nonstd::expected<ast::ConversionExpression*, std::string> restore(
        ast::Compilation& compilation, const ConversionExpressionSnapshot& snapshot,
        ast::Expression& operand);
};

} // namespace slang::serialization::detail
