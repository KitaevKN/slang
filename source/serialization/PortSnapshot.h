// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "SymbolSnapshot.h"

#include "slang/ast/symbols/PortSymbols.h"

namespace slang::serialization::detail {
struct PortSnapshot {
    SymbolSnapshot common;
    const ast::Symbol* internalSymbol = nullptr;
    SourceLocation externalLoc;
    ast::ArgumentDirection direction = ast::ArgumentDirection::InOut;
    bool isNullPort = false;
    bool isAnsiPort = false;
    const ast::Type* type = nullptr;
    const ast::Expression* initializer = nullptr;
    const ast::Expression* internalExpr = nullptr;
    const syntax::ExpressionSyntax* initializerSyntax = nullptr;
    SourceLocation initializerLoc;
};

// Capture only at a quiescent checkpoint: native port binding has no separate
// in-progress flag. Never call the lazy type / expression accessors here.
struct SLANG_EXPORT PortSnapshotAccess {
    static nonstd::expected<PortSnapshot, std::string> capture(const ast::Compilation& compilation,
                                                               const ast::PortSymbol& port);
    // Allocate PortSymbol with empty name/location and false isAnsiPort, then
    // fix fields here. Parent/index and value backreferences are separate phases.
    static nonstd::expected<void, std::string> restore(ast::Compilation& compilation,
                                                       ast::PortSymbol& port,
                                                       const PortSnapshot& snapshot);
};
} // namespace slang::serialization::detail
