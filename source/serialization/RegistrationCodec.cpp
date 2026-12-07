// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "RegistrationCodec.h"

#include "slang/ast/types/NetType.h"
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
bool chargeRegistration(uint64_t& budget, const T& value) {
    for (auto count :
         {value.units.size(), value.trees.size(), value.packages.size(), value.libraries.size(),
          value.metadata.size(), value.globalInstantiations.size()})
        if (!charge(budget, count))
            return false;
    return true;
}
nonstd::expected<uint64_t, std::string> localId(nonstd::expected<Reference, std::string> ref,
                                                RecordDomain domain) {
    if (!ref)
        return nonstd::make_unexpected(ref.error());
    if (ref->tag != ReferenceTag::Local || ref->domain != domain || !ref->value)
        return nonstd::make_unexpected("registration target must have a local identity"s);
    return ref->value;
}
} // namespace

nonstd::expected<RegistrationPayload, std::string> captureRegistration(
    const ast::Compilation& compilation, const RegistrationCaptureContext& context,
    uint64_t maxEntries, uint64_t maxNameBytes) {
    auto fail = [](std::string message) { return nonstd::make_unexpected(std::move(message)); };
    auto snapshot = CompilationRegistrationSnapshotAccess::capture(compilation);
    if (!snapshot)
        return fail(snapshot.error());
    if (!chargeRegistration(maxEntries, *snapshot))
        return fail("registration entry limit exceeded");
    for (auto& name : snapshot->globalInstantiations)
        if (!charge(maxNameBytes, name.size()))
            return fail("registration name byte limit exceeded");
    auto root = captureScope(CompilationRegistrationSnapshotAccess::getRoot(compilation),
                             context.scope, maxEntries, maxNameBytes);
    if (!root)
        return fail(root.error());
    RegistrationPayload result;
    result.root = std::move(*root);
    result.anyElemsWithTimescales = snapshot->anyElemsWithTimescales;
    for (auto unit : snapshot->units) {
        auto id = localId(context.scope.symbol(*unit), RecordDomain::Object);
        if (!id)
            return fail(id.error());
        result.units.push_back(ObjectId{*id});
    }
    for (auto& tree : snapshot->trees) {
        auto id = localId(context.tree(*tree), RecordDomain::Object);
        if (!id)
            return fail(id.error());
        result.trees.push_back(ObjectId{*id});
    }
    for (auto package : snapshot->packages) {
        auto id = localId(context.scope.symbol(*package), RecordDomain::Object);
        if (!id)
            return fail(id.error());
        result.packages.push_back(ObjectId{*id});
    }
    for (auto library : snapshot->libraries) {
        auto id = localId(context.library(*library), RecordDomain::Library);
        if (!id)
            return fail(id.error());
        result.libraries.push_back(LibraryId{*id});
    }
    for (auto& name : snapshot->globalInstantiations) {
        auto id = context.scope.string(name);
        if (!id)
            return fail(id.error());
        result.globalInstantiations.push_back(*id);
    }
    for (auto& entry : snapshot->metadata) {
        auto syntax = context.syntax(*entry.syntax);
        if (!syntax)
            return fail(syntax.error());
        RegistrationPayload::Metadata metadata;
        metadata.syntax = *syntax;
        if (entry.tree) {
            auto id = localId(context.tree(*entry.tree), RecordDomain::Object);
            if (!id)
                return fail(id.error());
            metadata.tree = localReference(ObjectId{*id});
        }
        if (entry.defaultNetType) {
            auto ref = context.scope.symbol(*entry.defaultNetType);
            if (!ref)
                return fail(ref.error());
            metadata.defaultNetType = *ref;
        }
        metadata.timeScale = entry.timeScale;
        metadata.unconnectedDrive = entry.unconnectedDrive;
        metadata.cellDefine = entry.cellDefine;
        result.metadata.push_back(metadata);
    }
    // Native metadata is hashed by pointer. Wire order follows shared syntax IDs.
    std::ranges::sort(result.metadata, {}, [](const auto& entry) { return entry.syntax.value; });
    if (!validateRegistrationState(result, context.scope.builtins))
        return fail("invalid captured compilation registration");
    return result;
}

nonstd::expected<CompilationRegistrationSnapshot, std::string> decodeRegistrationSnapshot(
    const ast::Compilation& compilation, const RegistrationPayload& value,
    const RegistrationRestoreContext& context, uint64_t maxEntries, uint64_t maxNameBytes) {
    auto fail = [](std::string message) { return nonstd::make_unexpected(std::move(message)); };
    if (!chargeRegistration(maxEntries, value) ||
        !validateRegistrationState(value, context.scope.builtins))
        return fail("invalid registration state or entry limit");
    CompilationRegistrationSnapshot result;
    result.anyElemsWithTimescales = value.anyElemsWithTimescales;
    for (auto id : value.globalInstantiations) {
        auto name = context.scope.string(id);
        if (!name)
            return fail(name.error());
        if (!charge(maxNameBytes, name->size()) ||
            (!result.globalInstantiations.empty() && result.globalInstantiations.back() >= *name))
            return fail("invalid registration name order or byte limit");
        result.globalInstantiations.emplace_back(*name);
    }
    auto root = decodeScopeSnapshot(CompilationRegistrationSnapshotAccess::getRoot(compilation),
                                    value.root, context.scope, maxEntries, maxNameBytes);
    if (!root)
        return fail(root.error());
    result.root = std::move(*root);
    for (auto id : value.units) {
        auto symbol = context.scope.symbol(localReference(id));
        auto unit = symbol ? symbol->as_if<ast::CompilationUnitSymbol>() : nullptr;
        if (!unit || &unit->getCompilation() != &compilation)
            return fail("invalid receiving compilation unit");
        result.units.push_back(unit);
    }
    for (auto id : value.packages) {
        auto symbol = context.scope.symbol(localReference(id));
        auto package = symbol ? symbol->as_if<ast::PackageSymbol>() : nullptr;
        if (!package || &package->getCompilation() != &compilation || package->name == "std" ||
            (!result.packages.empty() && result.packages.back()->name >= package->name))
            return fail("invalid receiving package binding");
        result.packages.push_back(package);
    }
    flat_hash_map<uint64_t, const syntax::SyntaxTree*> trees;
    for (auto id : value.trees) {
        auto tree = context.tree(id);
        if (!tree)
            return fail("missing registered syntax tree");
        trees.emplace(id.value, tree.get());
        result.trees.push_back(std::move(tree));
    }
    for (auto id : value.libraries) {
        auto library = context.library(id);
        if (!library ||
            (!result.libraries.empty() && result.libraries.back()->name >= library->name))
            return fail("invalid registered library order or identity");
        result.libraries.push_back(library);
    }
    for (auto& entry : value.metadata) {
        auto node = context.syntax(entry.syntax);
        auto syntax = node ? node->as_if<syntax::ModuleDeclarationSyntax>() : nullptr;
        if (!syntax)
            return fail("invalid registered module syntax");
        const ast::NetType* netType = nullptr;
        if (entry.defaultNetType.tag != ReferenceTag::Null) {
            auto symbol = context.scope.symbol(entry.defaultNetType);
            netType = symbol ? symbol->as_if<ast::NetType>() : nullptr;
            if (!netType)
                return fail("invalid registered default net type");
        }
        auto tree = entry.tree.tag == ReferenceTag::Null ? nullptr : trees.at(entry.tree.value);
        result.metadata.push_back(
            {syntax, tree, netType, entry.timeScale, entry.unconnectedDrive, entry.cellDefine});
    }
    return result;
}

} // namespace slang::serialization::detail
