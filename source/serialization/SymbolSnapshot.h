// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include <expected.hpp>

#include "slang/ast/Compilation.h"

namespace slang::serialization::detail {

// Common state of a freshly allocated symbol. Parent/index/sibling ownership is
// restored by ScopeSnapshot, or by the definition factory for non-member symbols.
struct SymbolSnapshot {
    ast::SymbolKind kind = ast::SymbolKind::Unknown;
    std::string name;
    SourceLocation location;
    const syntax::SyntaxNode* syntax = nullptr;
    std::vector<const ast::AttributeSymbol*> attributes;
};

struct SLANG_EXPORT SymbolSnapshotAccess {
    static SymbolSnapshot capture(const ast::Compilation& compilation, const ast::Symbol& symbol);
    // Use before publishing the symbol in name indexes. Attribute edges must
    // designate restored objects; attribute expressions are never evaluated here.
    static nonstd::expected<void, std::string> restore(ast::Compilation& compilation,
                                                       ast::Symbol& symbol,
                                                       const SymbolSnapshot& snapshot);
};

} // namespace slang::serialization::detail
