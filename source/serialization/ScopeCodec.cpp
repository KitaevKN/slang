// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "ScopeCodec.h"

#include "slang/ast/symbols/MemberSymbols.h"

namespace slang::serialization::detail {
namespace {
bool charge(uint64_t& budget, uint64_t count) {
    if (count > budget)
        return false;
    budget -= count;
    return true;
}
} // namespace

nonstd::expected<ScopePayload, std::string> captureScope(const ast::Scope& scope,
                                                         const ScopeCaptureContext& context,
                                                         uint64_t maxEntries,
                                                         uint64_t maxNameBytes) {
    auto fail = [](const char* reason) { return nonstd::make_unexpected(std::string(reason)); };
    auto preflightNames = [&](const ast::SymbolMap& names) {
        if (!charge(maxEntries, names.size()))
            return false;
        for (auto& [name, symbol] : names)
            if (!charge(maxNameBytes, name.size()))
                return false;
        return true;
    };
    for (auto member = scope.getFirstMember(); member; member = member->getNextSibling())
        if (!charge(maxEntries, 1))
            return fail("scope member limit exceeded");
    if (!preflightNames(scope.getUnelaboratedNameMap()))
        return fail("scope name limit exceeded");
    if (auto imports = scope.getWildcardImportData()) {
        if (!charge(maxEntries, imports->wildcardImports.size()) ||
            !preflightNames(imports->importedSymbols))
            return fail("scope import limit exceeded");
    }
    auto snapshot = ScopeSnapshotAccess::capture(scope);
    ScopePayload result;
    auto owner = context.symbol(scope.asSymbol());
    if (!owner)
        return nonstd::make_unexpected(owner.error());
    result.owner = *owner;
    result.flags = uint32_t(snapshot.needsElaboration) | (uint32_t(snapshot.needsPrepass) << 1) |
                   (uint32_t(snapshot.isUncacheable) << 2) |
                   (uint32_t(snapshot.hasModportExports) << 3);
    for (auto& member : snapshot.members) {
        auto ref = context.symbol(*member.symbol);
        if (!ref)
            return nonstd::make_unexpected(ref.error());
        result.members.push_back({*ref, member.index});
    }
    auto names =
        [&](const ScopeSnapshot::Names& source,
            std::vector<ScopePayload::Name>& target) -> nonstd::expected<void, std::string> {
        for (auto& [name, symbol] : source) {
            auto id = context.string(name);
            if (!id)
                return nonstd::make_unexpected(id.error());
            auto ref = context.symbol(*symbol);
            if (!ref)
                return nonstd::make_unexpected(ref.error());
            target.push_back({*id, *ref});
        }
        return {};
    };
    if (auto status = names(snapshot.names, result.names); !status)
        return nonstd::make_unexpected(status.error());
    if (snapshot.imports) {
        result.flags |= 16 | (uint32_t(snapshot.imports->hasForceElaborated) << 5);
        for (auto directive : snapshot.imports->directives) {
            auto ref = context.symbol(*directive);
            if (!ref)
                return nonstd::make_unexpected(ref.error());
            result.imports.push_back(*ref);
        }
        if (auto status = names(snapshot.imports->importedSymbols, result.importedNames); !status)
            return nonstd::make_unexpected(status.error());
    }
    if (!validateScopeState(result, context.builtins))
        return fail("invalid captured scope references");
    return result;
}

nonstd::expected<ScopeSnapshot, std::string> decodeScopeSnapshot(const ast::Scope& scope,
                                                                 const ScopePayload& value,
                                                                 const ScopeRestoreContext& context,
                                                                 uint64_t maxEntries,
                                                                 uint64_t maxNameBytes) {
    auto fail = [](const char* reason) { return nonstd::make_unexpected(std::string(reason)); };
    if (!charge(maxEntries, value.members.size()) || !charge(maxEntries, value.names.size()) ||
        !charge(maxEntries, value.imports.size()) ||
        !charge(maxEntries, value.importedNames.size()) ||
        !validateScopeState(value, context.builtins))
        return fail("invalid scope state or entry limit");
    if (context.symbol(value.owner) != &scope.asSymbol())
        return fail("scope owner identity mismatch");
    ScopeSnapshot snapshot;
    snapshot.needsElaboration = (value.flags & 1) != 0;
    snapshot.needsPrepass = (value.flags & 2) != 0;
    snapshot.isUncacheable = (value.flags & 4) != 0;
    snapshot.hasModportExports = (value.flags & 8) != 0;
    for (auto& member : value.members) {
        auto symbol = context.symbol(member.symbol);
        if (!symbol)
            return fail("missing scope member");
        snapshot.members.push_back({symbol, member.index});
    }
    auto names = [&](const std::vector<ScopePayload::Name>& source,
                     ScopeSnapshot::Names& target) -> nonstd::expected<void, std::string> {
        for (auto& entry : source) {
            auto name = context.string(entry.name);
            if (!name)
                return nonstd::make_unexpected(name.error());
            if (!charge(maxNameBytes, name->size()) ||
                (!target.empty() && target.back().first >= *name))
                return fail("scope names are unsorted duplicate or exceed byte limit");
            auto symbol = context.symbol(entry.symbol);
            if (!symbol)
                return fail("missing scope name target");
            target.emplace_back(*name, symbol);
        }
        return {};
    };
    if (auto status = names(value.names, snapshot.names); !status)
        return nonstd::make_unexpected(status.error());
    if (value.flags & 16) {
        snapshot.imports = ScopeSnapshot::Imports{};
        snapshot.imports->hasForceElaborated = (value.flags & 32) != 0;
        for (auto& ref : value.imports) {
            auto symbol = context.symbol(ref);
            if (!symbol || symbol->kind != ast::SymbolKind::WildcardImport)
                return fail("scope import target is not a wildcard import");
            snapshot.imports->directives.push_back(&symbol->as<ast::WildcardImportSymbol>());
        }
        if (auto status = names(value.importedNames, snapshot.imports->importedSymbols); !status)
            return nonstd::make_unexpected(status.error());
    }
    return snapshot;
}

nonstd::expected<void, std::string> restoreScope(ast::Scope& scope, const ScopePayload& value,
                                                 const ScopeRestoreContext& context,
                                                 uint64_t maxEntries, uint64_t maxNameBytes) {
    auto snapshot = decodeScopeSnapshot(scope, value, context, maxEntries, maxNameBytes);
    if (!snapshot)
        return nonstd::make_unexpected(snapshot.error());
    return ScopeSnapshotAccess::restore(scope, *snapshot);
}

nonstd::expected<SymbolScopePayload, std::string> captureSymbolScopePayload(
    const ast::Symbol& symbol,
    function_ref<nonstd::expected<Reference, std::string>(const ast::Symbol&)> reference,
    std::span<const BuiltinReference> builtins) {
    auto owner = reference(symbol);
    if (!owner)
        return nonstd::make_unexpected(owner.error());
    if (owner->tag != ReferenceTag::Local || owner->domain != RecordDomain::Object || !owner->value)
        return nonstd::make_unexpected("symbol scope owner must be a local symbol"s);
    auto snapshot = captureSymbolScope(symbol);
    SymbolScopePayload result{ObjectId{owner->value}, {}, snapshot.index};
    if (snapshot.parent) {
        auto parent = reference(snapshot.parent->asSymbol());
        if (!parent)
            return nonstd::make_unexpected(parent.error());
        if (!validateReference(*parent, RecordDomain::Object, false, builtins) || *parent == *owner)
            return nonstd::make_unexpected("invalid captured symbol scope parent"s);
        result.parent = *parent;
    }
    return result;
}

nonstd::expected<SymbolScopeRestore, std::string> decodeSymbolScopeSnapshot(
    const SymbolScopePayload& value, function_ref<ast::Symbol*(ObjectId)> owner,
    function_ref<const ast::Symbol*(const Reference&)> symbol,
    std::span<const BuiltinReference> builtins) {
    if (!value.owner.value || value.parent == localReference(value.owner) ||
        !validateReference(value.parent, RecordDomain::Object, true, builtins))
        return nonstd::make_unexpected("invalid symbol scope state"s);
    auto target = owner(value.owner);
    if (!target)
        return nonstd::make_unexpected("missing local symbol scope owner"s);
    const ast::Scope* parent = nullptr;
    if (value.parent.tag != ReferenceTag::Null) {
        auto resolved = symbol(value.parent);
        if (!resolved || !(parent = resolved->as_if<ast::Scope>()))
            return nonstd::make_unexpected("symbol scope parent is not a scope"s);
    }
    return SymbolScopeRestore{target, {parent, value.index}};
}

} // namespace slang::serialization::detail
