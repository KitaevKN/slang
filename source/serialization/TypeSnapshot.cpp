// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "TypeSnapshot.h"

namespace slang::serialization::detail {
namespace {
bool validCanonical(const ast::Type& type, const ast::Type* canonical) {
    if (type.kind == ast::SymbolKind::TypeAlias)
        return !canonical || canonical->kind != ast::SymbolKind::TypeAlias;
    return canonical == &type;
}
} // namespace

nonstd::expected<TypeSnapshot, std::string> TypeSnapshotAccess::capture(
    const ast::Compilation& compilation, const ast::Type& type) {
    if (!validCanonical(type, type.canonical))
        return nonstd::make_unexpected("in-progress canonical type is outside RegisteredUnit"s);
    return TypeSnapshot{SymbolSnapshotAccess::capture(compilation, type), type.canonical};
}

nonstd::expected<void, std::string> TypeSnapshotAccess::restore(ast::Compilation& compilation,
                                                                ast::Type& type,
                                                                const TypeSnapshot& snapshot) {
    if (!validCanonical(type, snapshot.canonical) ||
        type.canonical != (type.kind == ast::SymbolKind::TypeAlias ? nullptr : &type))
        return nonstd::make_unexpected("invalid canonical type restore state"s);
    if (snapshot.canonical) {
        if (auto parent = snapshot.canonical->getParentScope();
            parent && &parent->getCompilation() != &compilation)
            return nonstd::make_unexpected("foreign canonical type"s);
    }
    auto common = SymbolSnapshotAccess::restore(compilation, type, snapshot.common);
    if (!common)
        return nonstd::make_unexpected(common.error());
    type.canonical = snapshot.canonical;
    return {};
}

} // namespace slang::serialization::detail
