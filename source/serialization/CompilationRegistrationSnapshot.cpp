// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "CompilationRegistrationSnapshot.h"

#include "ConstructionCounters.h"
#include <algorithm>

namespace slang::serialization::detail {

nonstd::expected<std::vector<const SourceLibrary*>, std::string>
CompilationRegistrationSnapshotAccess::restoreLibraries(ast::Compilation& compilation,
                                                        std::span<const SourceLibrary> libraries) {
    auto fail = [](std::string message) { return nonstd::make_unexpected(std::move(message)); };
    if (compilation.isFrozen() || compilation.finalized || compilation.finalizing)
        return fail("library restore requires a mutable unfinalized compilation");

    auto existing = compilation.libraryNameMap;
    for (auto& library : compilation.importedLibraries)
        existing.emplace(library->name, library.get());

    flat_hash_set<std::string_view> names;
    std::vector<std::unique_ptr<SourceLibrary>> storage;
    std::vector<const SourceLibrary*> result;
    for (auto& library : libraries) {
        if (!names.emplace(library.name).second)
            return fail("duplicate restored source library name");
        if (auto it = existing.find(library.name); it != existing.end()) {
            auto native = it->second;
            if (native->priority != library.priority || native->isDefault != library.isDefault ||
                native->includeDirs != library.includeDirs)
                return fail("conflicting restored source library metadata");
            result.push_back(native);
        }
        else {
            storage.push_back(std::make_unique<SourceLibrary>(library));
            result.push_back(storage.back().get());
        }
    }
    for (auto& library : storage)
        compilation.importedLibraries.push_back(std::move(library));
    return result;
}

const ast::RootSymbol& CompilationRegistrationSnapshotAccess::getRoot(
    const ast::Compilation& compilation) {
    return *compilation.root;
}

nonstd::expected<CompilationRegistrationSnapshot, std::string>
CompilationRegistrationSnapshotAccess::capture(const ast::Compilation& compilation) {
    if (compilation.finalized || compilation.finalizing)
        return nonstd::make_unexpected("finalized registration is outside RegisteredUnit"s);
    CompilationRegistrationSnapshot result;
    result.root = ScopeSnapshotAccess::capture(*compilation.root);
    result.units = compilation.compilationUnits;
    result.trees = compilation.syntaxTrees;
    for (auto& [name, package] : compilation.packageMap) {
        if (package != compilation.stdPkg)
            result.packages.push_back(package);
    }
    std::ranges::sort(result.packages, {}, [](auto package) { return package->name; });
    for (auto& [syntax, meta] : compilation.syntaxMetadata) {
        result.metadata.push_back({syntax, meta.tree, meta.defaultNetType, meta.timeScale,
                                   meta.unconnectedDrive, meta.cellDefine});
    }
    for (auto& [name, library] : compilation.libraryNameMap)
        result.libraries.push_back(library);
    std::ranges::sort(result.libraries, {}, [](auto lib) { return lib->name; });
    for (auto name : compilation.globalInstantiations)
        result.globalInstantiations.emplace_back(name);
    std::ranges::sort(result.globalInstantiations);
    result.anyElemsWithTimescales = compilation.anyElemsWithTimescales;
    return result;
}

nonstd::expected<void, std::string> CompilationRegistrationSnapshotAccess::restore(
    ast::Compilation& compilation, const CompilationRegistrationSnapshot& snapshot) {
    auto fail = [](std::string message) { return nonstd::make_unexpected(std::move(message)); };
    if (compilation.isFrozen() || compilation.finalized || compilation.finalizing ||
        !compilation.compilationUnits.empty() || !compilation.syntaxTrees.empty() ||
        !compilation.syntaxMetadata.empty() || !compilation.globalInstantiations.empty())
        return fail("registration restore requires an empty mutable destination");
    if (snapshot.root.members.size() != snapshot.units.size())
        return fail("registered unit root member count mismatch");
    if (compilation.packageMap.size() != 1 ||
        compilation.getPackage(compilation.stdPkg->name) != compilation.stdPkg)
        return fail("package registration restore requires an empty user registry");
    auto packages = compilation.packageMap;
    std::string_view previousPackage;
    bool firstPackage = true;
    for (auto package : snapshot.packages) {
        if (!package || &package->getCompilation() != &compilation || package->name.empty() ||
            (!firstPackage && package->name <= previousPackage) ||
            !packages.emplace(package->name, package).second)
            return fail("invalid registered package binding");
        previousPackage = package->name;
        firstPackage = false;
    }
    flat_hash_set<const ast::CompilationUnitSymbol*> units;
    for (size_t i = 0; i < snapshot.units.size(); i++) {
        auto unit = snapshot.units[i];
        if (!unit || &unit->getCompilation() != &compilation || !units.emplace(unit).second ||
            snapshot.root.members[i].symbol != unit)
            return fail("invalid registered unit root edge");
    }
    auto sourceManager = compilation.sourceManager;
    flat_hash_set<const syntax::SyntaxTree*> trees;
    for (auto& tree : snapshot.trees) {
        if (!tree || !trees.emplace(tree.get()).second)
            return fail("invalid registered syntax tree");
        if (!sourceManager)
            sourceManager = &tree->sourceManager();
        else if (sourceManager != &tree->sourceManager())
            return fail("registered trees have different source managers");
    }
    auto libraries = compilation.libraryNameMap;
    flat_hash_set<const SourceLibrary*> seenLibraries;
    for (auto library : snapshot.libraries) {
        if (!library || !seenLibraries.emplace(library).second)
            return fail("invalid registered source library");
        auto [it, inserted] = libraries.emplace(library->name, library);
        if (!inserted && it->second != library)
            return fail("conflicting registered source library identity");
    }
    for (auto unit : snapshot.units) {
        auto it = libraries.find(unit->sourceLibrary.name);
        if (it == libraries.end() || it->second != &unit->sourceLibrary)
            return fail("unregistered compilation unit library");
    }
    for (auto& tree : snapshot.trees) {
        if (auto library = tree->getSourceLibrary()) {
            auto it = libraries.find(library->name);
            if (it == libraries.end() || it->second != library)
                return fail("unregistered syntax tree library");
        }
    }
    decltype(compilation.syntaxMetadata) metadata;
    for (auto& entry : snapshot.metadata) {
        if (!entry.syntax || (entry.tree && !trees.contains(entry.tree)) ||
            (entry.unconnectedDrive != ast::UnconnectedDrive::None &&
             entry.unconnectedDrive != ast::UnconnectedDrive::Pull0 &&
             entry.unconnectedDrive != ast::UnconnectedDrive::Pull1))
            return fail("invalid registered syntax metadata");
        if (!metadata
                 .emplace(entry.syntax,
                          ast::Compilation::SyntaxMetadata{entry.tree, entry.defaultNetType,
                                                           entry.timeScale, entry.unconnectedDrive,
                                                           entry.cellDefine})
                 .second)
            return fail("duplicate registered syntax metadata");
    }
    if (!std::ranges::is_sorted(snapshot.globalInstantiations) ||
        std::adjacent_find(snapshot.globalInstantiations.begin(),
                           snapshot.globalInstantiations.end()) !=
            snapshot.globalInstantiations.end())
        return fail("invalid global instantiation names");
    decltype(compilation.globalInstantiations) instantiations;
    for (auto& name : snapshot.globalInstantiations) {
        auto copy = compilation.copyFrom(std::span<const char>(name.data(), name.size()));
        instantiations.emplace(copy.data(), copy.size());
    }
    auto savedTrees = snapshot.trees;
    auto savedUnits = snapshot.units;
    auto root = ScopeSnapshotAccess::restore(*compilation.root, snapshot.root);
    if (!root)
        return fail(root.error());
    compilation.compilationUnits = std::move(savedUnits);
    compilation.syntaxTrees = std::move(savedTrees);
    compilation.packageMap = std::move(packages);
    compilation.syntaxMetadata = std::move(metadata);
    compilation.libraryNameMap = std::move(libraries);
    compilation.globalInstantiations = std::move(instantiations);
    compilation.sourceManager = sourceManager;
    compilation.anyElemsWithTimescales = snapshot.anyElemsWithTimescales;
    compilation.cachedParseDiagnostics.reset();
    for (size_t i = 0; i < compilation.compilationUnits.size(); i++)
        SLANG_NOTE_CONSTRUCTION(RegisteredUnit);
    return {};
}

} // namespace slang::serialization::detail
