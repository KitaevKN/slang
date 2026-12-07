// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/DeclaredTypeSnapshot.h"
#include "Test.h"

#include "slang/ast/symbols/CompilationUnitSymbols.h"
#include "slang/ast/symbols/VariableSymbols.h"
#include "slang/ast/types/Type.h"

using namespace slang::serialization::detail;

TEST_CASE("Declared type snapshot preserves deferred syntax without binding", "[slcu]") {
    auto tree = SyntaxTree::fromText("int data [2] = '{1, 2};");
    Compilation destination;
    auto unit = destination.emplace<CompilationUnitSymbol>(destination,
                                                           destination.getDefaultLibrary());
    auto restored = destination.emplace<VariableSymbol>("data", SourceLocation{},
                                                        VariableLifetime::Static);
    unit->addMember(*restored);
    {
        Compilation producer;
        producer.addSyntaxTree(tree);
        auto source = producer.getCompilationUnits()[0]->getFirstMember();
        REQUIRE(source);
        auto declared = source->getDeclaredType();
        REQUIRE(declared);
        auto snapshot = DeclaredTypeSnapshotAccess::capture(*declared);
        REQUIRE(snapshot);
        CHECK(snapshot->initializerState == DeclaredTypeSnapshot::InitializerState::Unresolved);
        REQUIRE(snapshot->typeSyntax);
        REQUIRE(snapshot->dimensions);
        REQUIRE(snapshot->initializerSyntax);
        CHECK(snapshot->type == nullptr);
        snapshot->parent = restored;
        REQUIRE(DeclaredTypeSnapshotAccess::restore(*restored->getDeclaredType(), *snapshot));
        auto again = DeclaredTypeSnapshotAccess::capture(*declared);
        REQUIRE(again);
        CHECK(again->type == nullptr);
        CHECK(again->initializer == nullptr);
    }
    auto before = DeclaredTypeSnapshotAccess::capture(*restored->getDeclaredType());
    REQUIRE(before);
    CHECK(before->type == nullptr);
    CHECK(restored->getType().isUnpackedArray());
    CHECK(restored->getInitializer() != nullptr);
    auto after = DeclaredTypeSnapshotAccess::capture(*restored->getDeclaredType());
    REQUIRE(after);
    CHECK(after->type == &restored->getType());
    CHECK(after->initializer == restored->getInitializer());
    CHECK(after->initializerState == DeclaredTypeSnapshot::InitializerState::Expression);
    auto cached = destination.emplace<VariableSymbol>("cached", SourceLocation{},
                                                      VariableLifetime::Static);
    unit->addMember(*cached);
    after->parent = cached;
    REQUIRE(DeclaredTypeSnapshotAccess::restore(*cached->getDeclaredType(), *after));
    CHECK(&cached->getType() == after->type);
    CHECK(cached->getInitializer() == after->initializer);
}

TEST_CASE("Declared type snapshot preserves absent initializer and link state", "[slcu]") {
    Compilation compilation;
    auto unit = compilation.emplace<CompilationUnitSymbol>(compilation,
                                                           compilation.getDefaultLibrary());
    auto source = compilation.emplace<VariableSymbol>("a", SourceLocation{},
                                                      VariableLifetime::Static);
    auto target = compilation.emplace<VariableSymbol>("b", SourceLocation{},
                                                      VariableLifetime::Static);
    auto linked = compilation.emplace<VariableSymbol>("c", SourceLocation{},
                                                      VariableLifetime::Static);
    unit->addMember(*source);
    unit->addMember(*target);
    unit->addMember(*linked);
    source->setType(compilation.getIntType());
    CHECK(source->getInitializer() == nullptr);
    auto snapshot = DeclaredTypeSnapshotAccess::capture(*source->getDeclaredType());
    REQUIRE(snapshot);
    CHECK(snapshot->initializerState == DeclaredTypeSnapshot::InitializerState::Absent);
    CHECK(snapshot->initializer == nullptr);
    snapshot->parent = target;
    snapshot->overrideIndex = (1u << 30) - 1;
    REQUIRE(DeclaredTypeSnapshotAccess::restore(*target->getDeclaredType(), *snapshot));
    auto again = DeclaredTypeSnapshotAccess::capture(*target->getDeclaredType());
    REQUIRE(again);
    CHECK(again->initializerState == DeclaredTypeSnapshot::InitializerState::Absent);
    CHECK(again->overrideIndex == snapshot->overrideIndex);
    CHECK(target->getInitializer() == nullptr);
    CHECK(&target->getType() == &compilation.getIntType());
    linked->getDeclaredType()->setLink(*target->getDeclaredType());
    auto link = DeclaredTypeSnapshotAccess::capture(*linked->getDeclaredType());
    REQUIRE(link);
    CHECK(link->hasLink);
    CHECK(link->link == target->getDeclaredType());
    CHECK(link->typeSyntax == nullptr);
    auto copy = compilation.emplace<VariableSymbol>("d", SourceLocation{},
                                                    VariableLifetime::Static);
    unit->addMember(*copy);
    link->parent = copy;
    REQUIRE(DeclaredTypeSnapshotAccess::restore(*copy->getDeclaredType(), *link));
    CHECK(copy->getDeclaredType()->getLinkTarget() == target->getDeclaredType());
    CHECK(&copy->getType() == &compilation.getIntType());
}

TEST_CASE("Declared type restore rejects invalid states before mutation", "[slcu]") {
    Compilation compilation;
    auto source = compilation.emplace<VariableSymbol>("a", SourceLocation{},
                                                      VariableLifetime::Static);
    auto snapshot = DeclaredTypeSnapshotAccess::capture(*source->getDeclaredType());
    REQUIRE(snapshot);
    snapshot->overrideIndex = 1u << 30;
    CHECK_FALSE(DeclaredTypeSnapshotAccess::restore(*source->getDeclaredType(), *snapshot));
    snapshot->overrideIndex = 0;
    snapshot->hasLink = true;
    snapshot->link = source->getDeclaredType();
    CHECK_FALSE(DeclaredTypeSnapshotAccess::restore(*source->getDeclaredType(), *snapshot));
    snapshot->hasLink = false;
    snapshot->link = nullptr;
    snapshot->initializerState = DeclaredTypeSnapshot::InitializerState::Expression;
    CHECK_FALSE(DeclaredTypeSnapshotAccess::restore(*source->getDeclaredType(), *snapshot));
    auto again = DeclaredTypeSnapshotAccess::capture(*source->getDeclaredType());
    REQUIRE(again);
    CHECK(again->type == nullptr);
    CHECK_FALSE(again->hasLink);
    CHECK(again->initializerState == DeclaredTypeSnapshot::InitializerState::Unresolved);
}
