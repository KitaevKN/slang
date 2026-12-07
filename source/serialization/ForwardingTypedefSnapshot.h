// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "SymbolSnapshot.h"

#include "slang/ast/types/AllTypes.h"

namespace slang::serialization::detail {

struct ForwardingTypedefSnapshot {
    SymbolSnapshot common;
    ast::ForwardTypeRestriction restriction = ast::ForwardTypeRestriction::None;
    std::optional<ast::Visibility> visibility;
    const ast::ForwardingTypedefSymbol* next = nullptr;
};

struct SLANG_EXPORT ForwardingTypedefSnapshotAccess {
    static ForwardingTypedefSnapshot capture(const ast::Compilation& compilation,
                                             const ast::ForwardingTypedefSymbol& symbol);
    static nonstd::expected<ast::ForwardingTypedefSymbol*, std::string> restore(
        ast::Compilation& compilation, const ForwardingTypedefSnapshot& snapshot);
    // Apply after allocation and referent resolution, before scope publication.
    // Chain cycles and cross-provider ownership require whole-graph validation.
    static nonstd::expected<void, std::string> restore(ast::Compilation& compilation,
                                                       ast::ForwardingTypedefSymbol& symbol,
                                                       const ForwardingTypedefSnapshot& snapshot);
};

} // namespace slang::serialization::detail
