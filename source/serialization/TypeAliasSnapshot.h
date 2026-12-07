// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "TypeSnapshot.h"

#include "slang/ast/types/AllTypes.h"

namespace slang::serialization::detail {

struct TypeAliasSnapshot {
    TypeSnapshot type;
    ast::Visibility visibility = ast::Visibility::Public;
    const ast::ForwardingTypedefSymbol* firstForward = nullptr;
    bool declaredInterfaceBased = false;
};

struct SLANG_EXPORT TypeAliasSnapshotAccess {
    static nonstd::expected<TypeAliasSnapshot, std::string> capture(
        const ast::Compilation& compilation, const ast::TypeAliasType& type);
    // Referents must be receiving-graph objects. Embedded targetType, scope linkage
    // and the forward-declaration chain are restored by their own graph phases.
    static nonstd::expected<ast::TypeAliasType*, std::string> restore(
        ast::Compilation& compilation, const TypeAliasSnapshot& snapshot);
    // Apply after the graph allocator has registered a fresh native TypeAliasType.
    // This preserves references to that allocation and never replaces targetType.
    static nonstd::expected<void, std::string> restore(ast::Compilation& compilation,
                                                       ast::TypeAliasType& type,
                                                       const TypeAliasSnapshot& snapshot);
};

} // namespace slang::serialization::detail
