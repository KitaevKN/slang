// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "TypeAliasSnapshot.h"

#include "DeclaredTypeSnapshot.h"

namespace slang::serialization::detail {

nonstd::expected<TypeAliasSnapshot, std::string> TypeAliasSnapshotAccess::capture(
    const ast::Compilation& compilation, const ast::TypeAliasType& type) {
    auto declared = DeclaredTypeSnapshotAccess::capture(type.targetType);
    if (!declared)
        return nonstd::make_unexpected(declared.error());
    auto common = TypeSnapshotAccess::capture(compilation, type);
    if (!common)
        return nonstd::make_unexpected(common.error());
    return TypeAliasSnapshot{std::move(*common), type.visibility, type.firstForward,
                             type.declaredInterfaceBased};
}

nonstd::expected<ast::TypeAliasType*, std::string> TypeAliasSnapshotAccess::restore(
    ast::Compilation& compilation, const TypeAliasSnapshot& snapshot) {
    if (compilation.isFrozen() || snapshot.type.common.kind != ast::SymbolKind::TypeAlias)
        return nonstd::make_unexpected("invalid type alias restore state"s);
    auto type = compilation.emplace<ast::TypeAliasType>("", snapshot.type.common.location);
    auto restored = restore(compilation, *type, snapshot);
    if (!restored)
        return nonstd::make_unexpected(restored.error());
    return type;
}

nonstd::expected<void, std::string> TypeAliasSnapshotAccess::restore(
    ast::Compilation& compilation, ast::TypeAliasType& type, const TypeAliasSnapshot& snapshot) {
    if (compilation.isFrozen() || snapshot.type.common.kind != ast::SymbolKind::TypeAlias)
        return nonstd::make_unexpected("invalid type alias restore state"s);
    switch (snapshot.visibility) {
        case ast::Visibility::Public:
        case ast::Visibility::Protected:
        case ast::Visibility::Local:
            break;
        default:
            return nonstd::make_unexpected("invalid type alias visibility"s);
    }
    if (snapshot.firstForward) {
        if (auto parent = snapshot.firstForward->getParentScope();
            parent && &parent->getCompilation() != &compilation)
            return nonstd::make_unexpected("foreign type alias forward declaration"s);
    }
    auto common = TypeSnapshotAccess::restore(compilation, type, snapshot.type);
    if (!common)
        return nonstd::make_unexpected(common.error());
    type.visibility = snapshot.visibility;
    type.firstForward = snapshot.firstForward;
    type.declaredInterfaceBased = snapshot.declaredInterfaceBased;
    return {};
}

} // namespace slang::serialization::detail
