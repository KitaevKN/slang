// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "SymbolSnapshot.h"

#include "slang/ast/types/NetType.h"

namespace slang::serialization::detail {

struct NetTypeSnapshot {
    SymbolSnapshot common;
    std::optional<const ast::SubroutineSymbol*> resolver;
    std::optional<const ast::NetType*> aliasTarget;
};

struct SLANG_EXPORT NetTypeSnapshotAccess {
    // Builtin net types use their canonical builtin identities, not this factory.
    static nonstd::expected<NetTypeSnapshot, std::string> capture(
        const ast::Compilation& compilation, const ast::NetType& type);
    static nonstd::expected<ast::NetType*, std::string> restore(ast::Compilation& compilation,
                                                                const NetTypeSnapshot& snapshot);
    // Fix up a preallocated user-defined net type before scope publication. The
    // embedded DeclaredType is restored independently; alias cycles require graph validation.
    static nonstd::expected<void, std::string> restore(ast::Compilation& compilation,
                                                       ast::NetType& type,
                                                       const NetTypeSnapshot& snapshot);
};

} // namespace slang::serialization::detail
