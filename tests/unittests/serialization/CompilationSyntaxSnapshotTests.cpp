// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/CompilationRegistrationSnapshot.h"
#include "../../../source/serialization/CompilationUnitSnapshot.h"
#include "Test.h"

#include "slang/syntax/AllSyntax.h"

using namespace slang::serialization::detail;

TEST_CASE("Compilation syntax indexes restore exact early state", "[slcu]") {
    Compilation destination;
    CompilationSyntaxSnapshot state;
    std::shared_ptr<SyntaxTree> tree;
    auto unit = CompilationUnitSnapshotAccess::allocate(destination,
                                                        destination.getDefaultLibrary());
    REQUIRE(unit);
    {
        Compilation producer;
        tree = SyntaxTree::fromText(R"(
extern module m(input logic a);
function int C::f(); return 1; endfunction
constraint C::c { 1; }
)");
        producer.addSyntaxTree(tree);
        producer.noteReference(tree->root(), false);
        producer.noteReference(tree->root(), true);
        auto snapshot = CompilationRegistrationSnapshotAccess::captureSyntaxState(producer);
        REQUIRE(snapshot);
        REQUIRE(snapshot->externDefinitions.size() == 1);
        REQUIRE(snapshot->outOfBlockDeclarations.size() == 2);
        REQUIRE(snapshot->referenceUsage.size() == 1);
        CHECK(snapshot->externDefinitions[0].scope ==
              &CompilationRegistrationSnapshotAccess::getRoot(producer));
        for (auto& entry : snapshot->outOfBlockDeclarations) {
            CHECK(entry.scope == producer.getCompilationUnits()[0]);
            CHECK_FALSE(entry.used);
            auto [syntax, index, used] = producer.findOutOfBlockDecl(*entry.scope, entry.className,
                                                                     entry.declName);
            REQUIRE(used);
            CHECK(syntax == entry.syntax);
            CHECK(index == entry.index);
            *used = entry.declName == "f";
        }
        snapshot = CompilationRegistrationSnapshotAccess::captureSyntaxState(producer);
        REQUIRE(snapshot);
        state = std::move(*snapshot);
        for (auto& entry : state.externDefinitions)
            entry.scope = &CompilationRegistrationSnapshotAccess::getRoot(destination);
        for (auto& entry : state.outOfBlockDeclarations)
            entry.scope = *unit;
    }
    auto externSyntax = state.externDefinitions[0].syntax;
    auto read = state.referenceUsage[0];
    REQUIRE(read.read);
    REQUIRE(read.written);
    CHECK(destination.getExternDefinition("m", CompilationRegistrationSnapshotAccess::getRoot(
                                                   destination)) == nullptr);
    REQUIRE(CompilationRegistrationSnapshotAccess::restoreSyntaxState(destination, state));
    CHECK_FALSE(CompilationRegistrationSnapshotAccess::restoreSyntaxState(destination, state));
    CHECK(destination.getExternDefinition("m", CompilationRegistrationSnapshotAccess::getRoot(
                                                   destination)) == externSyntax);
    for (auto& entry : state.outOfBlockDeclarations) {
        auto [syntax, index, used] = destination.findOutOfBlockDecl(**unit, entry.className,
                                                                    entry.declName);
        CHECK(syntax == entry.syntax);
        CHECK(index == entry.index);
        REQUIRE(used);
        CHECK(*used == (entry.declName == "f"));
    }
    state = {};
    auto [syntax, index, used] = destination.findOutOfBlockDecl(**unit, "C", "f");
    REQUIRE(syntax);
    REQUIRE(used);
    CHECK(*used);
    CHECK(index != SymbolIndex{});
    CHECK(destination.isReferenced(tree->root()) == std::pair{true, true});
    auto again = CompilationRegistrationSnapshotAccess::captureSyntaxState(destination);
    REQUIRE(again);
    CHECK(again->externDefinitions.size() == 1);
    CHECK(again->outOfBlockDeclarations.size() == 2);
}

TEST_CASE("Compilation syntax indexes validate before table publication", "[slcu]") {
    Compilation producer;
    auto tree = SyntaxTree::fromText("extern module m; function int C::f(); return 1; endfunction");
    producer.addSyntaxTree(tree);
    producer.noteReference(tree->root(), false);
    auto snapshot = CompilationRegistrationSnapshotAccess::captureSyntaxState(producer);
    REQUIRE(snapshot);
    REQUIRE(snapshot->externDefinitions.size() == 1);
    REQUIRE(snapshot->outOfBlockDeclarations.size() == 1);
    Compilation destination;
    auto unit = CompilationUnitSnapshotAccess::allocate(destination,
                                                        destination.getDefaultLibrary());
    REQUIRE(unit);
    snapshot->externDefinitions[0].scope = &CompilationRegistrationSnapshotAccess::getRoot(
        destination);
    snapshot->outOfBlockDeclarations[0].scope = *unit;
    auto invalid = *snapshot;
    SECTION("Foreign scope") {
        invalid.outOfBlockDeclarations[0].scope = producer.getCompilationUnits()[0];
    }
    SECTION("Extern unit scope") {
        invalid.externDefinitions[0].scope = *unit;
    }
    SECTION("Extern name") {
        invalid.externDefinitions[0].name = "wrong";
    }
    SECTION("Extern kind") {
        invalid.externDefinitions[0].syntax = &tree->root();
    }
    SECTION("Duplicate extern") {
        invalid.externDefinitions.push_back(invalid.externDefinitions[0]);
    }
    SECTION("Out-of-block name") {
        invalid.outOfBlockDeclarations[0].declName = "wrong";
    }
    SECTION("Out-of-block kind") {
        invalid.outOfBlockDeclarations[0].syntax = &tree->root();
    }
    SECTION("Out-of-block index") {
        invalid.outOfBlockDeclarations[0].index = SymbolIndex{};
    }
    SECTION("Duplicate out-of-block declaration") {
        invalid.outOfBlockDeclarations.push_back(invalid.outOfBlockDeclarations[0]);
    }
    SECTION("Reference flags") {
        invalid.referenceUsage[0].read = false;
    }
    SECTION("Reference syntax") {
        invalid.referenceUsage[0].syntax = nullptr;
    }
    SECTION("Duplicate reference") {
        invalid.referenceUsage.push_back(invalid.referenceUsage[0]);
    }
    CHECK_FALSE(CompilationRegistrationSnapshotAccess::restoreSyntaxState(destination, invalid));
    auto empty = CompilationRegistrationSnapshotAccess::captureSyntaxState(destination);
    REQUIRE(empty);
    CHECK(empty->externDefinitions.empty());
    CHECK(empty->outOfBlockDeclarations.empty());
    CHECK(empty->referenceUsage.empty());
    REQUIRE(CompilationRegistrationSnapshotAccess::restoreSyntaxState(destination, *snapshot));
}
