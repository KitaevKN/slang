// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/CompilationUnitSnapshot.h"
#include "../../../source/serialization/DeclaredTypeSnapshot.h"
#include "../../../source/serialization/ScopeSnapshot.h"
#include "../../../source/serialization/TypeAliasSnapshot.h"
#include "Test.h"

using namespace slang::serialization::detail;

TEST_CASE("Type alias snapshots preserve pending canonical and declared types", "[slcu]") {
    auto tree = SyntaxTree::fromText("typedef int item_t;");
    REQUIRE(tree->diagnostics().empty());
    TypeAliasSnapshot saved;
    DeclaredTypeSnapshot declared;
    {
        Compilation producer;
        producer.addSyntaxTree(tree);
        auto source = producer.getCompilationUnits()[0]->getFirstMember();
        REQUIRE(source);
        REQUIRE(source->kind == SymbolKind::TypeAlias);
        auto& alias = source->as<TypeAliasType>();
        auto snapshot = TypeAliasSnapshotAccess::capture(producer, alias);
        REQUIRE(snapshot);
        saved = *snapshot;
        CHECK(saved.type.canonical == nullptr);
        CHECK_FALSE(saved.declaredInterfaceBased);
        auto target = DeclaredTypeSnapshotAccess::capture(alias.targetType);
        REQUIRE(target);
        declared = *target;
        CHECK(declared.type == nullptr);
        REQUIRE(declared.typeSyntax);
    }
    Compilation destination;
    auto restored = TypeAliasSnapshotAccess::restore(destination, saved);
    REQUIRE(restored);
    auto alias = *restored;
    CHECK(alias->name == "item_t");
    CHECK(alias->getParentScope() == nullptr);
    CHECK(TypeSnapshotAccess::capture(destination, *alias)->canonical == nullptr);
    declared.parent = alias;
    REQUIRE(DeclaredTypeSnapshotAccess::restore(alias->targetType, declared));
    CHECK(DeclaredTypeSnapshotAccess::capture(alias->targetType)->type == nullptr);
    auto unit = CompilationUnitSnapshotAccess::restore(destination, destination.getDefaultLibrary(),
                                                       {});
    REQUIRE(unit);
    ScopeSnapshot scope;
    scope.members = {{alias, 1}};
    scope.names.emplace_back("item_t", alias);
    REQUIRE(ScopeSnapshotAccess::restore(**unit, scope));
    CHECK(&alias->getCanonicalType() == &destination.getIntType());
    CHECK(TypeSnapshotAccess::capture(destination, *alias)->canonical == &destination.getIntType());
}

TEST_CASE("Type alias snapshots restore cached canonical identity and forward declarations",
          "[slcu]") {
    TypeAliasSnapshot saved;
    DeclaredTypeSnapshot declared;
    {
        Compilation producer;
        auto alias = producer.emplace<TypeAliasType>("cached_t", SourceLocation{});
        alias->targetType.setType(producer.getIntType());
        alias->visibility = Visibility::Protected;
        auto forward = producer.emplace<ForwardingTypedefSymbol>("cached_t", SourceLocation{},
                                                                 ForwardTypeRestriction::None);
        alias->addForwardDecl(*forward);
        CHECK(&alias->getCanonicalType() == &producer.getIntType());
        auto snapshot = TypeAliasSnapshotAccess::capture(producer, *alias);
        REQUIRE(snapshot);
        saved = *snapshot;
        CHECK(saved.firstForward == forward);
        CHECK(saved.type.canonical == &producer.getIntType());
        auto target = DeclaredTypeSnapshotAccess::capture(alias->targetType);
        REQUIRE(target);
        declared = *target;
    }
    Compilation destination;
    auto forward = destination.emplace<ForwardingTypedefSymbol>("cached_t", SourceLocation{},
                                                                ForwardTypeRestriction::None);
    saved.firstForward = forward;
    saved.type.canonical = &destination.getIntType();
    auto restored = TypeAliasSnapshotAccess::restore(destination, saved);
    REQUIRE(restored);
    CHECK((*restored)->visibility == Visibility::Protected);
    CHECK((*restored)->getFirstForwardDecl() == forward);
    // Resolving the canonical cache must not touch the still-empty embedded type.
    CHECK(&(*restored)->getCanonicalType() == &destination.getIntType());
    CHECK(DeclaredTypeSnapshotAccess::capture((*restored)->targetType)->type == nullptr);
    declared.parent = *restored;
    declared.type = &destination.getIntType();
    REQUIRE(DeclaredTypeSnapshotAccess::restore((*restored)->targetType, declared));
    CHECK(&(*restored)->targetType.getType() == &destination.getIntType());
    auto invalid = saved;
    invalid.type.canonical = *restored;
    CHECK_FALSE(TypeAliasSnapshotAccess::restore(destination, invalid));
    invalid = saved;
    invalid.visibility = Visibility(255);
    CHECK_FALSE(TypeAliasSnapshotAccess::restore(destination, invalid));
    invalid = saved;
    invalid.type.common.kind = SymbolKind::Variable;
    CHECK_FALSE(TypeAliasSnapshotAccess::restore(destination, invalid));
    CHECK_FALSE(TypeSnapshotAccess::restore(destination, **restored, saved.type));
}

TEST_CASE("Interface based alias capture and restore do not resolve its dotted target", "[slcu]") {
    auto tree = SyntaxTree::fromText("typedef bus.payload item_t;");
    REQUIRE(tree->diagnostics().empty());
    TypeAliasSnapshot saved;
    {
        Compilation producer;
        producer.addSyntaxTree(tree);
        auto source = producer.getCompilationUnits()[0]->getFirstMember();
        REQUIRE(source);
        auto snapshot = TypeAliasSnapshotAccess::capture(producer, source->as<TypeAliasType>());
        REQUIRE(snapshot);
        saved = *snapshot;
        CHECK(saved.declaredInterfaceBased);
        CHECK(saved.type.canonical == nullptr);
    }
    Compilation destination;
    auto restored = TypeAliasSnapshotAccess::restore(destination, saved);
    REQUIRE(restored);
    CHECK((*restored)->isInterfaceBased());
    CHECK(TypeSnapshotAccess::capture(destination, **restored)->canonical == nullptr);
    CHECK(DeclaredTypeSnapshotAccess::capture((*restored)->targetType)->type == nullptr);
}

TEST_CASE("Common type snapshots require remapped canonical identity and receiving ownership",
          "[slcu]") {
    Compilation producer;
    auto source = producer.emplace<PredefinedIntegerType>(PredefinedIntegerType::Int);
    auto saved = TypeSnapshotAccess::capture(producer, *source);
    REQUIRE(saved);
    CHECK(saved->canonical == source);
    Compilation destination;
    auto type = destination.emplace<PredefinedIntegerType>(PredefinedIntegerType::Int);
    CHECK_FALSE(TypeSnapshotAccess::restore(destination, *type, *saved));
    saved->canonical = nullptr;
    CHECK_FALSE(TypeSnapshotAccess::restore(destination, *type, *saved));
    saved->canonical = type;
    REQUIRE(TypeSnapshotAccess::restore(destination, *type, *saved));
    CHECK(&type->getCanonicalType() == type);
    auto unit = CompilationUnitSnapshotAccess::restore(producer, producer.getDefaultLibrary(), {});
    REQUIRE(unit);
    ScopeSnapshot scope;
    scope.members = {{source, 1}};
    REQUIRE(ScopeSnapshotAccess::restore(**unit, scope));
    auto alias = destination.emplace<TypeAliasType>("", SourceLocation{});
    TypeSnapshot foreign{SymbolSnapshotAccess::capture(destination, *alias), source};
    CHECK_FALSE(TypeSnapshotAccess::restore(destination, *alias, foreign));
    CHECK(TypeSnapshotAccess::capture(destination, *alias)->canonical == nullptr);
    auto forward = producer.emplace<ForwardingTypedefSymbol>("t", SourceLocation{},
                                                             ForwardTypeRestriction::None);
    auto otherUnit = CompilationUnitSnapshotAccess::restore(producer, producer.getDefaultLibrary(),
                                                            {});
    REQUIRE(otherUnit);
    scope.members = {{forward, 1}};
    REQUIRE(ScopeSnapshotAccess::restore(**otherUnit, scope));
    auto aliasState = TypeAliasSnapshotAccess::capture(destination, *alias);
    REQUIRE(aliasState);
    aliasState->firstForward = forward;
    CHECK_FALSE(TypeAliasSnapshotAccess::restore(destination, *aliasState));
}

TEST_CASE("Alias fixups preserve preallocated identities and embedded links", "[slcu]") {
    TypeAliasSnapshot firstSaved, secondSaved;
    DeclaredTypeSnapshot firstType, secondType;
    {
        Compilation producer;
        auto first = producer.emplace<TypeAliasType>("first_t", SourceLocation{});
        auto second = producer.emplace<TypeAliasType>("second_t", SourceLocation{});
        first->targetType.setType(*second);
        second->targetType.setType(producer.getIntType());
        auto firstState = TypeAliasSnapshotAccess::capture(producer, *first);
        auto secondState = TypeAliasSnapshotAccess::capture(producer, *second);
        REQUIRE(firstState);
        REQUIRE(secondState);
        firstSaved = *firstState;
        secondSaved = *secondState;
        firstType = *DeclaredTypeSnapshotAccess::capture(first->targetType);
        secondType = *DeclaredTypeSnapshotAccess::capture(second->targetType);
    }
    Compilation destination;
    auto first = destination.emplace<TypeAliasType>("", SourceLocation{});
    auto second = destination.emplace<TypeAliasType>("", SourceLocation{});
    auto firstEmbedded = &first->targetType;
    auto secondEmbedded = &second->targetType;
    firstType.parent = first;
    firstType.type = second;
    secondType.parent = second;
    secondType.type = &destination.getIntType();
    REQUIRE(DeclaredTypeSnapshotAccess::restore(*firstEmbedded, firstType));
    REQUIRE(DeclaredTypeSnapshotAccess::restore(*secondEmbedded, secondType));
    REQUIRE(TypeAliasSnapshotAccess::restore(destination, *second, secondSaved));
    REQUIRE(TypeAliasSnapshotAccess::restore(destination, *first, firstSaved));
    CHECK(&first->targetType == firstEmbedded);
    CHECK(&second->targetType == secondEmbedded);
    CHECK(&first->targetType.getType() == second);
    CHECK(first->name == "first_t");
    CHECK(second->name == "second_t");
    CHECK(TypeSnapshotAccess::capture(destination, *first)->canonical == nullptr);
    CHECK(TypeSnapshotAccess::capture(destination, *second)->canonical == nullptr);
    CHECK(&first->getCanonicalType() == &destination.getIntType());
}
