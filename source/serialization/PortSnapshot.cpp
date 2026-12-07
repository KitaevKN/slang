// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "PortSnapshot.h"

#include "slang/ast/types/Type.h"

namespace slang::serialization::detail {
namespace {
bool validState(const ast::Compilation& compilation, const PortSnapshot& state) {
    if (state.common.kind != ast::SymbolKind::Port ||
        ((state.initializer || state.internalExpr) && !state.type) ||
        (state.internalSymbol && !state.internalSymbol->isValue()))
        return false;
    switch (state.direction) {
        case ast::ArgumentDirection::In:
        case ast::ArgumentDirection::Out:
        case ast::ArgumentDirection::InOut:
        case ast::ArgumentDirection::Ref:
            break;
        default:
            return false;
    }
    for (auto symbol : {state.internalSymbol, static_cast<const ast::Symbol*>(state.type)}) {
        if (!symbol)
            continue;
        if (auto parent = symbol->getParentScope();
            parent && &parent->getCompilation() != &compilation)
            return false;
        if (auto scope = symbol->as_if<ast::Scope>();
            scope && &scope->getCompilation() != &compilation)
            return false;
    }
    return true;
}
} // namespace

nonstd::expected<PortSnapshot, std::string> PortSnapshotAccess::capture(
    const ast::Compilation& compilation, const ast::PortSymbol& port) {
    PortSnapshot result{SymbolSnapshotAccess::capture(compilation, port),
                        port.internalSymbol,
                        port.externalLoc,
                        port.direction,
                        port.isNullPort,
                        port.isAnsiPort,
                        port.type,
                        port.initializer,
                        port.internalExpr,
                        port.initializerSyntax,
                        port.initializerLoc};
    if (!validState(compilation, result))
        return nonstd::make_unexpected("invalid port checkpoint state"s);
    return result;
}

nonstd::expected<void, std::string> PortSnapshotAccess::restore(ast::Compilation& compilation,
                                                                ast::PortSymbol& port,
                                                                const PortSnapshot& snapshot) {
    if (compilation.isFrozen() || !validState(compilation, snapshot) || port.getParentScope() ||
        port.internalSymbol || port.type || port.initializer || port.internalExpr ||
        port.initializerSyntax || port.isNullPort || port.isAnsiPort)
        return nonstd::make_unexpected("invalid or occupied port restore target"s);
    auto common = SymbolSnapshotAccess::restore(compilation, port, snapshot.common);
    if (!common)
        return nonstd::make_unexpected(common.error());
    port.internalSymbol = snapshot.internalSymbol;
    port.externalLoc = snapshot.externalLoc;
    port.direction = snapshot.direction;
    port.isNullPort = snapshot.isNullPort;
    port.isAnsiPort = snapshot.isAnsiPort;
    port.type = snapshot.type;
    port.initializer = snapshot.initializer;
    port.internalExpr = snapshot.internalExpr;
    port.initializerSyntax = snapshot.initializerSyntax;
    port.initializerLoc = snapshot.initializerLoc;
    return {};
}
} // namespace slang::serialization::detail
