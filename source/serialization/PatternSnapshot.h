// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include <expected.hpp>
#include <variant>
#include <vector>

#include "slang/ast/Patterns.h"

namespace slang::serialization::detail {

struct PatternSnapshot {
    struct Invalid {
        const ast::Pattern* child = nullptr;
    };
    struct Constant {
        const ast::Expression* expression = nullptr;
    };
    struct Variable {
        const ast::PatternVarSymbol* variable = nullptr;
    };
    struct Tagged {
        const ast::FieldSymbol* member = nullptr;
        const ast::Pattern* pattern = nullptr;
    };
    using Structure = std::vector<ast::StructurePattern::FieldPattern>;

    ast::PatternKind kind = ast::PatternKind::Invalid;
    const syntax::SyntaxNode* syntax = nullptr;
    SourceRange sourceRange;
    std::variant<std::monostate, Invalid, Constant, Variable, Tagged, Structure> value = Invalid{};
};

struct SLANG_EXPORT PatternSnapshotAccess {
    static nonstd::expected<PatternSnapshot, std::string> capture(const ast::Pattern& pattern,
                                                                  uint64_t maxFields = 1'000'000);
    // Referenced expressions, symbols and child patterns already belong to the receiver.
    static nonstd::expected<ast::Pattern*, std::string> restore(ast::Compilation& compilation,
                                                                const PatternSnapshot& snapshot,
                                                                uint64_t maxFields = 1'000'000);
};

} // namespace slang::serialization::detail
