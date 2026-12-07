// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "AttributeSnapshot.h"

#include "slang/ast/Compilation.h"

namespace slang::serialization::detail {

AttributeSnapshot AttributeSnapshotAccess::capture(const ast::AttributeSymbol& attribute) {
    return {std::string(attribute.name),
            attribute.location,
            attribute.getSyntax(),
            attribute.symbol,
            attribute.scope,
            attribute.expr,
            attribute.value,
            attribute.lookupLocation};
}

nonstd::expected<ast::AttributeSymbol*, std::string> AttributeSnapshotAccess::allocate(
    ast::Compilation& compilation) {
    if (compilation.isFrozen())
        return nonstd::make_unexpected("cannot allocate an attribute in a frozen compilation"s);
    using Attribute = ast::AttributeSymbol;
    static_assert(std::is_trivially_destructible_v<Attribute>);
    return new (compilation.allocate(sizeof(Attribute), alignof(Attribute)))
        Attribute("", SourceLocation{}, Attribute::RestoreTag{});
}

nonstd::expected<ast::AttributeSymbol*, std::string> AttributeSnapshotAccess::restore(
    ast::Compilation& compilation, const AttributeSnapshot& snapshot) {
    auto attribute = allocate(compilation);
    if (!attribute)
        return nonstd::make_unexpected(attribute.error());
    auto status = restore(compilation, **attribute, snapshot);
    if (!status)
        return nonstd::make_unexpected(status.error());
    return *attribute;
}

nonstd::expected<void, std::string> AttributeSnapshotAccess::restore(
    ast::Compilation& compilation, ast::AttributeSymbol& attribute,
    const AttributeSnapshot& snapshot) {
    auto validScope = [&](const ast::Scope* scope) {
        return !scope || &scope->getCompilation() == &compilation;
    };
    if (compilation.isFrozen() || attribute.symbol || attribute.scope || attribute.expr ||
        attribute.value || attribute.lookupLocation.getScope() || attribute.getParentScope() ||
        attribute.getNextSibling() || attribute.getSyntax() ||
        !compilation.getAttributes(attribute).empty() || !validScope(snapshot.scope) ||
        !validScope(snapshot.lookupLocation.getScope()) ||
        (snapshot.symbol && (!validScope(snapshot.symbol->getParentScope()) ||
                             !validScope(snapshot.symbol->as_if<ast::Scope>()))))
        return nonstd::make_unexpected("invalid attribute restore context"s);
    if (snapshot.expression) {
        if (bool(snapshot.symbol) == bool(snapshot.scope))
            return nonstd::make_unexpected("invalid deferred attribute context"s);
    }
    else if (!snapshot.value || snapshot.symbol || snapshot.scope)
        return nonstd::make_unexpected("invalid constant attribute state"s);

    auto chars = compilation.copyFrom(
        std::span<const char>(snapshot.name.data(), snapshot.name.size()));
    auto result = &attribute;
    result->name = {chars.data(), chars.size()};
    result->location = snapshot.location;
    if (snapshot.syntax)
        result->setSyntax(*snapshot.syntax);
    result->symbol = snapshot.symbol;
    result->scope = snapshot.scope;
    result->expr = snapshot.expression;
    result->value = snapshot.value;
    result->lookupLocation = snapshot.lookupLocation;
    return {};
}

} // namespace slang::serialization::detail
