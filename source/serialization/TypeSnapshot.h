// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "SymbolSnapshot.h"

#include "slang/ast/types/Type.h"

namespace slang::serialization::detail {

struct TypeSnapshot {
    SymbolSnapshot common;
    const ast::Type* canonical = nullptr;
};

// Captures the raw canonical cache without resolving aliases. For non-alias types
// canonical is the type itself and must be remapped to the destination allocation.
struct SLANG_EXPORT TypeSnapshotAccess {
    static nonstd::expected<TypeSnapshot, std::string> capture(const ast::Compilation& compilation,
                                                               const ast::Type& type);
    static nonstd::expected<void, std::string> restore(ast::Compilation& compilation,
                                                       ast::Type& type,
                                                       const TypeSnapshot& snapshot);
};

} // namespace slang::serialization::detail
