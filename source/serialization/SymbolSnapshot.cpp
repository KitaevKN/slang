// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "SymbolSnapshot.h"

#include "ConstructionCounters.h"

#include "slang/ast/symbols/AttributeSymbol.h"

namespace slang::serialization::detail {

SymbolSnapshot SymbolSnapshotAccess::capture(const ast::Compilation& compilation,
                                             const ast::Symbol& symbol) {
    auto attributes = compilation.getAttributes(symbol);
    return {symbol.kind,
            std::string(symbol.name),
            symbol.location,
            symbol.getSyntax(),
            {attributes.begin(), attributes.end()}};
}

nonstd::expected<void, std::string> SymbolSnapshotAccess::restore(ast::Compilation& compilation,
                                                                  ast::Symbol& symbol,
                                                                  const SymbolSnapshot& snapshot) {
    if (compilation.isFrozen() || symbol.kind != snapshot.kind || symbol.getNextSibling() ||
        (!snapshot.syntax && symbol.getSyntax()) || !compilation.getAttributes(symbol).empty())
        return nonstd::make_unexpected("invalid common symbol restore target"s);
    if (auto parent = symbol.getParentScope()) {
        if (&parent->getCompilation() != &compilation || parent->getLastMember() == &symbol)
            return nonstd::make_unexpected("common symbol is already published or foreign"s);
    }
    if (auto scope = symbol.as_if<ast::Scope>()) {
        if (&scope->getCompilation() != &compilation)
            return nonstd::make_unexpected("foreign symbol scope"s);
    }
    for (auto attribute : snapshot.attributes) {
        if (!attribute || attribute->kind != ast::SymbolKind::Attribute)
            return nonstd::make_unexpected("invalid symbol attribute edge"s);
    }
    auto name = compilation.copyFrom(
        std::span<const char>(snapshot.name.data(), snapshot.name.size()));
    auto attributes = compilation.copyFrom(
        std::span<const ast::AttributeSymbol* const>(snapshot.attributes));
    symbol.name = {name.data(), name.size()};
    symbol.location = snapshot.location;
    if (snapshot.syntax)
        symbol.setSyntax(*snapshot.syntax);
    if (!attributes.empty())
        compilation.setAttributes(symbol, attributes);
    SLANG_NOTE_CONSTRUCTION(RestoredSymbol);
    return {};
}

} // namespace slang::serialization::detail
