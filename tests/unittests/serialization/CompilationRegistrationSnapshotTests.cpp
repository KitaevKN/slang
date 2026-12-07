// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/CompilationRegistrationSnapshot.h"
#include "../../../source/serialization/CompilationUnitSnapshot.h"
#include "../../../source/serialization/DefinitionRegistrySnapshot.h"
#include "../../../source/serialization/PackageSnapshot.h"
#include "Test.h"

#include "slang/ast/symbols/InstanceSymbols.h"
#include "slang/ast/symbols/MemberSymbols.h"
#include "slang/syntax/AllSyntax.h"

using namespace slang::serialization::detail;

TEST_CASE("Imported source libraries retain receiving identities", "[slcu]") {
    Compilation destination;
    const SourceLibrary* restored = nullptr;
    {
        std::vector<SourceLibrary> libraries{destination.getDefaultLibrary(),
                                             SourceLibrary{"cells", 3}};
        libraries[1].includeDirs = {"include", "vendor/cells"};
        auto result = CompilationRegistrationSnapshotAccess::restoreLibraries(destination,
                                                                              libraries);
        REQUIRE(result);
        REQUIRE(result->size() == 2);
        CHECK((*result)[0] == &destination.getDefaultLibrary());
        restored = (*result)[1];
        CHECK(restored != &libraries[1]);
        CHECK(destination.getSourceLibrary("cells") == nullptr);
        auto again = CompilationRegistrationSnapshotAccess::restoreLibraries(destination,
                                                                             libraries);
        REQUIRE(again);
        CHECK(*again == *result);
        libraries[1].name = "changed";
        libraries[1].includeDirs.clear();
    }
    CHECK(restored->name == "cells");
    CHECK(restored->priority == 3);
    CHECK_FALSE(restored->isDefault);
    REQUIRE(restored->includeDirs.size() == 2);
    CHECK(restored->includeDirs[1] == "vendor/cells");
    auto registration = CompilationRegistrationSnapshotAccess::capture(destination);
    REQUIRE(registration);
    registration->libraries.push_back(restored);
    REQUIRE(CompilationRegistrationSnapshotAccess::restore(destination, *registration));
    CHECK(destination.getSourceLibrary("cells") == restored);
    auto again = CompilationRegistrationSnapshotAccess::restoreLibraries(destination,
                                                                         std::span(restored, 1));
    REQUIRE(again);
    CHECK(again->front() == restored);
}

TEST_CASE("Imported source library conflicts retain no partial state", "[slcu]") {
    Compilation destination;
    std::vector<SourceLibrary> libraries{SourceLibrary{"cells", 3},
                                         destination.getDefaultLibrary()};
    SECTION("Priority") {
        libraries[1].priority--;
    }
    SECTION("Default status") {
        libraries[1].isDefault = false;
    }
    SECTION("Include paths") {
        libraries[1].includeDirs.push_back("conflicting");
    }
    SECTION("Duplicate name") {
        libraries[1] = libraries[0];
    }
    CHECK_FALSE(CompilationRegistrationSnapshotAccess::restoreLibraries(destination, libraries));
    CHECK(destination.getSourceLibrary("cells") == nullptr);
    libraries.resize(1);
    libraries[0].priority = 17;
    auto result = CompilationRegistrationSnapshotAccess::restoreLibraries(destination, libraries);
    REQUIRE(result);
    CHECK(result->front()->priority == 17);
    destination.freeze();
    CHECK_FALSE(CompilationRegistrationSnapshotAccess::restoreLibraries(destination, libraries));
    destination.unfreeze();
    destination.getRoot();
    CHECK_FALSE(CompilationRegistrationSnapshotAccess::restoreLibraries(destination, libraries));
}

TEST_CASE("Compilation registration restores native package lookup bindings", "[slcu]") {
    Compilation destination;
    const PackageSymbol* restored = nullptr;
    {
        Compilation producer;
        producer.addSyntaxTree(SyntaxTree::fromText("package p; endpackage"));
        auto registration = CompilationRegistrationSnapshotAccess::capture(producer);
        REQUIRE(registration);
        REQUIRE(registration->packages.size() == 1);
        CHECK(registration->packages[0] == producer.getPackage("p"));
        auto package = PackageSnapshotAccess::capture(producer, *registration->packages[0]);
        REQUIRE(package);
        package->defaultNetType = &destination.getWireNetType();
        auto local = PackageSnapshotAccess::restore(destination, *package);
        REQUIRE(local);
        restored = *local;
        CHECK(destination.getPackage("p") == nullptr);
        auto unit = CompilationUnitSnapshotAccess::restore(
            destination, destination.getDefaultLibrary(),
            CompilationUnitSnapshotAccess::capture(*registration->units[0]));
        REQUIRE(unit);
        registration->units[0] = *unit;
        registration->root.members[0].symbol = *unit;
        registration->libraries = {&destination.getDefaultLibrary()};
        CHECK_FALSE(CompilationRegistrationSnapshotAccess::restore(destination, *registration));
        CHECK((*unit)->getParentScope() == nullptr);
        CHECK(destination.getPackage("p") == nullptr);
        registration->packages = {restored};
        auto invalid = *registration;
        invalid.packages.push_back(restored);
        CHECK_FALSE(CompilationRegistrationSnapshotAccess::restore(destination, invalid));
        invalid.packages = {&destination.getStdPackage()};
        CHECK_FALSE(CompilationRegistrationSnapshotAccess::restore(destination, invalid));
        invalid.packages = {nullptr};
        CHECK_FALSE(CompilationRegistrationSnapshotAccess::restore(destination, invalid));
        CHECK((*unit)->getParentScope() == nullptr);
        REQUIRE(CompilationRegistrationSnapshotAccess::restore(destination, *registration));
    }
    CHECK(destination.getPackage("p") == restored);
    CHECK(destination.getPackage("std") == &destination.getStdPackage());
    auto snapshot = CompilationRegistrationSnapshotAccess::capture(destination);
    REQUIRE(snapshot);
    REQUIRE(snapshot->packages.size() == 1);
    CHECK(snapshot->packages[0] == restored);
}

TEST_CASE("Registered native definitions elaborate after producer destruction", "[slcu]") {
    Compilation destination;
    const DefinitionSymbol* restoredDefinition = nullptr;
    const CompilationUnitSymbol* restoredUnit = nullptr;
    {
        Compilation producer;
        auto tree = SyntaxTree::fromText(R"(
`timescale 1ns/1ps
module top #(parameter int N = 3);
    logic [N-1:0] value;
endmodule
)");
        producer.addSyntaxTree(tree);
        auto registration = CompilationRegistrationSnapshotAccess::capture(producer);
        auto registry = DefinitionRegistrySnapshotAccess::capture(producer);
        REQUIRE(registration);
        REQUIRE(registry);
        REQUIRE(registration->units.size() == 1);
        REQUIRE(registry->ownedDefinitions.size() == 1);
        auto sourceUnit = registration->units[0];
        auto unitState = CompilationUnitSnapshotAccess::capture(*sourceUnit);
        auto unit = CompilationUnitSnapshotAccess::restore(destination,
                                                           destination.getDefaultLibrary(),
                                                           unitState);
        REQUIRE(unit);
        restoredUnit = *unit;
        auto scope = ScopeSnapshotAccess::capture(*sourceUnit);
        REQUIRE(scope.imports);
        REQUIRE(scope.imports->directives.size() == 1);
        auto import = destination.emplace<WildcardImportSymbol>("std", SourceLocation::NoLocation);
        import->setPackage(destination.getStdPackage());
        scope.imports->directives[0] = import;
        REQUIRE(ScopeSnapshotAccess::restore(**unit, scope));
        registration->units[0] = *unit;
        registration->root.members[0].symbol = *unit;
        for (auto& library : registration->libraries)
            if (library == &producer.getDefaultLibrary())
                library = &destination.getDefaultLibrary();
        for (auto& metadata : registration->metadata)
            metadata.defaultNetType = &destination.getWireNetType();
        REQUIRE(CompilationRegistrationSnapshotAccess::restore(destination, *registration));

        auto definition = DefinitionSnapshotAccess::capture(*registry->ownedDefinitions[0]);
        REQUIRE(definition);
        definition->parent = *unit;
        definition->defaultNetType = &destination.getWireNetType();
        definition->sourceLibrary = &destination.getDefaultLibrary();
        auto restored = DefinitionSnapshotAccess::restore(destination, *definition);
        REQUIRE(restored);
        restoredDefinition = restored->get();
        registry->ownedDefinitions[0] = restored->get();
        for (auto& entry : registry->names)
            entry.definitions[0] = restored->get();
        for (auto& entry : registry->syntax)
            entry.definition = restored->get();
        std::vector<std::unique_ptr<DefinitionSymbol>> storage;
        storage.push_back(std::move(*restored));
        REQUIRE(DefinitionRegistrySnapshotAccess::restore(destination, *registry, storage));
    }
    REQUIRE(destination.getCompilationUnits().size() == 1);
    CHECK(destination.getCompilationUnits()[0] == restoredUnit);
    REQUIRE(destination.getSyntaxTrees().size() == 1);
    CHECK(destination.getDefinition(
              *restoredUnit, restoredDefinition->getSyntax()->as<ModuleDeclarationSyntax>()) ==
          restoredDefinition);
    auto registration = CompilationRegistrationSnapshotAccess::capture(destination);
    REQUIRE(registration);
    CHECK(registration->anyElemsWithTimescales);
    REQUIRE(registration->metadata.size() == 1);
    CHECK(registration->metadata[0].tree == destination.getSyntaxTrees()[0].get());
    auto& root = destination.getRoot();
    REQUIRE(root.topInstances.size() == 1);
    CHECK(&root.topInstances[0]->getDefinition() == restoredDefinition);
    CHECK(destination.getAllDiagnostics().empty());
}

TEST_CASE("Compilation registration validates before root publication", "[slcu]") {
    Compilation producer;
    producer.addSyntaxTree(SyntaxTree::fromText("module m; missing child(); endmodule"));
    auto snapshot = CompilationRegistrationSnapshotAccess::capture(producer);
    REQUIRE(snapshot);
    REQUIRE(snapshot->globalInstantiations == std::vector<std::string>{"missing"});
    Compilation destination;
    CHECK_FALSE(CompilationRegistrationSnapshotAccess::restore(destination, *snapshot));
    CHECK(destination.getCompilationUnits().empty());
    CHECK(destination.getSyntaxTrees().empty());
    auto unit = CompilationUnitSnapshotAccess::restore(destination, destination.getDefaultLibrary(),
                                                       CompilationUnitSnapshotAccess::capture(
                                                           *snapshot->units[0]));
    REQUIRE(unit);
    snapshot->units[0] = *unit;
    snapshot->root.members[0].symbol = *unit;
    snapshot->libraries = {&destination.getDefaultLibrary()};
    for (auto& metadata : snapshot->metadata)
        metadata.defaultNetType = &destination.getWireNetType();
    auto invalid = *snapshot;
    invalid.metadata.push_back(invalid.metadata[0]);
    CHECK_FALSE(CompilationRegistrationSnapshotAccess::restore(destination, invalid));
    CHECK((*unit)->getParentScope() == nullptr);
    CHECK(destination.getSyntaxTrees().empty());
    invalid = *snapshot;
    invalid.globalInstantiations.push_back("missing");
    CHECK_FALSE(CompilationRegistrationSnapshotAccess::restore(destination, invalid));
    CHECK((*unit)->getParentScope() == nullptr);
    REQUIRE(CompilationRegistrationSnapshotAccess::restore(destination, *snapshot));
    CHECK((*unit)->getParentScope() != nullptr);
    CHECK_FALSE(CompilationRegistrationSnapshotAccess::restore(destination, *snapshot));
    auto again = CompilationRegistrationSnapshotAccess::capture(destination);
    REQUIRE(again);
    CHECK(again->globalInstantiations == snapshot->globalInstantiations);
}
