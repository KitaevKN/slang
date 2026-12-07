// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "SymbolSnapshot.h"

#include "slang/ast/symbols/VariableSymbols.h"

namespace slang::serialization::detail {

struct NetSnapshot {
    SymbolSnapshot common;
    const ast::NetType* netType = nullptr;
    ast::NetSymbol::ExpansionHint expansionHint = ast::NetSymbol::None;
    bool isImplicit = false;
    std::optional<const ast::TimingControl*> delay;
};

struct SLANG_EXPORT NetSnapshotAccess {
    static nonstd::expected<NetSnapshot, std::string> capture(const ast::Compilation& compilation,
                                                              const ast::NetSymbol& net);
    static nonstd::expected<ast::NetSymbol*, std::string> allocate(ast::Compilation& compilation,
                                                                   const ast::NetType& netType);
    static nonstd::expected<void, std::string> restore(ast::Compilation& compilation,
                                                       ast::NetSymbol& net,
                                                       const NetSnapshot& snapshot);
    // Allocate with an empty embedded DeclaredType; apply its record and ports later.
    static nonstd::expected<ast::NetSymbol*, std::string> restore(ast::Compilation& compilation,
                                                                  const NetSnapshot& snapshot);
};

} // namespace slang::serialization::detail
