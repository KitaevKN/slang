// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include <expected.hpp>

#include "slang/ast/types/DeclaredType.h"

namespace slang::serialization::detail {

struct DeclaredTypeSnapshot {
    enum class InitializerState { Unresolved, Absent, Expression };
    const ast::Symbol* parent = nullptr;
    const ast::Type* type = nullptr;
    const syntax::DataTypeSyntax* typeSyntax = nullptr;
    const ast::DeclaredType* link = nullptr;
    bool hasLink = false;
    const syntax::SyntaxList<syntax::VariableDimensionSyntax>* dimensions = nullptr;
    InitializerState initializerState = InitializerState::Unresolved;
    const ast::Expression* initializer = nullptr;
    const syntax::ExpressionSyntax* initializerSyntax = nullptr;
    SourceLocation initializerLocation;
    bitmask<ast::DeclaredTypeFlags> flags;
    uint32_t overrideIndex = 0;
};

struct SLANG_EXPORT DeclaredTypeSnapshotAccess {
    static nonstd::expected<DeclaredTypeSnapshot, std::string> capture(
        const ast::DeclaredType& type);
    // Restores an existing embedded DeclaredType without resolving it. References
    // must be remapped first; link cycle/depth checks belong to graph validation.
    static nonstd::expected<void, std::string> restore(ast::DeclaredType& type,
                                                       const DeclaredTypeSnapshot& snapshot);
};

} // namespace slang::serialization::detail
