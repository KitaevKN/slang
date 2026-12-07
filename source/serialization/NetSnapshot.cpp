// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "NetSnapshot.h"

#include "DeclaredTypeSnapshot.h"

#include "slang/ast/types/NetType.h"
#include "slang/syntax/AllSyntax.h"

namespace slang::serialization::detail {

nonstd::expected<NetSnapshot, std::string> NetSnapshotAccess::capture(
    const ast::Compilation& compilation, const ast::NetSymbol& net) {
    auto declared = DeclaredTypeSnapshotAccess::capture(*net.getDeclaredType());
    if (!declared)
        return nonstd::make_unexpected(declared.error());
    return NetSnapshot{SymbolSnapshotAccess::capture(compilation, net), &net.netType,
                       net.expansionHint, net.isImplicit, net.delay};
}

nonstd::expected<void, std::string> NetSnapshotAccess::restore(ast::Compilation& compilation,
                                                               ast::NetSymbol& net,
                                                               const NetSnapshot& snapshot) {
    if (compilation.isFrozen() || snapshot.common.kind != ast::SymbolKind::Net ||
        !snapshot.netType ||
        (snapshot.common.syntax && snapshot.common.syntax->kind != syntax::SyntaxKind::Declarator &&
         snapshot.common.syntax->kind != syntax::SyntaxKind::IdentifierName))
        return nonstd::make_unexpected("invalid net restore state"s);
    switch (snapshot.expansionHint) {
        case ast::NetSymbol::None:
        case ast::NetSymbol::Vectored:
        case ast::NetSymbol::Scalared:
            break;
        default:
            return nonstd::make_unexpected("invalid net expansion hint"s);
    }
    if (auto parent = snapshot.netType->getParentScope();
        parent && &parent->getCompilation() != &compilation)
        return nonstd::make_unexpected("foreign net type"s);
    if (&net.netType != snapshot.netType || net.delay.has_value() || net.isImplicit ||
        net.expansionHint != ast::NetSymbol::None || net.getParentScope() ||
        net.getFirstPortBackref())
        return nonstd::make_unexpected("occupied or incompatible net restore target"s);
    auto common = SymbolSnapshotAccess::restore(compilation, net, snapshot.common);
    if (!common)
        return nonstd::make_unexpected(common.error());
    net.expansionHint = snapshot.expansionHint;
    net.isImplicit = snapshot.isImplicit;
    net.delay = snapshot.delay;
    return {};
}

nonstd::expected<ast::NetSymbol*, std::string> NetSnapshotAccess::allocate(
    ast::Compilation& compilation, const ast::NetType& netType) {
    if (compilation.isFrozen())
        return nonstd::make_unexpected("cannot allocate net in frozen compilation"s);
    if (auto parent = netType.getParentScope(); parent && &parent->getCompilation() != &compilation)
        return nonstd::make_unexpected("foreign net type"s);
    using Net = ast::NetSymbol;
    static_assert(std::is_trivially_destructible_v<Net>);
    return new (compilation.allocate(sizeof(Net), alignof(Net)))
        Net(SourceLocation{}, netType, Net::RestoreTag{});
}

nonstd::expected<ast::NetSymbol*, std::string> NetSnapshotAccess::restore(
    ast::Compilation& compilation, const NetSnapshot& snapshot) {
    if (!snapshot.netType)
        return nonstd::make_unexpected("missing net type"s);
    auto net = allocate(compilation, *snapshot.netType);
    if (!net)
        return nonstd::make_unexpected(net.error());
    auto result = restore(compilation, **net, snapshot);
    if (!result)
        return nonstd::make_unexpected(result.error());
    return *net;
}

} // namespace slang::serialization::detail
