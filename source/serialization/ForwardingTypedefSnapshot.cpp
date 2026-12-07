// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "ForwardingTypedefSnapshot.h"

#include "slang/syntax/AllSyntax.h"

namespace slang::serialization::detail {

ForwardingTypedefSnapshot ForwardingTypedefSnapshotAccess::capture(
    const ast::Compilation& compilation, const ast::ForwardingTypedefSymbol& symbol) {
    return {SymbolSnapshotAccess::capture(compilation, symbol), symbol.typeRestriction,
            symbol.visibility, symbol.next};
}

nonstd::expected<ast::ForwardingTypedefSymbol*, std::string> ForwardingTypedefSnapshotAccess::
    restore(ast::Compilation& compilation, const ForwardingTypedefSnapshot& snapshot) {
    if (compilation.isFrozen() || snapshot.common.kind != ast::SymbolKind::ForwardingTypedef)
        return nonstd::make_unexpected("invalid forward typedef restore state"s);
    auto symbol = compilation.emplace<ast::ForwardingTypedefSymbol>(
        "", snapshot.common.location, ast::ForwardTypeRestriction::None);
    auto status = restore(compilation, *symbol, snapshot);
    if (!status)
        return nonstd::make_unexpected(status.error());
    return symbol;
}

nonstd::expected<void, std::string> ForwardingTypedefSnapshotAccess::restore(
    ast::Compilation& compilation, ast::ForwardingTypedefSymbol& symbol,
    const ForwardingTypedefSnapshot& snapshot) {
    if (compilation.isFrozen() || snapshot.common.kind != ast::SymbolKind::ForwardingTypedef ||
        symbol.next || snapshot.next == &symbol ||
        (snapshot.common.syntax &&
         snapshot.common.syntax->kind != syntax::SyntaxKind::ForwardTypedefDeclaration))
        return nonstd::make_unexpected("invalid forward typedef restore state"s);
    switch (snapshot.restriction) {
        case ast::ForwardTypeRestriction::None:
        case ast::ForwardTypeRestriction::Enum:
        case ast::ForwardTypeRestriction::Struct:
        case ast::ForwardTypeRestriction::Union:
        case ast::ForwardTypeRestriction::Class:
        case ast::ForwardTypeRestriction::InterfaceClass:
            break;
        default:
            return nonstd::make_unexpected("invalid forward typedef restriction"s);
    }
    if (snapshot.visibility) {
        switch (*snapshot.visibility) {
            case ast::Visibility::Public:
            case ast::Visibility::Protected:
            case ast::Visibility::Local:
                break;
            default:
                return nonstd::make_unexpected("invalid forward typedef visibility"s);
        }
    }
    if (snapshot.next) {
        if (auto parent = snapshot.next->getParentScope();
            parent && &parent->getCompilation() != &compilation)
            return nonstd::make_unexpected("foreign forward typedef successor"s);
    }
    auto common = SymbolSnapshotAccess::restore(compilation, symbol, snapshot.common);
    if (!common)
        return nonstd::make_unexpected(common.error());
    symbol.typeRestriction = snapshot.restriction;
    symbol.visibility = snapshot.visibility;
    symbol.next = snapshot.next;
    return {};
}

} // namespace slang::serialization::detail
