// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "DefinitionRegistryCodec.h"

#include "slang/syntax/AllSyntax.h"

namespace slang::serialization::detail {
namespace {
bool charge(uint64_t& budget, size_t count) {
    if (count > budget)
        return false;
    budget -= count;
    return true;
}
template<typename T>
bool checkEntries(const T& value, uint64_t budget) {
    if (!charge(budget, value.ownedDefinitions.size()) || !charge(budget, value.names.size()) ||
        !charge(budget, value.syntax.size()))
        return false;
    for (auto& entry : value.names)
        if (!charge(budget, entry.definitions.size()))
            return false;
    return true;
}
auto scopeKey(const Reference& ref) {
    return std::tuple{uint8_t(ref.tag), uint8_t(ref.domain), ref.value};
}
} // namespace

nonstd::expected<DefinitionRegistryPayload, std::string> captureDefinitionRegistry(
    const ast::Compilation& compilation, const DefinitionRegistryCaptureContext& context,
    uint64_t maxEntries, uint64_t maxNameBytes) {
    auto fail = [](std::string message) { return nonstd::make_unexpected(std::move(message)); };
    auto snapshot = DefinitionRegistrySnapshotAccess::capture(compilation);
    if (!snapshot)
        return fail(snapshot.error());
    if (!checkEntries(*snapshot, maxEntries))
        return fail("definition registry entry limit exceeded");
    auto local = [&](const ast::Symbol& symbol) -> nonstd::expected<ObjectId, std::string> {
        auto ref = context.scope.symbol(symbol);
        if (!ref)
            return fail(ref.error());
        if (ref->tag != ReferenceTag::Local || ref->domain != RecordDomain::Object || !ref->value)
            return fail("definition registry requires a local symbol identity");
        return ObjectId{ref->value};
    };
    auto scope = [&](const ast::Scope* native) -> nonstd::expected<Reference, std::string> {
        return native ? context.scope.symbol(native->asSymbol()) : Reference{};
    };
    DefinitionRegistryPayload result;
    for (auto definition : snapshot->ownedDefinitions) {
        auto id = local(*definition);
        if (!id)
            return fail(id.error());
        result.ownedDefinitions.push_back(*id);
    }
    // Resolve scope IDs before ordering hashed native index entries. Strings are
    // interned only after ordering, so pointer hash order cannot affect StringIDs.
    std::vector<std::pair<size_t, Reference>> names;
    for (size_t i = 0; i < snapshot->names.size(); i++) {
        auto& entry = snapshot->names[i];
        if (!charge(maxNameBytes, entry.name.size()))
            return fail("definition registry name byte limit exceeded");
        auto ref = scope(entry.scope);
        if (!ref)
            return fail(ref.error());
        names.emplace_back(i, *ref);
    }
    std::ranges::sort(names, [&](const auto& a, const auto& b) {
        return std::tuple{std::string_view(snapshot->names[a.first].name), scopeKey(a.second)} <
               std::tuple{std::string_view(snapshot->names[b.first].name), scopeKey(b.second)};
    });
    for (auto [index, ref] : names) {
        auto& entry = snapshot->names[index];
        auto name = context.scope.string(entry.name);
        if (!name)
            return fail(name.error());
        DefinitionRegistryPayload::Name saved{*name, ref, entry.hasNestedDefinition, {}};
        for (auto definition : entry.definitions) {
            auto id = local(*definition);
            if (!id)
                return fail(id.error());
            saved.definitions.push_back(*id);
        }
        result.names.push_back(std::move(saved));
    }
    for (auto& entry : snapshot->syntax) {
        auto node = context.syntax(*entry.syntax);
        if (!node)
            return fail(node.error());
        auto ref = scope(entry.scope);
        if (!ref)
            return fail(ref.error());
        auto definition = local(*entry.definition);
        if (!definition)
            return fail(definition.error());
        result.syntax.push_back({*node, *ref, *definition});
    }
    std::ranges::sort(result.syntax, {}, [](const auto& entry) {
        return std::tuple{entry.syntax.value, scopeKey(entry.scope)};
    });
    if (!validateDefinitionRegistryState(result, context.scope.builtins))
        return fail("invalid captured definition registry");
    return result;
}

nonstd::expected<DefinitionRegistrySnapshot, std::string> decodeDefinitionRegistrySnapshot(
    const ast::Compilation& compilation, const DefinitionRegistryPayload& value,
    const DefinitionRegistryRestoreContext& context, uint64_t maxEntries, uint64_t maxNameBytes) {
    auto fail = [](std::string message) { return nonstd::make_unexpected(std::move(message)); };
    if (!checkEntries(value, maxEntries) ||
        !validateDefinitionRegistryState(value, context.scope.builtins))
        return fail("invalid definition registry state or entry limit");
    auto scope = [&](const Reference& ref) -> nonstd::expected<const ast::Scope*, std::string> {
        if (ref.tag == ReferenceTag::Null)
            return nullptr;
        auto symbol = context.scope.symbol(ref);
        auto native = symbol ? symbol->as_if<ast::Scope>() : nullptr;
        if (!native || &native->getCompilation() != &compilation ||
            symbol->kind == ast::SymbolKind::CompilationUnit ||
            symbol->kind == ast::SymbolKind::Root)
            return fail("invalid definition registry scope");
        return native;
    };
    DefinitionRegistrySnapshot result;
    flat_hash_set<const ast::DefinitionSymbol*> owned;
    for (auto id : value.ownedDefinitions) {
        auto symbol = context.localSymbol(id);
        auto definition = symbol ? symbol->as_if<ast::DefinitionSymbol>() : nullptr;
        if (!definition || !owned.insert(definition).second)
            return fail("missing or duplicate owned definition");
        result.ownedDefinitions.push_back(definition);
    }
    for (auto& entry : value.names) {
        auto name = context.scope.string(entry.name);
        if (!name)
            return fail(name.error());
        if (name->empty() || !charge(maxNameBytes, name->size()))
            return fail("invalid definition registry name or byte limit");
        auto parent = scope(entry.scope);
        if (!parent)
            return fail(parent.error());
        DefinitionRegistrySnapshot::NameEntry saved{
            std::string(*name), *parent, {}, entry.hasNestedDefinition};
        for (auto id : entry.definitions) {
            auto symbol = context.localSymbol(id);
            if (!symbol || symbol->name != *name ||
                (symbol->kind != ast::SymbolKind::Definition &&
                 symbol->kind != ast::SymbolKind::Primitive))
                return fail("invalid definition name index target");
            if (symbol->kind == ast::SymbolKind::Definition &&
                !owned.contains(&symbol->as<ast::DefinitionSymbol>()))
                return fail("unowned definition name target");
            saved.definitions.push_back(symbol);
        }
        result.names.push_back(std::move(saved));
    }
    for (auto& entry : value.syntax) {
        auto node = context.syntax(entry.syntax);
        auto syntax = node ? node->as_if<syntax::ModuleDeclarationSyntax>() : nullptr;
        auto symbol = context.localSymbol(entry.definition);
        auto definition = symbol ? symbol->as_if<ast::DefinitionSymbol>() : nullptr;
        auto parent = scope(entry.scope);
        if (!parent)
            return fail(parent.error());
        if (!syntax || !definition || !owned.contains(definition) ||
            definition->getSyntax() != syntax)
            return fail("invalid definition syntax index target");
        result.syntax.push_back({syntax, *parent, definition});
    }
    return result;
}

} // namespace slang::serialization::detail
