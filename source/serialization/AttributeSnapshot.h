// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include <expected.hpp>

#include "slang/ast/symbols/AttributeSymbol.h"

namespace slang::serialization::detail {

struct AttributeSnapshot {
    std::string name;
    SourceLocation location;
    const syntax::SyntaxNode* syntax = nullptr;
    const ast::Symbol* symbol = nullptr;
    const ast::Scope* scope = nullptr;
    const syntax::ExpressionSyntax* expression = nullptr;
    const ConstantValue* value = nullptr;
    ast::LookupLocation lookupLocation;
};

struct SLANG_EXPORT AttributeSnapshotAccess {
    // Reads cached or deferred state without AttributeSymbol::getValue().
    static AttributeSnapshot capture(const ast::AttributeSymbol& attribute);
    // Allocate an inert identity before any graph references are resolved.
    static nonstd::expected<ast::AttributeSymbol*, std::string> allocate(
        ast::Compilation& compilation);
    static nonstd::expected<void, std::string> restore(ast::Compilation& compilation,
                                                       ast::AttributeSymbol& attribute,
                                                       const AttributeSnapshot& snapshot);
    // All edges, including any cached ConstantValue, refer to destination storage.
    static nonstd::expected<ast::AttributeSymbol*, std::string> restore(
        ast::Compilation& compilation, const AttributeSnapshot& snapshot);
};

} // namespace slang::serialization::detail
