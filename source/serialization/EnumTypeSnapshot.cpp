// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "EnumTypeSnapshot.h"

#include "slang/syntax/AllSyntax.h"

namespace slang::ast {

EnumType::EnumType(Compilation& compilation, const Type& baseType, RestoreTag) :
    IntegralType(SymbolKind::EnumType, "", {}, 0, false, false), Scope(compilation, this),
    baseType(baseType), systemId(0) {
}

} // namespace slang::ast

namespace slang::serialization::detail {
namespace {
bool owned(const ast::Compilation& compilation, const ast::Type& type) {
    if (auto scope = type.as_if<ast::Scope>(); scope && &scope->getCompilation() != &compilation)
        return false;
    auto parent = type.getParentScope();
    return !parent || &parent->getCompilation() == &compilation;
}
} // namespace

nonstd::expected<EnumTypeSnapshot, std::string> EnumTypeSnapshotAccess::capture(
    const ast::Compilation& compilation, const ast::EnumType& type) {
    if (&type.getCompilation() != &compilation || !owned(compilation, type.baseType) ||
        type.systemId <= 0 || type.bitWidth > SVInt::MAX_BITS)
        return nonstd::make_unexpected("invalid enum type capture state"s);
    auto common = TypeSnapshotAccess::capture(compilation, type);
    if (!common)
        return nonstd::make_unexpected(common.error());
    return EnumTypeSnapshot{std::move(*common), &type.baseType, uint32_t(type.systemId),
                            type.bitWidth,      type.isSigned,  type.isFourState};
}

nonstd::expected<ast::EnumType*, std::string> EnumTypeSnapshotAccess::allocate(
    ast::Compilation& compilation, const ast::Type& baseType) {
    if (compilation.isFrozen() || !owned(compilation, baseType))
        return nonstd::make_unexpected("invalid enum type allocation base"s);
    using Enum = ast::EnumType;
    static_assert(std::is_trivially_destructible_v<Enum>);
    return new (compilation.allocate(sizeof(Enum), alignof(Enum)))
        Enum(compilation, baseType, Enum::RestoreTag{});
}

nonstd::expected<void, std::string> EnumTypeSnapshotAccess::restore(
    ast::Compilation& compilation, ast::EnumType& type, const EnumTypeSnapshot& snapshot) {
    if (compilation.isFrozen() || &type.getCompilation() != &compilation ||
        snapshot.type.common.kind != ast::SymbolKind::EnumType ||
        snapshot.baseType != &type.baseType || !owned(compilation, type.baseType) ||
        !snapshot.systemId || snapshot.systemId > uint32_t(INT_MAX) ||
        snapshot.bitWidth > SVInt::MAX_BITS || type.systemId || type.bitWidth || type.isSigned ||
        type.isFourState || type.getParentScope() || type.getFirstMember())
        return nonstd::make_unexpected("invalid enum type restore state or target"s);
    if (auto syntax = snapshot.type.common.syntax;
        syntax && syntax->kind != syntax::SyntaxKind::EnumType)
        return nonstd::make_unexpected("invalid enum type syntax"s);
    auto common = TypeSnapshotAccess::restore(compilation, type, snapshot.type);
    if (!common)
        return nonstd::make_unexpected(common.error());
    type.systemId = int(snapshot.systemId);
    type.bitWidth = snapshot.bitWidth;
    type.isSigned = snapshot.isSigned;
    type.isFourState = snapshot.isFourState;
    return {};
}

} // namespace slang::serialization::detail
