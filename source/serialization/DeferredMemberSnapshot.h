// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "SymbolSnapshot.h"

namespace slang::serialization::detail {

struct DeferredMemberSnapshot {
    SymbolSnapshot common;
    const syntax::SyntaxNode* node = nullptr;
};

// Implemented in Scope.cpp, which owns the private DeferredMemberSymbol class.
struct SLANG_EXPORT DeferredMemberSnapshotAccess {
    static nonstd::expected<DeferredMemberSnapshot, std::string> capture(
        const ast::Compilation& compilation, const ast::Symbol& symbol);
    static nonstd::expected<ast::Symbol*, std::string> allocate(ast::Compilation& compilation,
                                                                const syntax::SyntaxNode& node);
    static nonstd::expected<void, std::string> restore(ast::Compilation& compilation,
                                                       ast::Symbol& symbol,
                                                       const DeferredMemberSnapshot& snapshot);
    // Does not call Scope::addMembers/addDeferredMembers or countMembers. The
    // enclosing ScopeSnapshot restores the original reserved SymbolIndex interval.
    static nonstd::expected<ast::Symbol*, std::string> restore(
        ast::Compilation& compilation, const DeferredMemberSnapshot& snapshot);
};

} // namespace slang::serialization::detail
