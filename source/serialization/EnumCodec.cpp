// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "EnumCodec.h"

#include "DeclaredTypeSnapshot.h"

#include "slang/syntax/AllSyntax.h"

namespace slang::serialization::detail {
namespace {
nonstd::expected<ObjectId, std::string> localIdentity(
    nonstd::expected<Reference, std::string> reference) {
    if (!reference)
        return nonstd::make_unexpected(reference.error());
    if (reference->tag != ReferenceTag::Local || reference->domain != RecordDomain::Object ||
        !reference->value)
        return nonstd::make_unexpected("enum-owned object requires a local identity"s);
    return ObjectId{reference->value};
}

bool matchesSharedType(const ast::DeclaredType& type, const EnumDeclarationSnapshot& declaration) {
    auto snapshot = DeclaredTypeSnapshotAccess::capture(type);
    if (!snapshot || declaration.values.empty() || snapshot->parent != declaration.values.front() ||
        snapshot->hasLink || snapshot->typeSyntax != declaration.syntax ||
        !snapshot->flags.has(ast::DeclaredTypeFlags::EnumValues))
        return false;
    for (auto value : declaration.values) {
        if (value->getDeclaredType()->getLinkTarget() != &type)
            return false;
    }
    return true;
}
} // namespace

nonstd::expected<EnumValuePayload, std::string> captureEnumValue(
    const ast::Compilation& compilation, const ast::EnumValueSymbol& symbol,
    const SymbolCaptureContext& context,
    function_ref<nonstd::expected<Reference, std::string>(const ast::DeclaredType&)> declaredType,
    function_ref<nonstd::expected<Reference, std::string>(const ast::EnumDeclaration&)> declaration,
    function_ref<nonstd::expected<ValueId, std::string>(const ConstantValue&)> internValue,
    std::span<const BuiltinReference> builtins, uint64_t maxEntries, uint64_t maxNameBytes) {
    auto attributes = compilation.getAttributes(symbol).size();
    if (symbol.name.size() > maxNameBytes || attributes > maxEntries)
        return nonstd::make_unexpected("enum value capture limit exceeded"s);
    auto ports = captureValuePortBackrefs(symbol, context.symbol, builtins,
                                          maxEntries - attributes);
    if (!ports)
        return nonstd::make_unexpected(ports.error());
    auto snapshot = EnumValueSnapshotAccess::capture(compilation, symbol);
    if (!snapshot)
        return nonstd::make_unexpected(snapshot.error());
    auto common = captureSymbolPayload(snapshot->common, context, maxEntries, maxNameBytes);
    if (!common)
        return nonstd::make_unexpected(common.error());
    auto type = localIdentity(declaredType(*symbol.getDeclaredType()));
    if (!type)
        return nonstd::make_unexpected(type.error());
    EnumValuePayload result;
    result.common = std::move(*common);
    result.declaredType = *type;
    result.portBackrefs = std::move(*ports);
    if (snapshot->declaration) {
        auto ref = declaration(*snapshot->declaration);
        if (!ref)
            return nonstd::make_unexpected(ref.error());
        if (ref->tag == ReferenceTag::Null)
            return nonstd::make_unexpected("missing enum declaration identity"s);
        result.declaration = *ref;
    }
    if (snapshot->value) {
        auto value = internValue(*snapshot->value);
        if (!value)
            return nonstd::make_unexpected(value.error());
        if (!value->value)
            return nonstd::make_unexpected("missing cached enum value identity"s);
        result.value = *value;
    }
    if (!validateEnumValueState(result, builtins))
        return nonstd::make_unexpected("invalid enum value capture references"s);
    return result;
}

nonstd::expected<EnumValueSnapshot, std::string> decodeEnumValueSnapshot(
    const EnumValuePayload& value, const SymbolRestoreContext& context,
    function_ref<const ast::EnumDeclaration*(const Reference&)> declaration,
    function_ref<const ConstantValue*(ValueId)> resolveValue,
    std::span<const BuiltinReference> builtins, uint64_t maxEntries, uint64_t maxNameBytes) {
    if (value.portBackrefs.size() > maxEntries ||
        value.common.attributes.size() > maxEntries - value.portBackrefs.size() ||
        !validateEnumValueState(value, builtins))
        return nonstd::make_unexpected("invalid enum value restore state or limit"s);
    auto common = restoreSymbolPayload(value.common, context, maxEntries, maxNameBytes);
    if (!common)
        return nonstd::make_unexpected(common.error());
    EnumValueSnapshot result;
    result.common = std::move(*common);
    if (value.declaration.tag != ReferenceTag::Null) {
        result.declaration = declaration(value.declaration);
        if (!result.declaration)
            return nonstd::make_unexpected("missing enum declaration"s);
    }
    if (value.value.value) {
        result.value = resolveValue(value.value);
        if (!result.value)
            return nonstd::make_unexpected("missing cached enum value"s);
    }
    return result;
}

nonstd::expected<EnumDeclarationPayload, std::string> captureEnumDeclaration(
    const ast::Compilation& compilation, const ast::EnumDeclaration& declaration,
    const SymbolCaptureContext& context,
    function_ref<nonstd::expected<Reference, std::string>(const ast::DeclaredType&)> declaredType,
    std::span<const BuiltinReference> builtins, uint64_t maxEntries) {
    if (declaration.values.size() > maxEntries)
        return nonstd::make_unexpected("enum declaration value limit exceeded"s);
    auto snapshot = EnumDeclarationSnapshotAccess::capture(compilation, declaration);
    if (!snapshot)
        return nonstd::make_unexpected(snapshot.error());
    auto syntax = context.syntax(declaration.syntax);
    if (!syntax)
        return nonstd::make_unexpected(syntax.error());
    auto scope = context.symbol(declaration.scope.asSymbol());
    if (!scope)
        return nonstd::make_unexpected(scope.error());
    EnumDeclarationPayload result;
    result.syntax = *syntax;
    result.scope = *scope;
    if (!snapshot->values.empty()) {
        auto shared = snapshot->values.front()->getDeclaredType()->getLinkTarget();
        if (!shared || !matchesSharedType(*shared, *snapshot))
            return nonstd::make_unexpected("invalid shared enum declared type"s);
        auto id = localIdentity(declaredType(*shared));
        if (!id)
            return nonstd::make_unexpected(id.error());
        result.sharedType = *id;
    }
    for (auto value : snapshot->values) {
        auto id = localIdentity(context.symbol(*value));
        if (!id)
            return nonstd::make_unexpected(id.error());
        result.values.push_back(*id);
    }
    if (!validateEnumDeclarationState(result, builtins))
        return nonstd::make_unexpected("invalid enum declaration capture references"s);
    return result;
}

nonstd::expected<EnumDeclarationSnapshot, std::string> decodeEnumDeclarationSnapshot(
    const EnumDeclarationPayload& value, const SymbolRestoreContext& context,
    function_ref<const ast::DeclaredType*(ObjectId)> declaredType,
    std::span<const BuiltinReference> builtins, uint64_t maxEntries) {
    if (value.values.size() > maxEntries || !validateEnumDeclarationState(value, builtins))
        return nonstd::make_unexpected("invalid enum declaration restore state or limit"s);
    auto syntax = context.syntax(value.syntax);
    auto scope = context.symbol(value.scope);
    if (!syntax || syntax->kind != syntax::SyntaxKind::EnumType || !scope ||
        !scope->as_if<ast::Scope>())
        return nonstd::make_unexpected("invalid enum declaration syntax or scope"s);
    EnumDeclarationSnapshot result;
    result.syntax = &syntax->as<syntax::EnumTypeSyntax>();
    result.scope = scope->as_if<ast::Scope>();
    for (auto id : value.values) {
        auto symbol = context.symbol(localReference(id));
        if (!symbol || symbol->kind != ast::SymbolKind::EnumValue)
            return nonstd::make_unexpected("invalid enum declaration value target"s);
        result.values.push_back(&symbol->as<ast::EnumValueSymbol>());
    }
    if (value.sharedType.value) {
        auto type = declaredType(value.sharedType);
        if (!type || !matchesSharedType(*type, result))
            return nonstd::make_unexpected("invalid restored shared enum declared type"s);
    }
    return result;
}

} // namespace slang::serialization::detail
