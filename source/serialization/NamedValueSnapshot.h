// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "ExpressionSnapshot.h"

namespace slang::ast {
class NamedValueExpression;
class ValueSymbol;
} // namespace slang::ast

namespace slang::serialization::detail {

struct NamedValueSnapshot {
    ExpressionSnapshot common;
    const ast::ValueSymbol* symbol = nullptr;
};

struct SLANG_EXPORT NamedValueSnapshotAccess {
    static nonstd::expected<NamedValueSnapshot, std::string> capture(
        const ast::Compilation& compilation, const ast::NamedValueExpression& expression);
    static nonstd::expected<ast::NamedValueExpression*, std::string> restore(
        ast::Compilation& compilation, const NamedValueSnapshot& snapshot);
};

} // namespace slang::serialization::detail
