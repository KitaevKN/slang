// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/CompilationUnitSnapshot.h"
#include "../../../source/serialization/DeclaredTypeSnapshot.h"
#include "../../../source/serialization/ScopeSnapshot.h"
#include "../../../source/serialization/TypeAliasSnapshot.h"
#include "../../../source/serialization/TypeParameterSnapshot.h"
#include "Test.h"

#include "slang/syntax/AllSyntax.h"

using namespace slang::serialization::detail;

TEST_CASE("Type parameter restore preserves its preallocated alias and declared type links",
          "[slcu]") {
    auto tree = SyntaxTree::fromText("parameter type T = int;");
    REQUIRE(tree->diagnostics().empty());
    TypeParameterSnapshot saved;
    TypeAliasSnapshot aliasState;
    DeclaredTypeSnapshot parameterType, aliasType;
    SymbolScopeSnapshot aliasScope;
    {
        Compilation producer;
        producer.addSyntaxTree(tree);
        auto source = producer.getCompilationUnits()[0]->getFirstMember();
        REQUIRE(source);
        REQUIRE(source->kind == SymbolKind::TypeParameter);
        auto& parameter = const_cast<TypeParameterSymbol&>(source->as<TypeParameterSymbol>());
        parameterType = *DeclaredTypeSnapshotAccess::capture(parameter.targetType);
        parameter.defaultValSyntax = parameterType.typeSyntax;
        auto snapshot = TypeParameterSnapshotAccess::capture(producer, parameter);
        REQUIRE(snapshot);
        saved = *snapshot;
        CHECK(saved.typeAlias == &parameter.getTypeAlias());
        aliasState = *TypeAliasSnapshotAccess::capture(producer, *saved.typeAlias);
        aliasScope = captureSymbolScope(*saved.typeAlias);
        aliasType = *DeclaredTypeSnapshotAccess::capture(saved.typeAlias->targetType);
        CHECK(aliasType.hasLink);
        CHECK(aliasType.link == &parameter.targetType);
        CHECK(parameterType.type == nullptr);
        CHECK(aliasType.type == nullptr);
        CHECK(aliasState.type.canonical == nullptr);
    }
    Compilation destination;
    auto alias = destination.emplace<TypeAliasType>("", SourceLocation{});
    saved.typeAlias = alias;
    auto restored = TypeParameterSnapshotAccess::restore(destination, saved);
    REQUIRE(restored);
    auto parameter = *restored;
    CHECK(&parameter->getTypeAlias() == alias);
    CHECK(parameter->name == "T");
    CHECK(parameter->isLocalParam() == saved.isLocal);
    CHECK(parameter->isPortParam() == saved.isPort);
    CHECK(parameter->defaultValSyntax == saved.defaultValSyntax);
    CHECK(parameter->getParentScope() == nullptr);
    CHECK(alias->name.empty());
    CHECK(alias->getParentScope() == nullptr);
    CHECK(alias->getSyntax() == nullptr);
    auto emptyAlias = DeclaredTypeSnapshotAccess::capture(alias->targetType);
    REQUIRE(emptyAlias);
    CHECK_FALSE(emptyAlias->hasLink);
    CHECK(emptyAlias->type == nullptr);
    REQUIRE(TypeAliasSnapshotAccess::restore(destination, *alias, aliasState));
    parameterType.parent = parameter;
    aliasType.parent = alias;
    aliasType.link = &parameter->targetType;
    REQUIRE(DeclaredTypeSnapshotAccess::restore(parameter->targetType, parameterType));
    REQUIRE(DeclaredTypeSnapshotAccess::restore(alias->targetType, aliasType));
    CHECK(parameter->targetType.getFlags() == parameterType.flags);
    CHECK(DeclaredTypeSnapshotAccess::capture(alias->targetType)->link == &parameter->targetType);
    auto unit = CompilationUnitSnapshotAccess::restore(destination, destination.getDefaultLibrary(),
                                                       {});
    REQUIRE(unit);
    ScopeSnapshot scope;
    scope.members = {{parameter, 1}};
    scope.names.emplace_back("T", parameter);
    REQUIRE(ScopeSnapshotAccess::restore(**unit, scope));
    aliasScope.parent = *unit;
    SymbolScopeRestore attachment{alias, aliasScope};
    REQUIRE(restoreSymbolScopes(destination, std::span(&attachment, 1)));
    CHECK((*unit)->getLastMember() == parameter);
    CHECK(&alias->getCanonicalType() == &destination.getIntType());
    CHECK(&parameter->targetType.getType() == &destination.getIntType());
    CHECK(DeclaredTypeSnapshotAccess::capture(alias->targetType)->link == &parameter->targetType);
}

TEST_CASE("Type parameter snapshots preserve flags and restrictions without mutating their alias",
          "[slcu]") {
    for (auto restriction :
         {ForwardTypeRestriction::None, ForwardTypeRestriction::Enum,
          ForwardTypeRestriction::Struct, ForwardTypeRestriction::Union,
          ForwardTypeRestriction::Class, ForwardTypeRestriction::InterfaceClass}) {
        TypeParameterSnapshot saved;
        {
            Compilation producer;
            auto unit = CompilationUnitSnapshotAccess::restore(producer,
                                                               producer.getDefaultLibrary(), {});
            REQUIRE(unit);
            auto parameter = producer.emplace<TypeParameterSymbol>(**unit, "T", SourceLocation{},
                                                                   true, true, restriction);
            auto snapshot = TypeParameterSnapshotAccess::capture(producer, *parameter);
            REQUIRE(snapshot);
            saved = *snapshot;
        }
        Compilation destination;
        auto alias = destination.emplace<TypeAliasType>("sentinel", SourceLocation{});
        alias->targetType.setType(destination.getByteType());
        saved.typeAlias = alias;
        auto restored = TypeParameterSnapshotAccess::restore(destination, saved);
        REQUIRE(restored);
        CHECK((*restored)->isLocalParam());
        CHECK((*restored)->isPortParam());
        CHECK((*restored)->typeRestriction == restriction);
        CHECK(&(*restored)->getTypeAlias() == alias);
        CHECK(alias->name == "sentinel");
        CHECK(&alias->targetType.getType() == &destination.getByteType());
        CHECK(DeclaredTypeSnapshotAccess::capture((*restored)->targetType)->type == nullptr);
        // The graph validator, not this allocation phase, enforces the final
        // alias target link and matching names after all records have been fixed up.
        saved.common.name.assign(1, 'x');
        CHECK((*restored)->name == "T");
    }
}

TEST_CASE("Type parameter restore rejects malformed syntax restrictions and foreign aliases",
          "[slcu]") {
    auto tree = SyntaxTree::fromText("parameter type T = int;");
    Compilation producer;
    producer.addSyntaxTree(tree);
    auto source = producer.getCompilationUnits()[0]->getFirstMember();
    REQUIRE(source);
    auto saved = TypeParameterSnapshotAccess::capture(producer, source->as<TypeParameterSymbol>());
    REQUIRE(saved);
    Compilation destination;
    CHECK_FALSE(TypeParameterSnapshotAccess::restore(destination, *saved));
    auto alias = destination.emplace<TypeAliasType>("", SourceLocation{});
    saved->typeAlias = alias;
    auto invalid = *saved;
    invalid.typeAlias = nullptr;
    CHECK_FALSE(TypeParameterSnapshotAccess::restore(destination, invalid));
    invalid = *saved;
    invalid.typeRestriction = ForwardTypeRestriction(255);
    CHECK_FALSE(TypeParameterSnapshotAccess::restore(destination, invalid));
    invalid = *saved;
    invalid.common.kind = SymbolKind::Parameter;
    CHECK_FALSE(TypeParameterSnapshotAccess::restore(destination, invalid));
    invalid = *saved;
    invalid.common.syntax = &tree->root();
    CHECK_FALSE(TypeParameterSnapshotAccess::restore(destination, invalid));
    invalid = *saved;
    invalid.defaultValSyntax = &tree->root();
    CHECK_FALSE(TypeParameterSnapshotAccess::restore(destination, invalid));
    CHECK(alias->name.empty());
    CHECK_FALSE(DeclaredTypeSnapshotAccess::capture(alias->targetType)->hasLink);
}
