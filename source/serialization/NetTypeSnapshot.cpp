// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "NetTypeSnapshot.h"

#include "DeclaredTypeSnapshot.h"

#include "slang/ast/symbols/SubroutineSymbols.h"
#include "slang/syntax/AllSyntax.h"

namespace slang::serialization::detail {

nonstd::expected<NetTypeSnapshot, std::string> NetTypeSnapshotAccess::capture(
    const ast::Compilation& compilation, const ast::NetType& type) {
    if (type.netKind != ast::NetType::UserDefined)
        return nonstd::make_unexpected("builtin net type requires a builtin identity"s);
    auto declared = DeclaredTypeSnapshotAccess::capture(type.declaredType);
    if (!declared)
        return nonstd::make_unexpected(declared.error());
    return NetTypeSnapshot{SymbolSnapshotAccess::capture(compilation, type), type.resolver,
                           type.aliasTarget};
}

nonstd::expected<ast::NetType*, std::string> NetTypeSnapshotAccess::restore(
    ast::Compilation& compilation, const NetTypeSnapshot& snapshot) {
    if (compilation.isFrozen() || snapshot.common.kind != ast::SymbolKind::NetType)
        return nonstd::make_unexpected("invalid user-defined net type restore state"s);
    auto type = compilation.emplace<ast::NetType>("", snapshot.common.location);
    auto status = restore(compilation, *type, snapshot);
    if (!status)
        return nonstd::make_unexpected(status.error());
    return type;
}

nonstd::expected<void, std::string> NetTypeSnapshotAccess::restore(
    ast::Compilation& compilation, ast::NetType& type, const NetTypeSnapshot& snapshot) {
    if (compilation.isFrozen() || snapshot.common.kind != ast::SymbolKind::NetType ||
        type.netKind != ast::NetType::UserDefined || type.resolver || type.aliasTarget ||
        (snapshot.aliasTarget && *snapshot.aliasTarget == &type) ||
        (snapshot.common.syntax &&
         snapshot.common.syntax->kind != syntax::SyntaxKind::NetTypeDeclaration))
        return nonstd::make_unexpected("invalid user-defined net type restore state"s);
    auto isForeign = [&](const ast::Symbol* symbol) {
        if (symbol) {
            if (auto parent = symbol->getParentScope())
                return &parent->getCompilation() != &compilation;
        }
        return false;
    };
    if ((snapshot.resolver && isForeign(*snapshot.resolver)) ||
        (snapshot.aliasTarget && isForeign(*snapshot.aliasTarget)))
        return nonstd::make_unexpected("foreign net type cache referent"s);
    auto common = SymbolSnapshotAccess::restore(compilation, type, snapshot.common);
    if (!common)
        return nonstd::make_unexpected(common.error());
    type.resolver = snapshot.resolver;
    type.aliasTarget = snapshot.aliasTarget;
    return {};
}

} // namespace slang::serialization::detail
