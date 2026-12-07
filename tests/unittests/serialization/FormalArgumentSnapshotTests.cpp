// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/CompilationUnitSnapshot.h"
#include "../../../source/serialization/DeclaredTypeSnapshot.h"
#include "../../../source/serialization/FormalArgumentSnapshot.h"
#include "../../../source/serialization/ScopeSnapshot.h"
#include "Test.h"

#include "slang/ast/expressions/MiscExpressions.h"
#include "slang/ast/symbols/SubroutineSymbols.h"

using namespace slang::serialization::detail;

TEST_CASE("Formal argument snapshots preserve deferred default binding", "[slcu]") {
    auto tree = SyntaxTree::fromText("function int f(input int value = 17); endfunction");
    REQUIRE(tree->diagnostics().empty());
    FormalArgumentSnapshot state;
    DeclaredTypeSnapshot typeState;
    {
        Compilation producer;
        producer.addSyntaxTree(tree);
        auto first = producer.getCompilationUnits()[0]->getFirstMember();
        REQUIRE(first);
        REQUIRE(first->kind == SymbolKind::Subroutine);
        auto args = first->as<SubroutineSymbol>().getArguments();
        REQUIRE(args.size() == 1);
        auto captured = FormalArgumentSnapshotAccess::capture(producer, *args[0]);
        REQUIRE(captured);
        state = *captured;
        auto declared = DeclaredTypeSnapshotAccess::capture(*args[0]->getDeclaredType());
        REQUIRE(declared);
        typeState = *declared;
        REQUIRE(state.defaultSyntax);
        CHECK(state.defaultValue == nullptr);
        CHECK(state.mergedVariable == nullptr);
        CHECK(typeState.type == nullptr);
        REQUIRE(args[0]->getDefaultValue());
        CHECK_FALSE(args[0]->getDefaultValue()->bad());
        auto cached = FormalArgumentSnapshotAccess::capture(producer, *args[0]);
        REQUIRE(cached);
        CHECK(cached->defaultSyntax == state.defaultSyntax);
        CHECK(cached->defaultValue == args[0]->getDefaultValue());
    }
    Compilation destination;
    auto restored = FormalArgumentSnapshotAccess::restore(destination, state);
    REQUIRE(restored);
    typeState.parent = *restored;
    REQUIRE(DeclaredTypeSnapshotAccess::restore(*(*restored)->getDeclaredType(), typeState));
    auto unit = CompilationUnitSnapshotAccess::restore(destination, destination.getDefaultLibrary(),
                                                       {});
    REQUIRE(unit);
    ScopeSnapshot scope;
    scope.members = {{*restored, 1}};
    scope.names = {{"value", *restored}};
    REQUIRE(ScopeSnapshotAccess::restore(**unit, scope));
    CHECK(FormalArgumentSnapshotAccess::capture(destination, **restored)->defaultValue == nullptr);
    auto value = (*restored)->getDefaultValue();
    REQUIRE(value);
    CHECK_FALSE(value->bad());
    CHECK(&(*restored)->getType() == &destination.getIntType());
    CHECK((*restored)->getDefaultValue() == value);
}

TEST_CASE("Formal argument snapshots retain cache and merged identities", "[slcu]") {
    Compilation compilation;
    auto merged = compilation.emplace<VariableSymbol>("v", SourceLocation{},
                                                      VariableLifetime::Static);
    for (auto direction : {ArgumentDirection::In, ArgumentDirection::Out, ArgumentDirection::InOut,
                           ArgumentDirection::Ref}) {
        for (auto lifetime : {VariableLifetime::Automatic, VariableLifetime::Static}) {
            for (bool cached : {false, true}) {
                FormalArgumentSnapshot state;
                state.common.kind = SymbolKind::FormalArgument;
                state.common.name = "arg";
                state.direction = direction;
                state.lifetime = lifetime;
                state.flags = VariableFlags::Const | VariableFlags::RefStatic;
                state.mergedVariable = merged;
                if (cached)
                    state.defaultValue = &InvalidExpression::Instance;
                auto restored = FormalArgumentSnapshotAccess::restore(compilation, state);
                REQUIRE(restored);
                CHECK((*restored)->getMergedVariable() == merged);
                auto captured = FormalArgumentSnapshotAccess::capture(compilation, **restored);
                REQUIRE(captured);
                CHECK(captured->direction == direction);
                CHECK(captured->lifetime == lifetime);
                CHECK(captured->flags == state.flags);
                CHECK(captured->defaultValue == state.defaultValue);
                CHECK(captured->defaultSyntax == nullptr);
                auto declared = DeclaredTypeSnapshotAccess::capture(
                    *(*restored)->getDeclaredType());
                REQUIRE(declared);
                CHECK(declared->type == nullptr);
                CHECK_FALSE(declared->hasLink);
            }
        }
    }
    FormalArgumentSnapshot state;
    state.common.kind = SymbolKind::FormalArgument;
    auto sentinel = reinterpret_cast<const Expression*>(UINTPTR_MAX);
    state.defaultValue = sentinel;
    CHECK_FALSE(FormalArgumentSnapshotAccess::restore(compilation, state));
    auto argument = compilation.emplace<FormalArgumentSymbol>("x", SourceLocation{},
                                                              ArgumentDirection::In,
                                                              VariableLifetime::Automatic);
    argument->setDefaultValue(sentinel);
    CHECK_FALSE(FormalArgumentSnapshotAccess::capture(compilation, *argument));
    state.defaultValue = nullptr;
    state.direction = ArgumentDirection(255);
    CHECK_FALSE(FormalArgumentSnapshotAccess::restore(compilation, state));
    state.direction = ArgumentDirection::In;
    state.lifetime = VariableLifetime(255);
    CHECK_FALSE(FormalArgumentSnapshotAccess::restore(compilation, state));
    state.lifetime = VariableLifetime::Automatic;
    state.flags = bitmask<VariableFlags>(VariableFlags(1 << 15));
    CHECK_FALSE(FormalArgumentSnapshotAccess::restore(compilation, state));
    state.flags = {};
    state.common.kind = SymbolKind::Variable;
    CHECK_FALSE(FormalArgumentSnapshotAccess::restore(compilation, state));
    state.common.kind = SymbolKind::FormalArgument;
    Compilation foreign;
    auto unit = CompilationUnitSnapshotAccess::restore(foreign, foreign.getDefaultLibrary(), {});
    REQUIRE(unit);
    auto foreignVar = foreign.emplace<VariableSymbol>("v", SourceLocation{},
                                                      VariableLifetime::Static);
    ScopeSnapshot scope;
    scope.members = {{foreignVar, 1}};
    scope.names = {{"v", foreignVar}};
    REQUIRE(ScopeSnapshotAccess::restore(**unit, scope));
    state.mergedVariable = foreignVar;
    CHECK_FALSE(FormalArgumentSnapshotAccess::restore(compilation, state));
}

TEST_CASE("Formal argument snapshots capture old-style merged declarations", "[slcu]") {
    auto tree = SyntaxTree::fromText("function int f; input arg; int arg; endfunction");
    REQUIRE(tree->diagnostics().empty());
    Compilation producer;
    producer.addSyntaxTree(tree);
    auto function = producer.getCompilationUnits()[0]->getFirstMember();
    REQUIRE(function);
    REQUIRE(function->kind == SymbolKind::Subroutine);
    auto args = function->as<SubroutineSymbol>().getArguments();
    REQUIRE(args.size() == 1);
    auto captured = FormalArgumentSnapshotAccess::capture(producer, *args[0]);
    REQUIRE(captured);
    REQUIRE(captured->mergedVariable);
    CHECK(captured->mergedVariable == args[0]->getMergedVariable());
    CHECK(captured->mergedVariable->kind == SymbolKind::Variable);
    auto declared = DeclaredTypeSnapshotAccess::capture(*args[0]->getDeclaredType());
    REQUIRE(declared);
    CHECK(declared->flags.has(DeclaredTypeFlags::FormalArgMergeVar));
    CHECK(declared->type == nullptr);

    Compilation destination;
    auto merged = destination.emplace<VariableSymbol>("arg", SourceLocation{},
                                                      VariableLifetime::Static);
    merged->setType(destination.getIntType());
    captured->mergedVariable = merged;
    auto argument = FormalArgumentSnapshotAccess::restore(destination, *captured);
    REQUIRE(argument);
    declared->parent = *argument;
    REQUIRE(DeclaredTypeSnapshotAccess::restore(*(*argument)->getDeclaredType(), *declared));
    auto unit = CompilationUnitSnapshotAccess::restore(destination, destination.getDefaultLibrary(),
                                                       {});
    REQUIRE(unit);
    ScopeSnapshot scope;
    scope.members = {{*argument, 1}};
    scope.names = {{"arg", *argument}};
    REQUIRE(ScopeSnapshotAccess::restore(**unit, scope));
    CHECK((*argument)->getMergedVariable() == merged);
    CHECK(&(*argument)->getType() == &destination.getIntType());
}
